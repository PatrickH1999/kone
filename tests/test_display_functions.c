#include "test_display_functions.h"

static Display display;
static CPU cpu;

static void setup() {
    cpu_init(&cpu);
    cpu_reset(&cpu);
    display_reset(&display);
}

int main() {
    TEST_MODULE_BEGIN("display_functions", 9);
    RUN_TEST(test_display_reset);
    RUN_TEST(test_display_push_char_basic);
    RUN_TEST(test_display_push_char_col_wrap);
    RUN_TEST(test_display_push_char_row_wrap);
    RUN_TEST(test_display_push_char_backspace);
    RUN_TEST(test_display_push_char_backspace_after_wrap);
    RUN_TEST(test_display_version_counts_changes);
    RUN_TEST(test_display_fetch_set);
    RUN_TEST(test_display_fetch_no_set);
    TEST_MODULE_END("display_functions", 9);
    return TEST_EXIT_CODE;
}

void test_display_reset() {
    setup();
    // fill with junk then reset
    memset(display.DM, 0xFF, sizeof(display.DM));
    display.DRP = 5;
    display.DCP = 10;
    display_reset(&display);
    assert(display.DRP == 0);
    assert(display.DCP == 0);
    for (int i = 0; i < DISP_NROWS * DISP_NCOLS; i++)
        assert(display.DM[i] == 0);
}

void test_display_push_char_basic() {
    setup();
    display_push_char(&display, 'A');
    assert(display.DM[0] == 'A');
    assert(display.DCP == 1);
    assert(display.DRP == 0);
    display_push_char(&display, 'B');
    assert(display.DM[1] == 'B');
    assert(display.DCP == 2);
}

void test_display_push_char_col_wrap() {
    setup();
    // fill entire first row
    for (int j = 0; j < DISP_NCOLS; j++)
        display_push_char(&display, 'X');
    // after last col, DCP should wrap and DRP should advance
    assert(display.DCP == 0);
    assert(display.DRP == 1);
    // next row should be cleared
    int next_row = (0 + 1) % DISP_NROWS;
    for (int j = 0; j < DISP_NCOLS; j++)
        assert(display.DM[next_row * DISP_NCOLS + j] == 0);
}

void test_display_push_char_row_wrap() {
    setup();
    // fill all rows
    for (int i = 0; i < DISP_NROWS * DISP_NCOLS; i++)
        display_push_char(&display, 'Z');
    // the last cell stays shown until the next char clears the display
    for (int i = 0; i < DISP_NROWS * DISP_NCOLS; i++)
        assert(display.DM[i] == 'Z');
    display_push_char(&display, 'A');
    assert(display.DM[0] == 'A');
    assert(display.DRP == 0);
    assert(display.DCP == 1);
    for (int i = 1; i < DISP_NROWS * DISP_NCOLS; i++)
        assert(display.DM[i] == 0);
}

void test_display_push_char_backspace_after_wrap() {
    setup();
    const int last = DISP_NROWS * DISP_NCOLS - 1;
    for (int i = 0; i <= last; i++)
        display_push_char(&display, 'Z');
    display_push_char(&display, DISP_ASCII_BS); // erases the last cell
    assert(display.DM[last] == 0);
    assert(display.DM[last - 1] == 'Z');
    display_push_char(&display, 'Y'); // takes the erased cell, no clear
    assert(display.DM[last] == 'Y');
    assert(display.DM[0] == 'Z');
}

void test_display_version_counts_changes() {
    setup();
    const uint32_t v0 = display_version(&display);
    display_push_char(&display, DISP_ASCII_BS); // nothing to erase
    assert(display_version(&display) == v0);
    display_push_char(&display, 'A');
    assert(display_version(&display) == v0 + 1);
}

void test_display_push_char_backspace() {
    setup();
    display_push_char(&display, 'A');
    display_push_char(&display, 'B');
    display_push_char(&display, DISP_ASCII_BS);
    assert(display.DCP == 1);
    assert(display.DM[1] == 0); // 'B' erased
    assert(display.DM[0] == 'A');
    // the next char takes the erased cell
    display_push_char(&display, 'C');
    assert(display.DM[1] == 'C');
    assert(display.DCP == 2);
    // at the start of a row a backspace does nothing
    display_push_char(&display, DISP_ASCII_BS);
    display_push_char(&display, DISP_ASCII_BS);
    display_push_char(&display, DISP_ASCII_BS);
    assert(display.DCP == 0);
    assert(display.DRP == 0);
}

void test_display_fetch_set() {
    setup();
    cpu.R[REG_ID_DISP_CHAR] = 'H';
    cpu.R[REG_ID_DISP_SET] = 1;
    display_fetch(&cpu, &display);
    assert(display.DM[0] == 'H');
    assert(cpu.R[REG_ID_DISP_SET] == 0); // should be cleared
}

void test_display_fetch_no_set() {
    setup();
    cpu.R[REG_ID_DISP_CHAR] = 'X';
    cpu.R[REG_ID_DISP_SET] = 0;
    display_fetch(&cpu, &display);
    assert(display.DM[0] == 0); // nothing pushed
}
