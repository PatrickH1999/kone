#include "test_cpu_functions.h"

int main() {
    CPU cpu;

    TEST_MODULE_BEGIN("cpu_functions", 5);
    RUN_TEST(test_cpu_init, &cpu);
    RUN_TEST(test_cpu_reset, &cpu);
    RUN_TEST(test_cpu_get_flag, &cpu);
    RUN_TEST(test_cpu_set_flag, &cpu);
    RUN_TEST(test_cpu_boot_file_size, &cpu);
    TEST_MODULE_END("cpu_functions", 5);
    return TEST_EXIT_CODE;
}

void test_cpu_init(CPU *cpu) {
    cpu_init(cpu);
    cpu_reset(cpu);
    // pointers should point into R at correct indices
    assert(cpu->SP[0] == &cpu->R[22]);
    assert(cpu->SP[1] == &cpu->R[23]);
    assert(cpu->I == &cpu->R[24]);
    assert(cpu->A == &cpu->R[25]);
    assert(cpu->F == &cpu->R[26]);
    assert(cpu->IR[0] == &cpu->R[27]);
    assert(cpu->IR[1] == &cpu->R[28]);
    assert(cpu->IR[2] == &cpu->R[29]);
    assert(cpu->PC[0] == &cpu->R[30]);
    assert(cpu->PC[1] == &cpu->R[31]);
}

void test_cpu_reset(CPU *cpu) {
    cpu_init(cpu);
    cpu_reset(cpu);
    // cycle should be 0
    assert(cpu->cycle == 0);
    // PC should be 0
    uint16_t PC16;
    uint8_t PC8[2] = {*cpu->PC[0], *cpu->PC[1]};
    addr_convert_8_to_16(&PC16, PC8);
    assert(PC16 == 0);
    // SP should be MEM_SIZE - DISP_NCOLS*DISP_NROWS - 1
    uint16_t SP16;
    uint8_t SP8[2] = {*cpu->SP[0], *cpu->SP[1]};
    addr_convert_8_to_16(&SP16, SP8);
    assert(SP16 == MEM_SIZE - (DISP_NCOLS * DISP_NROWS) - 1);
    // R and M should be zeroed (except SP/PC set above)
    for (int i = 0; i < 22; i++)
        assert(cpu->R[i] == 0);
    for (int i = 0; i < MEM_SIZE; i++)
        assert(cpu->M[i] == 0);
}

void test_cpu_get_flag(CPU *cpu) {
    cpu_init(cpu);
    cpu_reset(cpu);
    *cpu->F = 0b00000000;
    assert(cpu_get_flag(cpu, 0) == 0);
    assert(cpu_get_flag(cpu, 7) == 0);
    *cpu->F = 0b00000001;
    assert(cpu_get_flag(cpu, 0) == 1);
    assert(cpu_get_flag(cpu, 1) == 0);
    *cpu->F = 0b10000000;
    assert(cpu_get_flag(cpu, 7) == 1);
    assert(cpu_get_flag(cpu, 0) == 0);
    *cpu->F = 0b11111111;
    for (int i = 0; i < 8; i++)
        assert(cpu_get_flag(cpu, i) == 1);
}

void test_cpu_set_flag(CPU *cpu) {
    cpu_init(cpu);
    cpu_reset(cpu);
    *cpu->F = 0x00;
    cpu_set_flag(cpu, 0, 1);
    assert(*cpu->F == 0b00000001);
    cpu_set_flag(cpu, 7, 1);
    assert(*cpu->F == 0b10000001);
    cpu_set_flag(cpu, 0, 0);
    assert(*cpu->F == 0b10000000);
    cpu_set_flag(cpu, 7, 0);
    assert(*cpu->F == 0b00000000);
    // set all bits one by one
    for (int i = 0; i < 8; i++)
        cpu_set_flag(cpu, i, 1);
    assert(*cpu->F == 0xFF);
    // clear all bits one by one
    for (int i = 0; i < 8; i++)
        cpu_set_flag(cpu, i, 0);
    assert(*cpu->F == 0x00);
}

// A file of exactly MEM_SIZE bytes loads; one byte more is refused.
void test_cpu_boot_file_size(CPU *cpu) {
    cpu_init(cpu);
    cpu_reset(cpu);
    char path[] = "/tmp/kone_boot_XXXXXX";
    const int fd = mkstemp(path);
    assert(fd >= 0);
    FILE *f = fdopen(fd, "wb");
    for (int i = 0; i < MEM_SIZE; i++)
        fputc(0x42, f);
    fflush(f);
    assert(cpu_boot_file(cpu, path) == 0);
    assert(cpu->M[MEM_SIZE - 1] == 0x42);
    fputc(0, f);
    fclose(f);
    errno = 0;
    assert(cpu_boot_file(cpu, path) == -1 && errno == EFBIG);
    remove(path);
    assert(cpu_boot_file(cpu, path) == -1 && errno == ENOENT);
}
