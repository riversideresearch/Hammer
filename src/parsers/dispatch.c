/* Copyright (c) 2026 Riverside Research */
#include "../trace.h"
#include "parser_internal.h"

#include <limits.h>
#include <stdarg.h>
#include <stdint.h>

#if defined(_MSC_VER)
#include <malloc.h> // for _alloca
#define STACK_VLA(type, name, size) type *name = _alloca(sizeof(type) * (size))
#elif defined(__STDC_VERSION__) &&                                                                 \
    ((__STDC_VERSION__ >= 201112L && !defined(__STDC_NO_VLA__)) || (__STDC_VERSION__ >= 199901L))
#define STACK_VLA(type, name, size) type name[size]
#else
#error "Missing VLA implementation for this compiler"
#endif

typedef struct {
    HParser *parser;
    int64_t opcode;
    bool used;
} DispatchBucket;

/* The pre-3.6 ABI has a different array stride on 32-bit targets and may
 * have padding after opcode on 64-bit targets. Read only the declared fields. */
typedef struct {
    uint32_t opcode;
    HParser *parser;
} LegacyOpcodeMap;

typedef struct {
    HParser *discriminator;
    HParser *default_parser;
    OpcodeMap *map;
    DispatchBucket *buckets;
    size_t size;
    size_t bucket_count;
    bool legacy;
} HDispatch;

static void free_env(HAllocator *allocator, void *environment) {
    HDispatch *dispatch = environment;

    if (dispatch == NULL)
        return;

    allocator->free(allocator, dispatch->buckets);
    allocator->free(allocator, dispatch->map);
    allocator->free(allocator, dispatch);
}

// Helper functions
static size_t next_pow2(size_t n) {
    if (n == 0)
        return 1;
    // Check for overflow: if p would overflow, return SIZE_MAX to signal error
    size_t p = 1;
    while (p < n) {
        if (p > SIZE_MAX / 2) // would overflow
            return SIZE_MAX;
        p <<= 1;
    }
    return p;
}

static size_t dispatch_hash(int64_t opcode, size_t mask) {
    uint64_t value = (uint64_t)opcode;
    return (size_t)((value ^ (value >> 16)) & (uint64_t)mask);
}

static bool extract_opcode(HParseResult *result, int64_t *opcode_out) {
    if (!result || !result->ast)
        return false;
    int64_t opcode = 0;
    switch (result->ast->token_type) {
    case (TT_BYTES): {
        const HBytes b = result->ast->token_data.bytes;
        if (b.len == 0)
            return false;
        int64_t val = 0;
        for (size_t i = 0; i < b.len; i++) {
            if (val > (INT64_MAX >> 8))
                return false; // dispatch map opcodes are int64_t

            val = (val << 8) | b.token[i];
        }
        opcode = val;
        break;
    }
    case (TT_SINT): {
        opcode = result->ast->token_data.sint;
        break;
    }
    case (TT_UINT): {
        if (result->ast->token_data.uint > INT64_MAX)
            return false;
        opcode = (int64_t)result->ast->token_data.uint;
        break;
    }
    case (TT_DOUBLE): {
        double value = result->ast->token_data.dbl;
        if (!(value >= -0x1p63 && value < 0x1p63))
            return false;
        if (value != (double)(int64_t)value)
            return false;
        opcode = (int64_t)value;
        break;
    }
    case (TT_FLOAT): {
        float value = result->ast->token_data.flt;
        if (!(value >= -0x1p63 && value < 0x1p63))
            return false;
        if (value != (float)(int64_t)value)
            return false;
        opcode = (int64_t)value;
        break;
    }
    default:
        return false;
    }
    *opcode_out = opcode;
    return true;
}

static HParser *extract_parser(const DispatchBucket *buckets, size_t h, size_t mask, int64_t opcode,
                               HParser *default_parser) {
    while (buckets[h].used) {
        if (buckets[h].opcode == opcode)
            return buckets[h].parser;
        h = (h + 1) & mask;
    }
    return default_parser;
}

// Built only once when the parser is created
static bool build_dispatch_table(HAllocator *allocator, HDispatch *dispatch) {
    if (dispatch->size > SIZE_MAX / 2)
        return false;

    size_t bucket_count = next_pow2(dispatch->size * 2);
    if (bucket_count == SIZE_MAX || bucket_count < dispatch->size ||
        bucket_count > SIZE_MAX / sizeof(*dispatch->buckets)) {
        return false;
    }

    dispatch->buckets = allocator->alloc(allocator, bucket_count * sizeof(*dispatch->buckets));
    if (!dispatch->buckets)
        return false;
    memset(dispatch->buckets, 0, bucket_count * sizeof(*dispatch->buckets));

    size_t mask = bucket_count - 1;
    for (size_t i = 0; i < dispatch->size; ++i) {
        int64_t opcode = dispatch->map[i].opcode;
        size_t h = dispatch_hash(opcode, mask);
        size_t probe_count = 0;
        while (dispatch->buckets[h].used && probe_count < bucket_count) {
            h = (h + 1) & mask;
            probe_count++;
        }
        if (probe_count >= bucket_count) {
            allocator->free(allocator, dispatch->buckets);
            dispatch->buckets = NULL;
            return false;
        }
        dispatch->buckets[h].opcode = opcode;
        dispatch->buckets[h].parser = dispatch->map[i].parser;
        dispatch->buckets[h].used = true;
    }

    dispatch->bucket_count = bucket_count;
    return true;
}

