/* Copyright (c) 2026 Riverside Research */
#include "parser_internal.h"

#include <stdint.h>

struct bytes_in_env {
    size_t length; // Length of bytes
    HCharset cs;   // Charset
};

static void free_env(HAllocator *mm__, void *env_) {
    struct bytes_in_env *env = env_;

    mm__->free(mm__, env->cs);
    mm__->free(mm__, env);
}

static HParseResult *parse_bytes_in(void *env_, HParseState *state) {
    struct bytes_in_env *env = env_;
    size_t i;
    uint8_t *bs = NULL;

    if (env->length > 0)
        bs = a_new(uint8_t, env->length);
    for (i = 0; i < env->length && !state->input_stream.overrun; i++) {
        bs[i] = (uint8_t)h_read_bits(&state->input_stream, 8, false);
        // After reading each byte check to see if it's in the charset
        if (!charset_isset(env->cs, bs[i]))
            return NULL;
    }
    HParsedToken *result = a_new(HParsedToken, 1);
    result->token_type = TT_BYTES;
    result->token_data.bytes.token = bs;
    result->token_data.bytes.len = env->length;
    result->index = 0;
    result->bit_length = 0;
    result->bit_offset = 0;
    return make_result(state->arena, result);
}

static HParsedToken *reshape_bytes_in(const HParseResult *p, void *user_data) {
    (void)user_data;
    assert(p->ast);
    assert(p->ast->token_type == TT_SEQUENCE);

    HCountedArray *seq = p->ast->token_data.seq;
    uint8_t *arr = h_arena_malloc(p->arena, seq->used);

    for (size_t i = 0; i < seq->used; i++) {
        HParsedToken *t = seq->elements[i];
        assert(t->token_type == TT_UINT && t->token_data.uint <= 255);
        // TODO: Assert element is in charset
        arr[i] = (uint8_t)t->token_data.uint;
    }

    HParsedToken *tok = h_arena_malloc(p->arena, sizeof(HParsedToken));
    tok->token_type = TT_BYTES;
    tok->token_data.bytes.len = seq->used;
    tok->token_data.bytes.token = arr;
    tok->index = 0;
    tok->bit_offset = 0;
    tok->bit_length = 0;
    return tok;
}

static void desugar_bytes_in(HAllocator *mm__, HCFStack *stk__, void *env) {
    struct bytes_in_env *be = (struct bytes_in_env *)env;
    if (!be) {
        HCFS_BEGIN_CHOICE() {}
        HCFS_END_CHOICE();
        return;
    }
    size_t len = be->length;
    if (len == 0) {
        // LL/LALR/GLR reject a nullable top-level grammar when input remains
        return;
    }

    HCharset cs = new_charset(mm__);
    memcpy(cs, be->cs, 32);

    HCFS_BEGIN_CHOICE() {
        HCFS_BEGIN_SEQ();
        for (size_t i = 0; i < be->length; i++)
            HCFS_ADD_CHARSET(cs);
        HCFS_END_SEQ();
        HCFS_THIS_CHOICE->reshape = reshape_bytes_in;
        HCFS_THIS_CHOICE->user_data = NULL;
    }
    HCFS_END_CHOICE();
}
/*
static bool h_svm_action_bytes_in(HArena *arena, HSVMContext *ctx, void *env) {
    HParsedToken *top = ctx->stack[ctx->stack_count - 1];
    assert(top->token_type == TT_BYTES);
    uint64_t res = 0;
    for (size_t i = 0; i < top->token_data.bytes.len; i++)
        res = (res << 8) | top->token_data.bytes.token[i];
    top->token_data.uint = res;
    top->token_type = TT_UINT;
    return true;
}
*/
static bool bytes_in_ctrvm(HRVMProg *prog, void *env) {
    struct bytes_in_env *env_ = (struct bytes_in_env *)env;
    HCharset cs = env_->cs;
    h_rvm_insert_insn(prog, RVM_PUSH, 0);
    for (size_t i = 0; i < env_->length; ++i) {

        uint16_t start = h_rvm_get_ip(prog);
        uint8_t range_start = 0;
        bool collecting = false;

        for (unsigned int i = 0; i < 256; i++) {
            if (charset_isset(cs, (uint8_t)i)) {
                if (!collecting) {
                    collecting = true;
                    range_start = (uint8_t)i;
                }
            } else if (collecting) {
                collecting = false;
                uint16_t insn = h_rvm_insert_insn(prog, RVM_FORK, 0);
                h_rvm_insert_insn(prog, RVM_MATCH, (uint16_t)(range_start | ((i - 1U) << 8)));
                h_rvm_insert_insn(prog, RVM_GOTO, 0);
                h_rvm_patch_arg(prog, insn, h_rvm_get_ip(prog));
            }
        }
        if (collecting) {
            uint16_t insn = h_rvm_insert_insn(prog, RVM_FORK, 0);
            h_rvm_insert_insn(prog, RVM_MATCH, range_start | (255 << 8));
            h_rvm_insert_insn(prog, RVM_GOTO, 0);
            h_rvm_patch_arg(prog, insn, h_rvm_get_ip(prog));
        }

        h_rvm_insert_insn(prog, RVM_MATCH, 0x00FF);
        uint16_t jump = h_rvm_insert_insn(prog, RVM_STEP, 0);
        for (size_t i = start; i < jump; ++i) {
            if (RVM_GOTO == prog->insns[i].op)
                h_rvm_patch_arg(prog, (uint16_t)i, jump);
        }
    }
    h_rvm_insert_insn(prog, RVM_CAPTURE, 0);
    // h_rvm_insert_insn(prog, RVM_ACTION, h_rvm_create_action(prog, h_svm_action_bytes_in, NULL));
    return true;
}

static const HParserVtable bytes_in_vt = {.name = "h_bytes_in",
                                          .parse = parse_bytes_in,
                                          .desugar = desugar_bytes_in,
                                          .isValidRegular = h_true,
                                          .isValidCF = h_true,
                                          .compile_to_rvm = bytes_in_ctrvm,
                                          .higher = false};

HParser *h_bytes_in(size_t len, const uint8_t *options, size_t size) {
    return h_bytes_in__m(&system_allocator, len, options, size);
}

HParser *h_bytes_in__m(HAllocator *mm__, size_t len, const uint8_t *options, size_t size) {
    struct bytes_in_env *env = h_new(struct bytes_in_env, 1);
    env->length = len;
    HCharset cs = new_charset(mm__);
    for (size_t i = 0; i < 256; i++)
        charset_set(cs, (uint8_t)i, 0);
    for (size_t i = 0; i < size; i++)
        charset_set(cs, options[i], 1);
    env->cs = cs;
    return h_new_parser_with_free(mm__, &bytes_in_vt, env, free_env);
}
