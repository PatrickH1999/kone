#include "display_functions.h"

void display_reset(Display *display) {
    memset(display->DM, 0, sizeof(display->DM));

    display->DRP = 0;
    display->DCP = 0;
}

void display_print(const Display *display) {
    // One fwrite per frame: with -l this runs every cycle.
    char frame[DISP_NROWS * (DISP_NCOLS + 1)];
    char *p = frame;
    for (int i = 0; i < DISP_NROWS; i++) {
        for (int j = 0; j < DISP_NCOLS; j++) {
            const uint8_t char_ = display->DM[i * DISP_NCOLS + j];
            *p++ = (DISP_ASCII_LO <= char_ && char_ <= DISP_ASCII_HI) ? char_
                                                                      : ' ';
        }
        *p++ = '\n';
    }
    fwrite(frame, 1, sizeof(frame), stdout);
}

void display_push_char(Display *display, const char char_) {
    // Backspace steps the column pointer back onto the previous cell and
    // clears it. It stops at the start of a row: the row above has already
    // scrolled past, so there is nothing left there to erase.
    if (char_ == DISP_ASCII_BS) {
        if (display->DCP > 0) {
            (display->DCP)--;
            display->DM[(display->DRP * DISP_NCOLS) + display->DCP] = 0;
        }
        return;
    }

    uint16_t DP16 = (display->DRP * DISP_NCOLS) + display->DCP;
    display->DM[DP16] = char_;
    if (display->DCP < (DISP_NCOLS - 1)) {
        (display->DCP)++;
    } else { // Case: Last column
        if (display->DRP < (DISP_NROWS - 1)) {
            display->DCP = 0;
            display->DRP = (display->DRP + 1) % DISP_NROWS;
            // clean up next row:
            for (int j = 0; j < DISP_NCOLS; j++) {
                DP16 = (display->DRP * DISP_NCOLS) + j;
                display->DM[DP16] = 0;
            }
        } else { // Last cell: wrap to the top and clear; there is no scroll.
            display->DCP = 0;
            display->DRP = 0;
            memset(display->DM, 0, sizeof(display->DM));
        }
    }
}

// Acquire/release pair with the cpu's STR/LDR, so R19 is read after the set
// bit and before the clear that lets the program write the next char.
void display_fetch(CPU *cpu, Display *display) {
    if (__atomic_load_n(&cpu->R[REG_ID_DISP_SET], __ATOMIC_ACQUIRE) != 0) {
        const char char_ = cpu->R[REG_ID_DISP_CHAR];
        display_push_char(display, char_);
        __atomic_store_n(&cpu->R[REG_ID_DISP_SET], 0, __ATOMIC_RELEASE);
    }
}
