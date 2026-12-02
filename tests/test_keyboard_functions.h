#ifndef TEST_KEYBOARD_FUNCTIONS_H
#define TEST_KEYBOARD_FUNCTIONS_H

#include <assert.h>
#include <unistd.h>

#include "../src/kone/cpu_functions.h"
#include "../src/kone/keyboard_functions.h"
#include "test_common.h"

void test_keyboard_get_char_reads_available_byte();
void test_keyboard_get_char_returns_neg1_when_no_input();
void test_keyboard_push_cpu_sets_char_in_range();
void test_keyboard_push_cpu_drops_out_of_range_char();
void test_keyboard_push_cpu_passes_backspace_through();
void test_keyboard_push_cpu_passes_enter_through();
void test_keyboard_push_cpu_normalizes_cr_to_enter();
void test_keyboard_push_cpu_no_input_leaves_registers_unset();
void test_keyboard_push_cpu_waits_for_acknowledge();
void test_keyboard_wait_returns_on_input_and_end();

#endif