static HParseResult *parse_dispatch(void *env, HParseState *state) {
    HDispatch *d = (HDispatch *)env;

    // Parse discriminator
    HParseResult *disc_result = h_do_parse(d->discriminator, state);
    if (!disc_result) {
        return NULL;
    }

    // Extract opcode value from discriminator
    int64_t opcode = 0;
    bool has_opcode = extract_opcode(disc_result, &opcode);
    if (d->legacy && (opcode < 0 || opcode > UINT32_MAX))
        has_opcode = false;

    HParser *body = d->default_parser;
    if (has_opcode) {
        size_t mask = d->bucket_count - 1;
        size_t h = dispatch_hash(opcode, mask);
        body = extract_parser(d->buckets, h, mask, opcode, d->default_parser);
    }
    if (!body) {
        h_trace_note_dispatch(state->input_stream.trace, disc_result->ast, has_opcode, opcode,
                              d->map, d->size);
        return NULL;
    }

    HParseResult *body_result = h_do_parse(body, state);
    if (!body_result) {
        return NULL;
    }

    // Dispatch-owned result to avoid mutating cached body_result
    HCountedArray *seq = h_carray_new(state->arena);
    h_carray_append(seq, (void *)disc_result->ast);
    h_carray_append(seq, (void *)body_result->ast);
    HParsedToken *tok = a_new(HParsedToken, 1);
    tok->token_type = TT_SEQUENCE;
    tok->token_data.seq = seq;
    tok->bit_length = body_result->bit_length + disc_result->bit_length;

    HParseResult *dispatch_result = a_new(HParseResult, 1);
    if (!dispatch_result) {
        return NULL;
    }

    dispatch_result->ast = tok;
    dispatch_result->arena = state->arena;
    dispatch_result->bit_length = body_result->bit_length + disc_result->bit_length;

    return dispatch_result;
}

static const HParserVtable dispatch_vt = {
    .name = "h_dispatch",
    .parse = parse_dispatch,
    /*
     * The RVM backend cannot represent value-dependent dispatch. Its semantic
     * actions run after branch selection, so an opcode check cannot safely
     * select a body or backtrack to another branch.
     */
    .isValidRegular = h_false,
    .isValidCF = h_false,
    /*
     * Dispatch involves runtime value-dependent branching (based on discriminator opcode).
     * CF grammars cannot soundly represent this constraint: which opcode maps to which
     * parser body is determined at parse time, not statically in the grammar.
     * Desugaring would create choice(seq(discriminator, parser0), seq(discriminator, parser1), ...)
     * but CF backends would see all combinations as valid, leading to unsound analysis.
     * Therefore, dispatch is not valid for CF analysis.
     * .desugar = desugar_dispatch,
     */
    .higher = true,
};

static HParser *make_dispatch(HAllocator *mm__, HParser *discriminator, const OpcodeMap *map,
                              const LegacyOpcodeMap *legacy, size_t size, HParser *default_parser) {
    if ((!map && !legacy) || size == 0 || size > SIZE_MAX / sizeof(OpcodeMap))
        return NULL;

    HDispatch *env = h_new(HDispatch, 1);
    if (!env) {
        return NULL;
    }
    env->map = h_new(OpcodeMap, size);
    if (!env->map) {
        mm__->free(mm__, env);
        return NULL;
    }
    env->legacy = legacy != NULL;
    for (size_t i = 0; i < size; ++i)
        env->map[i] = legacy ? (OpcodeMap){legacy[i].opcode, legacy[i].parser} : map[i];

    env->discriminator = discriminator;
    env->default_parser = default_parser;
    env->size = size;
    env->buckets = NULL;
    env->bucket_count = 0;

    if (!build_dispatch_table(mm__, env)) {
        mm__->free(mm__, env->map);
        mm__->free(mm__, env);
        return NULL;
    }

    return h_new_parser_with_free(mm__, &dispatch_vt, env, free_env);
}

HParser *h_dispatch64__s(HParser *discriminator, const OpcodeMap *map, size_t size,
                         HParser *default_parser) {
    return make_dispatch(&system_allocator, discriminator, map, NULL, size, default_parser);
}

HParser *h_dispatch64__m(HAllocator *mm__, HParser *discriminator, const OpcodeMap *map,
                         size_t size, HParser *default_parser) {
    return make_dispatch(mm__, discriminator, map, NULL, size, default_parser);
}

#undef h_dispatch__s
#undef h_dispatch__m
HParser *h_dispatch__s(HParser *discriminator, const LegacyOpcodeMap *map, size_t size,
                       HParser *default_parser) {
    return make_dispatch(&system_allocator, discriminator, NULL, map, size, default_parser);
}

HParser *h_dispatch__m(HAllocator *mm__, HParser *discriminator, const LegacyOpcodeMap *map,
                       size_t size, HParser *default_parser) {
    return make_dispatch(mm__, discriminator, NULL, map, size, default_parser);
}
