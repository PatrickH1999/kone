#include "test_kasm.h"

static char tmpdir[] = "/tmp/kasm_test_XXXXXX";
static const SymTab no_constants = {0};

static char *tmp_path(char *buf, size_t bufsize, const char *name) {
    snprintf(buf, bufsize, "%s/%s", tmpdir, name);
    return buf;
}

static void write_file(const char *path, const char *content) {
    FILE *f = fopen(path, "w");
    assert(f);
    fputs(content, f);
    fclose(f);
}

// Assembles path in a child, which has to exit with an error whose message
// contains want.
static void expect_error(const char *path, const char *want) {
    char log[PATH_MAX];
    tmp_path(log, sizeof log, "stderr.txt");
    const pid_t pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        assert(freopen(log, "w", stderr));
        size_t len;
        assemble_file(path, &no_constants, &len);
        _exit(0);
    }
    int status;
    waitpid(pid, &status, 0);
    assert(WIFEXITED(status) && WEXITSTATUS(status) != 0);
    char msg[1024] = {0};
    FILE *f = fopen(log, "r");
    assert(f);
    fread(msg, 1, sizeof msg - 1, f);
    fclose(f);
    remove(log);
    if (!strstr(msg, want)) fprintf(stderr, "expected '%s' in: %s", want, msg);
    assert(strstr(msg, want));
}

int main() {
    assert(mkdtemp(tmpdir) != NULL);

    TEST_MODULE_BEGIN("kasm", 18);
    RUN_TEST(test_isa_lookup_known_mnemonic);
    RUN_TEST(test_isa_lookup_unknown_mnemonic);
    RUN_TEST(test_isa_arg_max);
    RUN_TEST(test_isa_instr_size);
    RUN_TEST(test_assemble_no_operand_opcodes);
    RUN_TEST(test_assemble_immediate_operand);
    RUN_TEST(test_assemble_register_operand);
    RUN_TEST(test_assemble_memory_operand_little_endian);
    RUN_TEST(test_assemble_label_resolves_to_address);
    RUN_TEST(test_assemble_include);
    RUN_TEST(test_assembler_define_rejects);
    RUN_TEST(test_assemble_constant_operand);
    RUN_TEST(test_assemble_duplicate_label_fails);
    RUN_TEST(test_assemble_numeric_label_fails);
    RUN_TEST(test_assemble_circular_include_fails);
    RUN_TEST(test_assemble_include_once);
    RUN_TEST(test_assemble_glued_comment);
    RUN_TEST(test_assemble_malformed_number_fails);
    TEST_MODULE_END("kasm", 18);

    rmdir(tmpdir);
    return TEST_EXIT_CODE;
}

void test_isa_lookup_known_mnemonic() {
    const Instruction *nop = isa_lookup("NOP");
    assert(nop && nop->opcode == 0x00 && nop->arg_kind == ARG_NONE);
    const Instruction *ldi = isa_lookup("LDI");
    assert(ldi && ldi->opcode == 0x40 && ldi->arg_kind == ARG_IMM);
    const Instruction *jmp = isa_lookup("JMP");
    assert(jmp && jmp->opcode == 0x28 && jmp->takes_label);
}

void test_isa_lookup_unknown_mnemonic() {
    assert(isa_lookup("XYZ") == NULL);
    assert(isa_lookup("") == NULL);
}

void test_isa_arg_max() {
    assert(isa_arg_max(ARG_NONE) == 0);
    assert(isa_arg_max(ARG_REG) == 0x1F);
    assert(isa_arg_max(ARG_IMM) == 0xFF);
    assert(isa_arg_max(ARG_MEM) == 0xFFFF);
}

void test_isa_instr_size() {
    assert(isa_instr_size(ARG_NONE) == 1);
    assert(isa_instr_size(ARG_REG) == 2);
    assert(isa_instr_size(ARG_IMM) == 2);
    assert(isa_instr_size(ARG_MEM) == 3);
}

void test_assemble_no_operand_opcodes() {
    char path[PATH_MAX];
    tmp_path(path, sizeof path, "opcodes.kasm");
    write_file(path, "NOP\nRET\n");

    size_t len;
    uint8_t *code = assemble_file(path, &no_constants, &len);
    assert(len == 2);
    assert(code[0] == 0x00);
    assert(code[1] == 0x0A);
    free(code);
    remove(path);
}

void test_assemble_immediate_operand() {
    char path[PATH_MAX];
    tmp_path(path, sizeof path, "immediate.kasm");
    write_file(path, "LDI 42\n");

    size_t len;
    uint8_t *code = assemble_file(path, &no_constants, &len);
    assert(len == 2);
    assert(code[0] == 0x40);
    assert(code[1] == 0x2A);
    free(code);
    remove(path);
}

void test_assemble_register_operand() {
    char path[PATH_MAX];
    tmp_path(path, sizeof path, "register.kasm");
    write_file(path, "STR 5\n");

    size_t len;
    uint8_t *code = assemble_file(path, &no_constants, &len);
    assert(len == 2);
    assert(code[0] == 0x90);
    assert(code[1] == 0x05);
    free(code);
    remove(path);
}

void test_assemble_memory_operand_little_endian() {
    char path[PATH_MAX];
    tmp_path(path, sizeof path, "memory.kasm");
    write_file(path, "JMP 0x0200\n");

    size_t len;
    uint8_t *code = assemble_file(path, &no_constants, &len);
    assert(len == 3);
    assert(code[0] == 0x28);
    assert(code[1] == 0x00); // low byte
    assert(code[2] == 0x02); // high byte
    free(code);
    remove(path);
}

