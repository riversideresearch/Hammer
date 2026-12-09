/* Copyright (c) 2026 Riverside Research */
#include "hammer.h"
#include "test_suite.h"

#include <glib.h>

static void test_bounded_bytes(gconstpointer backend) {
    HParserBackend selected = (HParserBackend)GPOINTER_TO_INT(backend);
    HParser *parser = h_bounded_bytes(3, 0x10, 0x20);

    g_check_parse_match(parser, selected, "\x10\x18\x20", 3, "<10.18.20>");
    g_check_parse_failed(parser, selected, "\x0f\x18\x20", 3);
    g_check_parse_failed(parser, selected, "\x10\x21\x20", 3);
    g_check_parse_failed(parser, selected, "\x10\x18", 2);
    g_check_parse_match(parser, selected, "\x10\x18\x20\xff", 4, "<10.18.20>");
}

static void test_bounded_bytes_zero_length(gconstpointer backend) {
    HParserBackend selected = (HParserBackend)GPOINTER_TO_INT(backend);
    HParser *parser = h_bounded_bytes(0, 0x10, 0x20);

    g_check_parse_match(parser, selected, "", 0, "<>");
    g_check_parse_match(parser, selected, "\xff", 1, "<>");
}

void register_bounded_bytes_tests(void) {
    g_test_add_data_func("/core/parser/packrat/bounded_bytes", GINT_TO_POINTER(PB_PACKRAT),
                         test_bounded_bytes);
    g_test_add_data_func("/core/parser/packrat/bounded_bytes_zero_length",
                         GINT_TO_POINTER(PB_PACKRAT), test_bounded_bytes_zero_length);
}
