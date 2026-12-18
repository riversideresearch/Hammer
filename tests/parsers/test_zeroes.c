/* Copyright (c) 2026 Riverside Research */
#include "hammer.h"
#include "test_suite.h"

#include <glib.h>

static HParser *zeros_then_end(size_t bits, HParser **zeros, HParser **end) {
    *zeros = h_skip_zeros(bits);
    *end = h_end_p();
    return h_sequence(*zeros, *end, NULL);
}

static void free_zeros_sequence(HParser *parser, HParser *zeros, HParser *end) {
    h_parser_free(parser);
    h_parser_free(zeros);
    h_parser_free(end);
}

static void test_zeros_byte_aligned(gconstpointer backend) {
    HParserBackend be = (HParserBackend)GPOINTER_TO_INT(backend);
    const uint8_t zeros[] = {0x00, 0x00};
    const uint8_t nonzero[] = {0x00, 0x01};
    HParser *parser;
    HParser *zero;
    HParser *end;

    parser = zeros_then_end(16, &zero, &end);
    g_check_parse_ok(parser, be, zeros, sizeof(zeros));
    free_zeros_sequence(parser, zero, end);

    parser = zeros_then_end(16, &zero, &end);
    g_check_parse_failed(parser, be, nonzero, sizeof(nonzero));
    free_zeros_sequence(parser, zero, end);

    parser = zeros_then_end(16, &zero, &end);
    g_check_parse_failed(parser, be, zeros, 1);
    free_zeros_sequence(parser, zero, end);

    parser = h_skip_zeros(16);
    g_check_parse_failed(parser, be, nonzero, sizeof(nonzero));
    h_parser_free(parser);

    parser = h_skip_zeros(16);
    g_check_parse_failed(parser, be, zeros, 1);
    h_parser_free(parser);
}

static void test_zeros_no_result(gconstpointer backend) {
    HParserBackend be = (HParserBackend)GPOINTER_TO_INT(backend);
    const uint8_t input[] = {0x00, 0x00};
    HParser *parser = h_skip_zeros(16);
    HParseResult *result;

    g_assert_cmpint(h_compile(parser, be, NULL), ==, 0);
    result = h_parse(parser, input, sizeof(input));
    g_assert_nonnull(result);
    g_assert_null(result->ast);
    h_parse_result_free(result);
    h_parser_free(parser);
}

static void test_zeros_bit_aligned_packrat(void) {
    const uint8_t zeros[] = {0x00, 0x00};
    const uint8_t nonzero[] = {0x20};
    HParser *parser;
    HParseResult *result;

    parser = h_skip_zeros(13);
    g_assert_cmpint(h_compile(parser, PB_PACKRAT, NULL), ==, 0);
    result = h_parse_bits(parser, zeros, 13);
    g_assert_nonnull(result);
    g_assert_null(result->ast);
    h_parse_result_free(result);
    h_parser_free(parser);

    parser = h_skip_zeros(3);
    g_assert_cmpint(h_compile(parser, PB_PACKRAT, NULL), ==, 0);
    g_assert_null(h_parse_bits(parser, nonzero, 3));
    h_parser_free(parser);

    parser = h_skip_zeros(9);
    g_assert_cmpint(h_compile(parser, PB_PACKRAT, NULL), ==, 0);
    g_assert_null(h_parse_bits(parser, zeros, 8));
    h_parser_free(parser);
}

static void test_zeros_empty(gconstpointer backend) {
    HParserBackend be = (HParserBackend)GPOINTER_TO_INT(backend);
    HParser *parser = h_skip_zeros(0);
    HParseResult *result;

    g_assert_cmpint(h_compile(parser, be, NULL), ==, 0);
    result = h_parse(parser, NULL, 0);
    g_assert_nonnull(result);
    g_assert_null(result->ast);
    h_parse_result_free(result);
    h_parser_free(parser);
}