void test_assemble_label_resolves_to_address() {
    char path[PATH_MAX];
    tmp_path(path, sizeof path, "label.kasm");
    write_file(path, "NOP\nNOP\ntarget: LDI 1\nJMP target\n");

    size_t len;
    uint8_t *code = assemble_file(path, &no_constants, &len);
    // NOP, NOP, LDI 1 (target = 0x0002), JMP 0x0002
    uint8_t expected[] = {0x00, 0x00, 0x40, 0x01, 0x28, 0x02, 0x00};
    assert(len == sizeof expected);
    assert(memcmp(code, expected, len) == 0);
    free(code);
    remove(path);
}

void test_assemble_include() {
    char sub_path[PATH_MAX], main_path[PATH_MAX];
    tmp_path(sub_path, sizeof sub_path, "include_sub.kasm");
    tmp_path(main_path, sizeof main_path, "include_main.kasm");
    write_file(sub_path, "LDI 7\n");
    write_file(main_path, ".include \"include_sub.kasm\"\nNOP\n");

    size_t len;
    uint8_t *code = assemble_file(main_path, &no_constants, &len);
    uint8_t expected[] = {0x40, 0x07, 0x00};
    assert(len == sizeof expected);
    assert(memcmp(code, expected, len) == 0);
    free(code);
    remove(sub_path);
    remove(main_path);
}

void test_assembler_define_rejects() {
    SymTab constants;
    symtab_init(&constants);
    assert(!assembler_define(&constants, "NCOLS"));
    assert(!assembler_define(&constants, "=20"));
    assert(!assembler_define(&constants, "NCOLS="));
    assert(!assembler_define(&constants, "NCOLS=-1"));
    assert(!assembler_define(&constants, "NCOLS=0x10000"));
    assert(!assembler_define(&constants, "0x20=20"));
    assert(assembler_define(&constants, "NCOLS=20"));
    assert(!assembler_define(&constants, "NCOLS=24"));

    uint16_t value;
    assert(symtab_get(&constants, "NCOLS", &value) && value == 20);
    symtab_free(&constants);
}

void test_assemble_constant_operand() {
    char path[PATH_MAX];
    tmp_path(path, sizeof path, "constant.kasm");
    write_file(path, "LDI NCOLS\nXOR NCOLS\nLDM SCRATCH\n");

    SymTab constants;
    symtab_init(&constants);
    assert(assembler_define(&constants, "NCOLS=20"));
    assert(assembler_define(&constants, "SCRATCH=0x8040"));

    size_t len;
    uint8_t *code = assemble_file(path, &constants, &len);
    uint8_t expected[] = {0x40, 0x14, 0xE0, 0x14, 0x20, 0x40, 0x80};
    assert(len == sizeof expected);
    assert(memcmp(code, expected, len) == 0);
    free(code);
    symtab_free(&constants);
    remove(path);
}

void test_assemble_duplicate_label_fails() {
    char path[PATH_MAX];
    tmp_path(path, sizeof path, "dup.kasm");
    write_file(path, "a: NOP\nNOP\na: NOP\n");
    expect_error(path, "dup.kasm:3: error: label 'a' already defined at ");
    expect_error(path, "dup.kasm:1");
    remove(path);
}

void test_assemble_numeric_label_fails() {
    char path[PATH_MAX];
    tmp_path(path, sizeof path, "numlabel.kasm");
    write_file(path, "0x10: NOP\nJMP 0x10\n");
    expect_error(path,
                 "numlabel.kasm:1: error: label '0x10' reads as a number");
    remove(path);
}

void test_assemble_circular_include_fails() {
    char a[PATH_MAX], b[PATH_MAX];
    tmp_path(a, sizeof a, "circ_a.kasm");
    tmp_path(b, sizeof b, "circ_b.kasm");
    write_file(a, ".include \"circ_b.kasm\"\n");
    write_file(b, "NOP\n.include \"circ_a.kasm\"\n");
    expect_error(a, "circ_b.kasm:2: error: circular include");
    remove(a);
    remove(b);
}

void test_assemble_malformed_number_fails() {
    char path[PATH_MAX];
    tmp_path(path, sizeof path, "badnum.kasm");
    write_file(path, "LDI 0x0x5\n");
    expect_error(path, "badnum.kasm:1: error: operand '0x0x5'");
    write_file(path, "NOP\nLDI +5\n");
    expect_error(path, "badnum.kasm:2: error: operand '+5'");
    remove(path);
}

// A file two others share is assembled once, so its labels are not defined
// twice.
void test_assemble_include_once() {
    char lib[PATH_MAX], mid[PATH_MAX], top[PATH_MAX];
    tmp_path(lib, sizeof lib, "once_lib.kasm");
    tmp_path(mid, sizeof mid, "once_mid.kasm");
    tmp_path(top, sizeof top, "once_top.kasm");
    write_file(lib, "lib: LDI 7\n");
    write_file(mid, ".include \"once_lib.kasm\"\nNOP\n");
    write_file(top, ".include \"once_lib.kasm\"\n.include \"once_mid.kasm\"\n");

    size_t len;
    uint8_t *code = assemble_file(top, &no_constants, &len);
    uint8_t expected[] = {0x40, 0x07, 0x00};
    assert(len == sizeof expected);
    assert(memcmp(code, expected, len) == 0);
    free(code);
    remove(lib);
    remove(mid);
    remove(top);
}

void test_assemble_glued_comment() {
    char path[PATH_MAX];
    tmp_path(path, sizeof path, "glued.kasm");
    write_file(path, "start:// entry\nLDI 5// note\nNOP//\n// whole line\n");

    size_t len;
    uint8_t *code = assemble_file(path, &no_constants, &len);
    uint8_t expected[] = {0x40, 0x05, 0x00};
    assert(len == sizeof expected);
    assert(memcmp(code, expected, len) == 0);
    free(code);
    remove(path);
}
