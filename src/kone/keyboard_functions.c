#include "keyboard_functions.h"

#include <stdlib.h>

static struct termios g_orig_termios;

void keyboard_init() {
    tcgetattr(STDIN_FILENO, &g_orig_termios);
    struct termios raw = g_orig_termios;
    raw.c_lflag &= ~(ICANON | ECHO);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
}

void keyboard_cleanup(const int sig) {
    (void)sig;
    tcsetattr(STDIN_FILENO, TCSANOW, &g_orig_termios);
    _exit(0); // exit() is not async-signal-safe
}

int keyboard_get_char() {
    unsigned char char_;
    const int n = read(STDIN_FILENO, &char_, 1);
    return n == 1 ? char_ : -1;
}

// Waits until the program has acknowledged the last char (R16 back to 0), so
// keys typed meanwhile queue in the tty instead of overwriting R17, as the
// hardware keyboard does. Acquire/release pair with the cpu's LDR/STR.
void keyboard_push_cpu(CPU *cpu) {
    if (__atomic_load_n(&cpu->R[REG_ID_KEYBOARD_SET], __ATOMIC_ACQUIRE) != 0)
        return;
    int char_ = keyboard_get_char();
    if (char_ == -1) return;
    if (char_ == 13) char_ = KEYBOARD_ASCII_ENTER; // normalize CR to LF
    // Other control bytes (ESC, ^A, ...) are dropped, so the program never
    // mistakes them for a typed char.
    if (!(KEYBOARD_ASCII_LO <= char_ && char_ <= KEYBOARD_ASCII_HI) &&
        char_ != KEYBOARD_ASCII_BS && char_ != KEYBOARD_ASCII_ENTER &&
        char_ != KEYBOARD_ASCII_TAB)
        return;
    cpu->R[REG_ID_KEYBOARD_CHAR] = char_;
    __atomic_store_n(&cpu->R[REG_ID_KEYBOARD_SET], 1, __ATOMIC_RELEASE);
}
