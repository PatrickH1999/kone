#include "utility.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#include "cpu_functions.h"
#include "display_functions.h"

void print_out(const CPU *cpu, const char *cpu_msg, const Display *display,
               const Args *args) {
    if (!args->log) printf("\033[3J\033[H\033[2J"); // clear screen
    display_print(display);
    if (args->v > 0) cpu_print_count(cpu);
    if (args->v > 1) printf("\tExecuted: %s\n", cpu_msg);
    if (args->v > 2) cpu_print_state(cpu);
}

// A signal handler: write() and _exit() only, stdio is not async-signal-safe.
// A half-drawn frame still in the stdout buffer is dropped with the screen.
void out_cleanup(const int sig) {
    (void)sig;
    static const char restore[] = "\033[?25h\033[?1049l"; // cursor, screen
    write(STDOUT_FILENO, restore, sizeof(restore) - 1);
    _exit(0);
}

void sleep_ns(const long ns) {
    const struct timespec ts = {.tv_sec = ns / 1000000000L,
                                .tv_nsec = ns % 1000000000L};
    nanosleep(&ts, NULL);
}

uint8_t brl8(const uint8_t x, unsigned n) {
    n &= 7; // n mod 8
    return (x << n) | (x >> (8 - n));
}

uint8_t brr8(const uint8_t x, unsigned n) {
    n &= 7; // n mod 8
    return (x >> n) | (x << (8 - n));
}

void print_bin(const uint8_t x) {
    for (int i = 7; i >= 0; i--) {
        printf("%d", (x >> i) & 1);
    }
}
