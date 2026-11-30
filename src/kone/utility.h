#ifndef UTILITY_H
#define UTILITY_H

#include <stdint.h>

#include "args.h"
#include "cpu_struct.h"
#include "display_struct.h"

void print_out(const CPU *cpu, const char *cpu_msg, const Display *display,
               const Args *args);
void out_cleanup(int sig);
void sleep_ns(long ns);
uint8_t brl8(uint8_t x, unsigned n);
uint8_t brr8(uint8_t x, unsigned n);
void print_bin(uint8_t x);

// Inline: the cpu calls these several times per instruction.
static inline void addr_convert_8_to_16(uint16_t *addr16,
                                        const uint8_t addr8[2]) {
    *addr16 = (uint16_t)((addr8[1] << 8) | addr8[0]);
}

static inline void addr_convert_16_to_8(uint8_t addr8[2],
                                        const uint16_t addr16) {
    addr8[0] = (uint8_t)(addr16 & 0xFF);
    addr8[1] = (uint8_t)(addr16 >> 8);
}

// Position of the highest set bit, -1 for 0.
static inline int get_pos_first_1_in_byte(const uint8_t byte) {
    for (int pos = 7; pos >= 0; pos--)
        if ((byte >> pos) & 1) return pos;
    return -1;
}

#endif
