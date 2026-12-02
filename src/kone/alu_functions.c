#include "alu_functions.h"

#include <stdint.h>
#include <stdio.h>

#include "cpu_functions.h"
#include "display_functions.h"
#include "utility.h"

// The release store in STR and the acquire load in LDR order the device
// handshake (R16-R19) against the display and keyboard processes; on x86
// both are plain moves.
//
// msg is NULL unless -v2; the if (msg) guards are what make that work.

static inline uint16_t sp_read(const CPU *cpu) {
    const uint8_t SP8[2] = {*(cpu->SP[0]), *(cpu->SP[1])};
    uint16_t SP16;
    addr_convert_8_to_16(&SP16, SP8);
    return SP16;
}

static inline void sp_write(const CPU *cpu, const uint16_t SP16) {
    uint8_t SP8[2];
    addr_convert_16_to_8(SP8, SP16);
    *(cpu->SP[0]) = SP8[0];
    *(cpu->SP[1]) = SP8[1];
}

void alu_not(const CPU *cpu, char *msg, const size_t msg_size) {
    *cpu->I = *cpu->A;
    *cpu->A = ~(*cpu->I);
    if (msg) snprintf(msg, msg_size, "NOT");
}

void alu_bsl(const CPU *cpu, char *msg, const size_t msg_size) {
    *cpu->I = *cpu->A;
    *cpu->A = *cpu->I << 1;
    if (msg) snprintf(msg, msg_size, "BSL");
}

void alu_bsr(const CPU *cpu, char *msg, const size_t msg_size) {
    *cpu->I = *cpu->A;
    *cpu->A = *cpu->I >> 1;
    if (msg) snprintf(msg, msg_size, "BSR");
}

void alu_brl(const CPU *cpu, char *msg, const size_t msg_size) {
    *cpu->I = *cpu->A;
    *cpu->A = brl8(*cpu->I, 1);
    if (msg) snprintf(msg, msg_size, "BRL");
}

void alu_brr(const CPU *cpu, char *msg, const size_t msg_size) {
    *cpu->I = *cpu->A;
    *cpu->A = brr8(*cpu->I, 1);
    if (msg) snprintf(msg, msg_size, "BRR");
}

void alu_psh(CPU *cpu, char *msg, const size_t msg_size) {
    const uint16_t SP16 = sp_read(cpu) - 1;
    cpu->M[SP16] = *cpu->A;
    sp_write(cpu, SP16);
    if (msg) snprintf(msg, msg_size, "PSH");
}

void alu_pop(CPU *cpu, char *msg, const size_t msg_size) {
    const uint16_t SP16 = sp_read(cpu);
    *cpu->A = cpu->M[SP16];
    cpu->M[SP16] = 0;
    sp_write(cpu, SP16 + 1);
    if (msg) snprintf(msg, msg_size, "POP");
}

void alu_ret(CPU *cpu, char *msg, const size_t msg_size) {
    uint16_t SP16 = sp_read(cpu);
    *(cpu->PC[1]) = cpu->M[SP16];
    cpu->M[SP16] = 0;
    SP16++;
    *(cpu->PC[0]) = cpu->M[SP16];
    cpu->M[SP16] = 0;
    SP16++;
    sp_write(cpu, SP16);
    if (msg) snprintf(msg, msg_size, "RET");
}

void alu_ldr(const CPU *cpu, char *msg, const size_t msg_size) {
    const uint8_t reg_id = *cpu->IR[1] & 0b00011111;
    *cpu->A = __atomic_load_n(&cpu->R[reg_id], __ATOMIC_ACQUIRE);
    if (msg) snprintf(msg, msg_size, "LDR %d", reg_id);
}

void alu_str(CPU *cpu, char *msg, const size_t msg_size) {
    const uint8_t reg_id = *cpu->IR[1] & 0b00011111;
    __atomic_store_n(&cpu->R[reg_id], *cpu->A, __ATOMIC_RELEASE);
    // The display lives in shared memory, so the cpu takes the char over
    // itself instead of waiting for the display process to poll R18.
    if (reg_id == REG_ID_DISP_SET && cpu->display)
        display_fetch(cpu, cpu->display);
    if (msg) snprintf(msg, msg_size, "STR %d", reg_id);
}

void alu_orr(const CPU *cpu, char *msg, const size_t msg_size) {
    const uint8_t reg_id = *cpu->IR[1] & 0b00011111;
    *cpu->I = *cpu->A;
    *cpu->A = *cpu->I | cpu->R[reg_id];
    if (msg) snprintf(msg, msg_size, "ORR %d", reg_id);
}

void alu_and(const CPU *cpu, char *msg, const size_t msg_size) {
    const uint8_t reg_id = *cpu->IR[1] & 0b00011111;
    *cpu->I = *cpu->A;
    *cpu->A = *cpu->I & cpu->R[reg_id];
    if (msg) snprintf(msg, msg_size, "AND %d", reg_id);
}

void alu_xor(const CPU *cpu, char *msg, const size_t msg_size) {
    const uint8_t reg_id = *cpu->IR[1] & 0b00011111;
    *cpu->I = *cpu->A;
    *cpu->A = *cpu->I ^ cpu->R[reg_id];
    if (msg) snprintf(msg, msg_size, "XOR %d", reg_id);
}