static void test_zeros_sequence(gconstpointer backend) {
    HParserBackend be = (HParserBackend)GPOINTER_TO_INT(backend);
    const uint8_t input[] = {'A', 0x00, 'B'};
    HParser *leading = h_ch('A');
    HParser *zeros = h_skip_zeros(8);
    HParser *trailing = h_ch('B');
    HParser *parser = h_sequence(leading, zeros, trailing, NULL);

    g_assert_cmpint(h_compile(parser, be, NULL), ==, 0);
    HParseResult *result = h_parse(parser, input, sizeof(input));
    g_assert_nonnull(result);
    g_assert_nonnull(result->ast);
    g_assert_cmpint(result->ast->token_type, ==, TT_SEQUENCE);
    g_assert_cmpuint(result->ast->token_data.seq->used, ==, 2);
    g_assert_cmpuint(result->ast->token_data.seq->elements[0]->token_data.uint, ==, 'A');
    g_assert_cmpuint(result->ast->token_data.seq->elements[1]->token_data.uint, ==, 'B');
    h_parse_result_free(result);

    free_zeros_sequence(parser, zeros, NULL);
    h_parser_free(leading);
    h_parser_free(trailing);
}

static void test_zeros_non_byte_aligned_packrat(void) {
    const uint8_t input[] = {0x00, 0x42};
    HParser *prefix = h_bits(3, false);
    HParser *zeros = h_skip_zeros(5);
    HParser *suffix = h_ch(0x42);
    HParser *parser = h_sequence(prefix, zeros, suffix, NULL);

    g_assert_cmpint(h_compile(parser, PB_PACKRAT, NULL), ==, 0);
    HParseResult *result = h_parse(parser, input, sizeof(input));
    g_assert_nonnull(result);
    g_assert_nonnull(result->ast);
    g_assert_cmpint(result->ast->token_type, ==, TT_SEQUENCE);
    g_assert_cmpuint(result->ast->token_data.seq->used, ==, 2);
    g_assert_cmpuint(result->ast->token_data.seq->elements[0]->token_data.uint, ==, 0);
    g_assert_cmpuint(result->ast->token_data.seq->elements[1]->token_data.uint, ==, 0x42);
    g_assert_cmpuint(result->bit_length, ==, 16);
    h_parse_result_free(result);

    free_zeros_sequence(parser, zeros, NULL);
    h_parser_free(prefix);
    h_parser_free(suffix);
}

static void test_zeros_diagnostic(void) {
    const uint8_t nonzero[] = {0x00, 0x01};
    const uint8_t truncated[] = {0x00};
    HParser *parser = h_skip_zeros(16);

    g_assert_cmpint(h_compile(parser, PB_PACKRAT, NULL), ==, 0);

    HParseDiagnostic *diagnostic = NULL;
    HParseResult *result = h_parse_debug(parser, nonzero, sizeof(nonzero), &diagnostic, false);
    g_assert_null(result);
    g_assert_nonnull(diagnostic);
    const HParseError *error = h_parse_diagnostic_error(diagnostic);
    g_assert_cmpint(error->kind, ==, H_PARSE_ERROR_PRIMITIVE_MISMATCH);
    g_assert_cmpuint(error->index, ==, 1);
    g_assert_cmpuint(error->end_index, ==, 2);
    g_assert_true(error->has_actual);
    g_assert_cmpuint(error->actual, ==, 1);
    g_assert_cmpuint(h_parse_diagnostic_expected_count(diagnostic), ==, 1);
    HParseExpectation expectation;
    g_assert_true(h_parse_diagnostic_expected(diagnostic, 0, &expectation));
    g_assert_cmpint(expectation.kind, ==, H_PARSE_EXPECT_BYTE_RANGE);
    g_assert_cmpuint(expectation.lower, ==, 0);
    g_assert_cmpuint(expectation.upper, ==, 0);
    h_parse_diagnostic_free(diagnostic);

    diagnostic = NULL;
    result = h_parse_debug(parser, truncated, sizeof(truncated), &diagnostic, false);
    g_assert_null(result);
    g_assert_nonnull(diagnostic);
    error = h_parse_diagnostic_error(diagnostic);
    g_assert_cmpint(error->kind, ==, H_PARSE_ERROR_UNEXPECTED_EOF);
    g_assert_cmpuint(error->index, ==, 1);
    g_assert_cmpuint(error->end_index, ==, 1);
    g_assert_false(error->has_actual);
    g_assert_cmpuint(h_parse_diagnostic_expected_count(diagnostic), ==, 1);
    g_assert_true(h_parse_diagnostic_expected(diagnostic, 0, &expectation));
    g_assert_cmpint(expectation.kind, ==, H_PARSE_EXPECT_BYTE_RANGE);
    g_assert_cmpuint(expectation.lower, ==, 0);
    g_assert_cmpuint(expectation.upper, ==, 0);
    h_parse_diagnostic_free(diagnostic);
    h_parser_free(parser);
}

