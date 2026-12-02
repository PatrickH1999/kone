#ifndef TEST_DISPLAY_FUNCTIONS_H
#define TEST_DISPLAY_FUNCTIONS_H

#include <assert.h>

#include "../src/kone/display_functions.h"
#include "../src/kone/cpu_functions.h"
#include "test_common.h"

void test_display_reset();
void test_display_push_char_basic();
void test_display_push_char_col_wrap();
void test_display_push_char_row_wrap();
void test_display_push_char_backspace();
void test_display_push_char_backspace_after_wrap();
void test_display_version_counts_changes();
void test_display_fetch_set();
void test_display_fetch_no_set();

#endif