void alu_add(const CPU *cpu, char *msg, const size_t msg_size) {
    const uint8_t reg_id = *cpu->IR[1] & 0b00011111;
    *cpu->I = *cpu->A;
    *cpu->A = *cpu->I + cpu->R[reg_id];
    cpu_set_flag(cpu, FLAG_POS_CARRY, (*cpu->A < *cpu->I));
    if (msg) snprintf(msg, msg_size, "ADD %d", reg_id);
}

void alu_ldi(const CPU *cpu, char *msg, const size_t msg_size) {
    const uint8_t imm = *cpu->IR[1];
    *cpu->A = imm;
    if (msg) snprintf(msg, msg_size, "LDI %d", imm);
}

void alu_ldm(const CPU *cpu, char *msg, const size_t msg_size) {
    uint16_t addr16;
    const uint8_t addr8[2] = {*(cpu->IR[1]), *(cpu->IR[2])};
    addr_convert_8_to_16(&addr16, addr8);
    *cpu->A = cpu->M[addr16];
    if (msg) snprintf(msg, msg_size, "LDM %d", addr16);
}

void alu_stm(CPU *cpu, char *msg, const size_t msg_size) {
    uint16_t addr16;
    const uint8_t addr8[2] = {*(cpu->IR[1]), *(cpu->IR[2])};
    addr_convert_8_to_16(&addr16, addr8);
    cpu->M[addr16] = *cpu->A;
    if (msg) snprintf(msg, msg_size, "STM %d", addr16);
}

void alu_jmp(const CPU *cpu, char *msg, const size_t msg_size) {
    *(cpu->PC[0]) = *(cpu->IR[1]);
    *(cpu->PC[1]) = *(cpu->IR[2]);
    if (!msg) return;
    uint16_t addr16;
    const uint8_t addr8[2] = {*(cpu->IR[1]), *(cpu->IR[2])};
    addr_convert_8_to_16(&addr16, addr8);
    snprintf(msg, msg_size, "JMP %d", addr16);
}

void alu_jc0(const CPU *cpu, char *msg, const size_t msg_size) {
    if (!cpu_get_flag(cpu, FLAG_POS_CARRY)) {
        *(cpu->PC[0]) = *(cpu->IR[1]);
        *(cpu->PC[1]) = *(cpu->IR[2]);
    }
    if (!msg) return;
    uint16_t addr16;
    const uint8_t addr8[2] = {*(cpu->IR[1]), *(cpu->IR[2])};
    addr_convert_8_to_16(&addr16, addr8);
    snprintf(msg, msg_size, "JC0 %d", addr16);
}

void alu_jc1(const CPU *cpu, char *msg, const size_t msg_size) {
    if (cpu_get_flag(cpu, FLAG_POS_CARRY)) {
        *(cpu->PC[0]) = *(cpu->IR[1]);
        *(cpu->PC[1]) = *(cpu->IR[2]);
    }
    if (!msg) return;
    uint16_t addr16;
    const uint8_t addr8[2] = {*(cpu->IR[1]), *(cpu->IR[2])};
    addr_convert_8_to_16(&addr16, addr8);
    snprintf(msg, msg_size, "JC1 %d", addr16);
}

void alu_ja0(const CPU *cpu, char *msg, const size_t msg_size) {
    if (*cpu->A == 0) {
        *(cpu->PC[0]) = *(cpu->IR[1]);
        *(cpu->PC[1]) = *(cpu->IR[2]);
    }
    if (!msg) return;
    uint16_t addr16;
    const uint8_t addr8[2] = {*(cpu->IR[1]), *(cpu->IR[2])};
    addr_convert_8_to_16(&addr16, addr8);
    snprintf(msg, msg_size, "JA0 %d", addr16);
}

void alu_ja1(const CPU *cpu, char *msg, const size_t msg_size) {
    if (*cpu->A != 0) {
        *(cpu->PC[0]) = *(cpu->IR[1]);
        *(cpu->PC[1]) = *(cpu->IR[2]);
    }
    if (!msg) return;
    uint16_t addr16;
    const uint8_t addr8[2] = {*(cpu->IR[1]), *(cpu->IR[2])};
    addr_convert_8_to_16(&addr16, addr8);
    snprintf(msg, msg_size, "JA1 %d", addr16);
}

void alu_cll(CPU *cpu, char *msg, const size_t msg_size) {
    uint16_t SP16 = sp_read(cpu);
    SP16--;
    cpu->M[SP16] = *cpu->PC[0];
    SP16--;
    cpu->M[SP16] = *cpu->PC[1];
    sp_write(cpu, SP16);
    *(cpu->PC[0]) = *(cpu->IR[1]);
    *(cpu->PC[1]) = *(cpu->IR[2]);
    if (!msg) return;
    uint16_t addr16;
    const uint8_t addr8[2] = {*(cpu->IR[1]), *(cpu->IR[2])};
    addr_convert_8_to_16(&addr16, addr8);
    snprintf(msg, msg_size, "CLL %d", addr16);
}