static void test_zeros_partial_diagnostic(void) {
    const uint8_t input[] = {0x00, 0x80};
    const size_t lengths[] = {9, 13};

    for (size_t i = 0; i < sizeof(lengths) / sizeof(lengths[0]); i++) {
        HParser *parser = h_skip_zeros(lengths[i]);
        g_assert_cmpint(h_compile(parser, PB_PACKRAT, NULL), ==, 0);

        HParseDiagnostic *diagnostic = NULL;
        HParseResult *result = h_parse_debug(parser, input, sizeof(input), &diagnostic, false);
        g_assert_null(result);
        g_assert_nonnull(diagnostic);
        const HParseError *error = h_parse_diagnostic_error(diagnostic);
        g_assert_cmpint(error->kind, ==, H_PARSE_ERROR_PRIMITIVE_MISMATCH);
        g_assert_cmpuint(error->index, ==, 1);
        g_assert_cmpuint(error->end_index, ==, 1);
        g_assert_true(error->has_actual);
        g_assert_cmpuint(error->actual, ==, 0x80);
        HParseExpectation expectation;
        g_assert_cmpuint(h_parse_diagnostic_expected_count(diagnostic), ==, 1);
        g_assert_true(h_parse_diagnostic_expected(diagnostic, 0, &expectation));
        g_assert_cmpint(expectation.kind, ==, H_PARSE_EXPECT_BYTE_RANGE);
        g_assert_cmpuint(expectation.lower, ==, 0);
        g_assert_cmpuint(expectation.upper, ==, 0);
        h_parse_diagnostic_free(diagnostic);
        h_parser_free(parser);
    }
}

static void test_zeros_mid_byte_diagnostic(void) {
    const uint8_t input[] = {0x10, 0x00};
    const uint8_t second_byte[] = {0x00, 0x80};
    HParser *prefix = h_bits(3, false);
    HParser *zeros = h_skip_zeros(8);
    HParser *parser = h_sequence(prefix, zeros, NULL);

    g_assert_cmpint(h_compile(parser, PB_PACKRAT, NULL), ==, 0);

    HParseDiagnostic *diagnostic = NULL;
    HParseResult *result = h_parse_debug(parser, input, sizeof(input), &diagnostic, false);
    g_assert_null(result);
    g_assert_nonnull(diagnostic);
    const HParseError *error = h_parse_diagnostic_error(diagnostic);
    g_assert_cmpint(error->kind, ==, H_PARSE_ERROR_PRIMITIVE_MISMATCH);
    g_assert_cmpuint(error->index, ==, 0);
    g_assert_cmpuint(error->end_index, ==, 1);
    g_assert_cmpuint(error->bit_offset, ==, 3);
    g_assert_true(error->has_actual);
    g_assert_cmpuint(error->actual, ==, 0x10);
    HParseExpectation expectation;
    g_assert_cmpuint(h_parse_diagnostic_expected_count(diagnostic), ==, 1);
    g_assert_true(h_parse_diagnostic_expected(diagnostic, 0, &expectation));
    g_assert_cmpint(expectation.kind, ==, H_PARSE_EXPECT_BYTE_RANGE);
    g_assert_cmpuint(expectation.lower, ==, 0);
    g_assert_cmpuint(expectation.upper, ==, 0);
    h_parse_diagnostic_free(diagnostic);

    diagnostic = NULL;
    result = h_parse_debug(parser, second_byte, sizeof(second_byte), &diagnostic, false);
    g_assert_null(result);
    g_assert_nonnull(diagnostic);
    error = h_parse_diagnostic_error(diagnostic);
    g_assert_cmpint(error->kind, ==, H_PARSE_ERROR_PRIMITIVE_MISMATCH);
    g_assert_cmpuint(error->index, ==, 1);
    g_assert_cmpuint(error->bit_offset, ==, 0);
    g_assert_true(error->has_actual);
    g_assert_cmpuint(error->actual, ==, 0x80);
    h_parse_diagnostic_free(diagnostic);

    h_parser_free(parser);
    h_parser_free(prefix);
    h_parser_free(zeros);
}

