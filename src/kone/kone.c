#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE

#define DISP_FRAME_RATE 20
#define KEYBOARD_POLL_RATE 20
#define DISP_POLL_RATE 2000

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "cpu_functions.h"
#include "display_functions.h"
#include "keyboard_functions.h"
#include "utility.h"

int main(int argc, char *argv[]) {
    Args args;
    parse_args(&args, argc, argv);

    CPU *cpu = mmap(NULL, sizeof(CPU), PROT_READ | PROT_WRITE,
                    MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (cpu == MAP_FAILED) {
        perror("mmap");
        exit(EXIT_FAILURE);
    }
    char *cpu_msg = mmap(NULL, CPU_MSG_SIZE, PROT_READ | PROT_WRITE,
                         MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (cpu_msg == MAP_FAILED) {
        perror("mmap");
        exit(EXIT_FAILURE);
    }
    cpu_init(cpu);
    cpu_reset(cpu);
    if (cpu_boot_file(cpu, args.bootfile) != 0) {
        fprintf(stderr, "Error: could not open boot file: %s\n", args.bootfile);
        exit(EXIT_FAILURE);
    }

    Display *display = mmap(NULL, sizeof(Display), PROT_READ | PROT_WRITE,
                            MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (display == MAP_FAILED) {
        perror("mmap");
        exit(EXIT_FAILURE);
    }

    pid_t cpu_pid = fork();
    if (cpu_pid == 0) {
        char *const msg = args.v > 1 ? cpu_msg : NULL; // only -v2 shows it
        while (1) { // a kone program never halts on its own
            cpu_fetch(cpu, &args);
            cpu_decode_exec(cpu, msg, CPU_MSG_SIZE);
            if (args.log) print_out(cpu, cpu_msg, display, &args);
        }
        exit(0);
    }

    pid_t display_pid = fork();
    if (display_pid == 0) {
        display_reset(display);
        if (!args.log) {
            // A line-buffered tty would show each frame half drawn.
            setvbuf(stdout, NULL, _IOFBF, 1 << 16);
            signal(SIGINT, out_cleanup);
            printf("\033[?25l\033[?1049h"); // hide cursor, switch to alternate
                                            // screen
        }
        while (1) {
            for (int i = 0; i < DISP_POLL_RATE / DISP_FRAME_RATE; i++) {
                display_fetch(cpu, display);
                sleep_ns(1000000000L / DISP_POLL_RATE);
            }
            if (!args.log) {
                print_out(cpu, cpu_msg, display, &args);
                fflush(stdout);
            }
        }
        exit(0);
    }

    pid_t keyboard_pid = fork();
    if (keyboard_pid == 0) {
        keyboard_init();
        signal(SIGINT, keyboard_cleanup);
        while (1) {
            keyboard_push_cpu(cpu);
            sleep_ns(1000000000L / KEYBOARD_POLL_RATE);
        }
        exit(0);
    }

    // When one child ends (the cpu on a bad opcode), stop the others. SIGINT
    // runs their handlers, which restore the terminal.
    int status = 0;
    const pid_t first = wait(&status);
    const pid_t pids[] = {cpu_pid, display_pid, keyboard_pid};
    for (int i = 0; i < 3; i++) {
        if (pids[i] == first) continue;
        kill(pids[i], SIGINT);
        waitpid(pids[i], NULL, 0);
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : EXIT_FAILURE;
}
