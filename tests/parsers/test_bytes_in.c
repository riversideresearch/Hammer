/* Copyright (c) 2026 Riverside Research */
#include "hammer.h"
#include "test_suite.h"

#include <glib.h>

static void test_bytes_in(gconstpointer backend) {
    HParserBackend selected = (HParserBackend)GPOINTER_TO_INT(backend);
    const uint8_t options[] = {'A', 'B', 'C', '-'};
    HParser *parser = h_bytes_in(4, options, sizeof(options));

    g_check_parse_match(parser, selected, "AB-C", 4, "<41.42.2d.43>");
    g_check_parse_match(parser, selected, "AB-C!", 5, "<41.42.2d.43>");
    g_check_parse_failed(parser, selected, "ABXC", 4);
    g_check_parse_failed(parser, selected, "AB-", 3);
    h_parser_free(parser);
}

static void test_bytes_in_empty_charset(gconstpointer backend) {
    HParserBackend selected = (HParserBackend)GPOINTER_TO_INT(backend);
    HParser *parser = h_bytes_in(2, NULL, 0);

    g_check_parse_failed(parser, selected, "\x00\x00", 2);
    h_parser_free(parser);
}

static void test_bytes_in_zero_length(gconstpointer backend) {
    HParserBackend selected = (HParserBackend)GPOINTER_TO_INT(backend);
    const uint8_t options[] = {'A'};
    HParser *parser = h_bytes_in(0, options, sizeof(options));

    g_check_parse_match(parser, selected, "", 0, "<>");
    h_parser_free(parser);
}

static void test_bytes_in_zero_length_prefix(gconstpointer backend) {
    HParserBackend selected = (HParserBackend)GPOINTER_TO_INT(backend);
    const uint8_t options[] = {'A'};
    HParser *parser = h_bytes_in(0, options, sizeof(options));

    g_check_parse_match(parser, selected, "\xff", 1, "<>");
    h_parser_free(parser);
}

void register_bytes_in_tests(void) {
    g_test_add_data_func("/core/parser/packrat/bytes_in", GINT_TO_POINTER(PB_PACKRAT),
                         test_bytes_in);
    g_test_add_data_func("/core/parser/regex/bytes_in", GINT_TO_POINTER(PB_REGULAR), test_bytes_in);
    g_test_add_data_func("/core/parser/ll/bytes_in", GINT_TO_POINTER(PB_LL), test_bytes_in);
    g_test_add_data_func("/core/parser/lalr/bytes_in", GINT_TO_POINTER(PB_LALR), test_bytes_in);
    g_test_add_data_func("/core/parser/glr/bytes_in", GINT_TO_POINTER(PB_GLR), test_bytes_in);
    g_test_add_data_func("/core/parser/packrat/bytes_in_empty_charset", GINT_TO_POINTER(PB_PACKRAT),
                         test_bytes_in_empty_charset);
    g_test_add_data_func("/core/parser/regex/bytes_in_empty_charset", GINT_TO_POINTER(PB_REGULAR),
                         test_bytes_in_empty_charset);
    g_test_add_data_func("/core/parser/ll/bytes_in_empty_charset", GINT_TO_POINTER(PB_LL),
                         test_bytes_in_empty_charset);
    g_test_add_data_func("/core/parser/lalr/bytes_in_empty_charset", GINT_TO_POINTER(PB_LALR),
                         test_bytes_in_empty_charset);
    g_test_add_data_func("/core/parser/glr/bytes_in_empty_charset", GINT_TO_POINTER(PB_GLR),
                         test_bytes_in_empty_charset);
    g_test_add_data_func("/core/parser/packrat/bytes_in_zero_length", GINT_TO_POINTER(PB_PACKRAT),
                         test_bytes_in_zero_length);
    g_test_add_data_func("/core/parser/regex/bytes_in_zero_length", GINT_TO_POINTER(PB_REGULAR),
                         test_bytes_in_zero_length);
    g_test_add_data_func("/core/parser/ll/bytes_in_zero_length", GINT_TO_POINTER(PB_LL),
                         test_bytes_in_zero_length);
    g_test_add_data_func("/core/parser/lalr/bytes_in_zero_length", GINT_TO_POINTER(PB_LALR),
                         test_bytes_in_zero_length);
    g_test_add_data_func("/core/parser/glr/bytes_in_zero_length", GINT_TO_POINTER(PB_GLR),
                         test_bytes_in_zero_length);
    /*
     * Context-free backends require a top-level nullable production to be
     * followed immediately by end-of-input, so prefix matching is packrat-only.
     */
    g_test_add_data_func("/core/parser/packrat/bytes_in_zero_length_prefix",
                         GINT_TO_POINTER(PB_PACKRAT), test_bytes_in_zero_length_prefix);
}
