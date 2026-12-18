/* Copyright (c) 2026 Riverside Research */
#include "parser_internal.h"

#include <stdint.h>

struct zero_env {
    size_t length;
};

static HParseResult *parse_zero(void *env, HParseState *state) {
    struct zero_env *env_ = env;
    size_t remaining = env_->length;

    /*
     * Keep each read within the current physical byte. This preserves the
     * byte containing a mismatch in the input-stream state used by
     * diagnostics.
     */
    while (remaining > 0 && !state->input_stream.overrun) {
        size_t byte_remaining =
            8U - (size_t)state->input_stream.bit_offset - (size_t)state->input_stream.margin;
        size_t count = remaining < byte_remaining ? remaining : byte_remaining;
        uint8_t temp = (uint8_t)h_read_bits(&state->input_stream, count, false);
        if (temp != 0)
            return NULL;
        remaining -= count;
    }
    if (remaining != 0)
        return NULL;
    return make_result(state->arena, NULL);
}

static void desugar_zero(HAllocator *mm__, HCFStack *stk__, void *env) {
    struct zero_env *env_ = env;
    if (!env_) {
        HCFS_BEGIN_CHOICE() {}
        HCFS_END_CHOICE();
        return;
    }
    // length is always byte aligned when valid CF
    size_t len = env_->length / 8;
    HCharset cs = NULL;
    if (len > 0) {
        cs = new_charset(mm__);
        charset_set(cs, 0, 1);
    }

    HCFS_BEGIN_CHOICE() {
        HCFS_BEGIN_SEQ();
        for (size_t i = 0; i < len; i++)
            HCFS_ADD_CHARSET(cs);
        HCFS_END_SEQ();
        HCFS_THIS_CHOICE->reshape = h_act_ignore;
    }
    HCFS_END_CHOICE();
}

static bool zero_ctrvm(HRVMProg *prog, void *env) {
    struct zero_env *env_ = env;
    // length is always byte aligned when valid Regular
    size_t len = env_->length / 8;
    if (env_->length % 8 != 0)
        return false;

    for (size_t i = 0; i < len; ++i) {
        h_rvm_insert_insn(prog, RVM_MATCH, 0x0000);
        h_rvm_insert_insn(prog, RVM_STEP, 0);
    }
    return true;
}

static size_t trace_expectations_zero(void *env, size_t consumed, bool overrun,
                                      HTraceBitOffsets *bits, bool expected[256],
                                      bool *expected_eof) {
    /*
     * h_read_bits leaves bit_offset nonzero on the current byte for a partial
     * read, and leaves it at the logical end for an overrun. In both cases the
     * expected byte is at consumed, whereas a full-byte mismatch has already
     * advanced index past that byte.
     */
    size_t offset = (overrun || bits->end_bit != 0) ? consumed : (consumed > 0 ? consumed - 1 : 0);
    /* After the first byte, parse_zero starts each read at bit zero. */
    if (offset > 0)
        bits->failure_bit = 0;

    (void)env;
    /* A short read still expects zero bits, not end of input. */
    (void)expected_eof;
    expected[0] = true;
    return offset;
}

static bool zero_isValidRegular(void *env) {
    struct zero_env *env_ = env;
    return env_->length % 8 == 0;
}

static bool zero_isValidCF(void *env) {
    struct zero_env *env_ = env;
    return env_->length % 8 == 0;
}

static const HParserVtable zero_vt = {
    .name = "h_skip_zeros",
    .parse = parse_zero,
    .isValidRegular = zero_isValidRegular,
    .isValidCF = zero_isValidCF,
    .desugar = desugar_zero,
    .compile_to_rvm = zero_ctrvm,
    .trace_expectations = trace_expectations_zero,
    .higher = false,
};

HParser *h_skip_zeros(size_t len) { return h_skip_zeros__m(&system_allocator, len); }
HParser *h_skip_zeros__m(HAllocator *mm__, size_t len) {
    struct zero_env *env = h_new(struct zero_env, 1);
    env->length = len;
    return h_new_parser(mm__, &zero_vt, env);
}
