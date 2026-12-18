/* Copyright (c) 2026 Riverside Research */
#include "parser_internal.h"

#include <stdint.h>

struct zeroes_env {
    size_t length;
};

static HParseResult *parse_zeroes(void *env, HParseState *state) {
    struct zeroes_env *env_ = env;
    uint8_t temp;
    // Parse through all bytes
    for (size_t i = 0; i < (env_->length / 8) && !state->input_stream.overrun; i++) {
        temp = (uint8_t)h_read_bits(&state->input_stream, 8, false);
        if (temp != 0)
            return NULL;
    }
    // Parse leftover bits
    if (env_->length % 8 != 0) {
        if (!state->input_stream.overrun) {
            temp = (uint8_t)h_read_bits(&state->input_stream, env_->length % 8, false);
            if (temp != 0)
                return NULL;
        } else // input stream overrun
            return NULL;
    }
    return make_result(state->arena, NULL);
}

static void desugar_zeroes(HAllocator *mm__, HCFStack *stk__, void *env) {
    struct zeroes_env *env_ = env;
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

static bool zero_svm_action_pop(HArena *arena, HSVMContext *ctx, void *env) {
    (void)arena;
    (void)env;
    assert(ctx->stack_count > 0);
    ctx->stack_count--;
    return true;
}

static bool zero_ctrvm(HRVMProg *prog, void *env) {
    struct zeroes_env *env_ = env;
    // length is always byte aligned when valid Regular
    size_t len = env_->length / 8;
    if (env_->length % 8 != 0)
        return false;

    h_rvm_insert_insn(prog, RVM_PUSH, 0);
    for (size_t i = 0; i < len; ++i) {
        h_rvm_insert_insn(prog, RVM_MATCH, 0x0000);
        h_rvm_insert_insn(prog, RVM_STEP, 0);
    }
    h_rvm_insert_insn(prog, RVM_CAPTURE, 0);
    h_rvm_insert_insn(prog, RVM_ACTION, h_rvm_create_action(prog, zero_svm_action_pop, NULL));
    return true;
}

static bool zero_isValidRegular(void *env) {
    struct zeroes_env *env_ = env;
    return env_->length % 8 == 0;
}

static bool zero_isValidCF(void *env) {
    struct zeroes_env *env_ = env;
    return env_->length % 8 == 0;
}

static const HParserVtable zero_vt = {
    .name = "h_zeroes",
    .parse = parse_zeroes,
    .isValidRegular = zero_isValidRegular,
    .isValidCF = zero_isValidCF,
    .desugar = desugar_zeroes,
    .compile_to_rvm = zero_ctrvm,
    .higher = true,
};

HParser *h_zeroes(size_t len) { return h_zeroes__m(&system_allocator, len); }
HParser *h_zeroes__m(HAllocator *mm__, size_t len) {
    struct zeroes_env *env = h_new(struct zeroes_env, 1);
    env->length = len;
    return h_new_parser(mm__, &zero_vt, env);
}