void register_zeros_tests(void) {
    g_test_add_data_func("/core/parser/zeros/packrat/byte_aligned", GINT_TO_POINTER(PB_PACKRAT),
                         test_zeros_byte_aligned);
    g_test_add_data_func("/core/parser/zeros/regex/byte_aligned", GINT_TO_POINTER(PB_REGULAR),
                         test_zeros_byte_aligned);
    g_test_add_data_func("/core/parser/zeros/ll/byte_aligned", GINT_TO_POINTER(PB_LL),
                         test_zeros_byte_aligned);
    g_test_add_data_func("/core/parser/zeros/lalr/byte_aligned", GINT_TO_POINTER(PB_LALR),
                         test_zeros_byte_aligned);
    g_test_add_data_func("/core/parser/zeros/glr/byte_aligned", GINT_TO_POINTER(PB_GLR),
                         test_zeros_byte_aligned);

    g_test_add_data_func("/core/parser/zeros/packrat/no_result", GINT_TO_POINTER(PB_PACKRAT),
                         test_zeros_no_result);
    g_test_add_data_func("/core/parser/zeros/regex/no_result", GINT_TO_POINTER(PB_REGULAR),
                         test_zeros_no_result);
    g_test_add_data_func("/core/parser/zeros/ll/no_result", GINT_TO_POINTER(PB_LL),
                         test_zeros_no_result);
    g_test_add_data_func("/core/parser/zeros/lalr/no_result", GINT_TO_POINTER(PB_LALR),
                         test_zeros_no_result);
    g_test_add_data_func("/core/parser/zeros/glr/no_result", GINT_TO_POINTER(PB_GLR),
                         test_zeros_no_result);

    g_test_add_func("/core/parser/zeros/packrat/bit_aligned", test_zeros_bit_aligned_packrat);
    g_test_add_data_func("/core/parser/zeros/packrat/sequence", GINT_TO_POINTER(PB_PACKRAT),
                         test_zeros_sequence);
    g_test_add_data_func("/core/parser/zeros/regex/sequence", GINT_TO_POINTER(PB_REGULAR),
                         test_zeros_sequence);
    g_test_add_data_func("/core/parser/zeros/ll/sequence", GINT_TO_POINTER(PB_LL),
                         test_zeros_sequence);
    g_test_add_data_func("/core/parser/zeros/lalr/sequence", GINT_TO_POINTER(PB_LALR),
                         test_zeros_sequence);
    g_test_add_data_func("/core/parser/zeros/glr/sequence", GINT_TO_POINTER(PB_GLR),
                         test_zeros_sequence);
    g_test_add_func("/core/parser/zeros/packrat/non_byte_aligned",
                    test_zeros_non_byte_aligned_packrat);
    g_test_add_func("/core/parser/zeros/packrat/diagnostic", test_zeros_diagnostic);
    g_test_add_func("/core/parser/zeros/packrat/partial_diagnostic", test_zeros_partial_diagnostic);
    g_test_add_func("/core/parser/zeros/packrat/mid_byte_diagnostic",
                    test_zeros_mid_byte_diagnostic);

    g_test_add_data_func("/core/parser/zeros/packrat/empty", GINT_TO_POINTER(PB_PACKRAT),
                         test_zeros_empty);
    g_test_add_data_func("/core/parser/zeros/regex/empty", GINT_TO_POINTER(PB_REGULAR),
                         test_zeros_empty);
    g_test_add_data_func("/core/parser/zeros/ll/empty", GINT_TO_POINTER(PB_LL), test_zeros_empty);
    g_test_add_data_func("/core/parser/zeros/lalr/empty", GINT_TO_POINTER(PB_LALR),
                         test_zeros_empty);
    g_test_add_data_func("/core/parser/zeros/glr/empty", GINT_TO_POINTER(PB_GLR), test_zeros_empty);
}
