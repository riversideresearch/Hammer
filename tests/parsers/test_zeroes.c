/* Copyright (c) 2026 Riverside Research */
#include "hammer.h"
#include "test_suite.h"

#include <glib.h>

static HParser *zeroes_then_end(size_t bits) { return h_sequence(h_zeroes(bits), h_end_p(), NULL); }

static void test_zeroes_byte_aligned(gconstpointer backend) {
    HParserBackend be = (HParserBackend)GPOINTER_TO_INT(backend);
    const uint8_t zeroes[] = {0x00, 0x00};
    const uint8_t nonzero[] = {0x00, 0x01};

    g_check_parse_ok(zeroes_then_end(16), be, zeroes, sizeof(zeroes));
    g_check_parse_failed(zeroes_then_end(16), be, nonzero, sizeof(nonzero));
    g_check_parse_failed(zeroes_then_end(16), be, zeroes, 1);
    g_check_parse_failed(h_zeroes(16), be, nonzero, sizeof(nonzero));
    g_check_parse_failed(h_zeroes(16), be, zeroes, 1);
}

static void test_zeroes_no_result(gconstpointer backend) {
    HParserBackend be = (HParserBackend)GPOINTER_TO_INT(backend);
    const uint8_t input[] = {0x00, 0x00};
    HParser *parser = h_zeroes(16);
    HParseResult *result;

    g_assert_cmpint(h_compile(parser, be, NULL), ==, 0);
    result = h_parse(parser, input, sizeof(input));
    g_assert_nonnull(result);
    g_assert_null(result->ast);
    h_parse_result_free(result);
}

static void test_zeroes_bit_aligned_packrat(void) {
    const uint8_t zeroes[] = {0x00, 0x00};
    const uint8_t nonzero[] = {0x20};
    HParser *parser;
    HParseResult *result;

    parser = h_zeroes(13);
    g_assert_cmpint(h_compile(parser, PB_PACKRAT, NULL), ==, 0);
    result = h_parse_bits(parser, zeroes, 13);
    g_assert_nonnull(result);
    g_assert_null(result->ast);
    h_parse_result_free(result);

    parser = h_zeroes(3);
    g_assert_cmpint(h_compile(parser, PB_PACKRAT, NULL), ==, 0);
    g_assert_null(h_parse_bits(parser, nonzero, 3));

    parser = h_zeroes(9);
    g_assert_cmpint(h_compile(parser, PB_PACKRAT, NULL), ==, 0);
    g_assert_null(h_parse_bits(parser, zeroes, 8));
}

static void test_zeroes_empty(gconstpointer backend) {
    HParserBackend be = (HParserBackend)GPOINTER_TO_INT(backend);
    HParser *parser = h_zeroes(0);
    HParseResult *result;

    g_assert_cmpint(h_compile(parser, be, NULL), ==, 0);
    result = h_parse(parser, NULL, 0);
    g_assert_nonnull(result);
    g_assert_null(result->ast);
    h_parse_result_free(result);
}

void register_zeroes_tests(void) {
    g_test_add_data_func("/core/parser/zeroes/packrat/byte_aligned", GINT_TO_POINTER(PB_PACKRAT),
                         test_zeroes_byte_aligned);
    g_test_add_data_func("/core/parser/zeroes/regex/byte_aligned", GINT_TO_POINTER(PB_REGULAR),
                         test_zeroes_byte_aligned);
    g_test_add_data_func("/core/parser/zeroes/ll/byte_aligned", GINT_TO_POINTER(PB_LL),
                         test_zeroes_byte_aligned);
    g_test_add_data_func("/core/parser/zeroes/lalr/byte_aligned", GINT_TO_POINTER(PB_LALR),
                         test_zeroes_byte_aligned);
    g_test_add_data_func("/core/parser/zeroes/glr/byte_aligned", GINT_TO_POINTER(PB_GLR),
                         test_zeroes_byte_aligned);

    g_test_add_data_func("/core/parser/zeroes/packrat/no_result", GINT_TO_POINTER(PB_PACKRAT),
                         test_zeroes_no_result);
    g_test_add_data_func("/core/parser/zeroes/regex/no_result", GINT_TO_POINTER(PB_REGULAR),
                         test_zeroes_no_result);
    g_test_add_data_func("/core/parser/zeroes/ll/no_result", GINT_TO_POINTER(PB_LL),
                         test_zeroes_no_result);
    g_test_add_data_func("/core/parser/zeroes/lalr/no_result", GINT_TO_POINTER(PB_LALR),
                         test_zeroes_no_result);
    g_test_add_data_func("/core/parser/zeroes/glr/no_result", GINT_TO_POINTER(PB_GLR),
                         test_zeroes_no_result);

    g_test_add_func("/core/parser/zeroes/packrat/bit_aligned", test_zeroes_bit_aligned_packrat);

    g_test_add_data_func("/core/parser/zeroes/packrat/empty", GINT_TO_POINTER(PB_PACKRAT),
                         test_zeroes_empty);
    g_test_add_data_func("/core/parser/zeroes/regex/empty", GINT_TO_POINTER(PB_REGULAR),
                         test_zeroes_empty);
    g_test_add_data_func("/core/parser/zeroes/ll/empty", GINT_TO_POINTER(PB_LL), test_zeroes_empty);
    g_test_add_data_func("/core/parser/zeroes/lalr/empty", GINT_TO_POINTER(PB_LALR),
                         test_zeroes_empty);
    g_test_add_data_func("/core/parser/zeroes/glr/empty", GINT_TO_POINTER(PB_GLR),
                         test_zeroes_empty);
}
