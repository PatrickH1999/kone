#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE

#define DISP_FRAME_RATE 20
#define EXIT_BAD_OPCODE 3 // cpu child: invalid opcode, reported by the parent

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif

#include "cpu_functions.h"
#include "display_functions.h"
#include "keyboard_functions.h"
#include "utility.h"

static void *shared_alloc(const size_t size) {
    void *p = mmap(NULL, size, PROT_READ | PROT_WRITE,
                   MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) {
        perror("mmap");
        exit(EXIT_FAILURE);
    }
    return p;
}

// SIGINT when the parent dies, so killing only it (timeout, kill PID) does not
// leave the children running; the display and keyboard restore the terminal
// on it. Call after the child's SIGINT handler is set. Linux only.
static void die_with_parent(const pid_t parent) {
#ifdef __linux__
    prctl(PR_SET_PDEATHSIG, SIGINT);
    if (getppid() != parent) raise(SIGINT); // the parent died before prctl
#else
    (void)parent;
#endif
}

int main(int argc, char *argv[]) {
    Args args;
    parse_args(&args, argc, argv);

    CPU *cpu = shared_alloc(sizeof(CPU));
    char *cpu_msg = shared_alloc(CPU_MSG_SIZE);
    Display *display = shared_alloc(sizeof(Display));
    cpu_init(cpu);
    cpu_reset(cpu);
    if (cpu_boot_file(cpu, args.bootfile) != 0) {
        fprintf(
            stderr, "Error: could not load boot file %s: %s\n", args.bootfile,
            errno == EFBIG ? "larger than the 64 KiB memory" : strerror(errno));
        exit(EXIT_FAILURE);
    }
    display_reset(display);
    cpu->display = display;
    const pid_t parent = getpid();

    pid_t cpu_pid = fork();
    if (cpu_pid == 0) {
        // A shell starts background jobs with SIGINT ignored; the cpu has no
        // handler of its own to override that, so it needs the default back.
        signal(SIGINT, SIG_DFL);
        die_with_parent(parent);
        char *const msg = args.v > 1 ? cpu_msg : NULL; // only -v2 shows it
        uint32_t logged = display_version(display) - 1;
        while (1) { // a kone program never halts on its own
            cpu_fetch(cpu, &args);
            if (cpu_decode_exec(cpu, msg, CPU_MSG_SIZE) != 0)
                exit(EXIT_BAD_OPCODE); // exit() flushes the -l log
            // From -v1 every cycle differs; below, only display changes.
            if (args.log &&
                (args.v > 0 || display_version(display) != logged)) {
                logged = display_version(display);
                print_out(cpu, cpu_msg, display, &args);
            }
        }
    }

    pid_t display_pid = fork();
    if (display_pid == 0) {
        if (args.log) { // the cpu writes the log itself
            die_with_parent(parent);
            while (1)
                pause();
        }
        // A line-buffered tty would show each frame half drawn.
        setvbuf(stdout, NULL, _IOFBF, 1 << 16);
        signal(SIGINT, out_cleanup);
        die_with_parent(parent);
        printf("\033[?25l\033[?1049h"); // hide cursor, switch to alternate
                                        // screen
        uint32_t drawn = display_version(display) - 1;
        while (1) {
            // From -v1 the status line changes every frame.
            const uint32_t version = display_version(display);
            if (args.v > 0 || version != drawn) {
                drawn = version;
                print_out(cpu, cpu_msg, display, &args);
                fflush(stdout);
            }
            sleep_ns(1000000000L / DISP_FRAME_RATE);
        }
    }

    pid_t keyboard_pid = fork();
    if (keyboard_pid == 0) {
        keyboard_init();
        signal(SIGINT, keyboard_cleanup);
        die_with_parent(parent);
        do
            keyboard_wait(cpu);
        while (keyboard_push_cpu(cpu)); // no byte after poll(): stdin ended
        while (1) // the program keeps running without input
            pause();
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
    // Only now: on the alternate screen the message would be lost.
    if (first == cpu_pid && WIFEXITED(status) &&
        WEXITSTATUS(status) == EXIT_BAD_OPCODE) {
        fprintf(stderr, "Error: invalid opcode %u\n", *cpu->IR[0]);
        return EXIT_FAILURE;
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : EXIT_FAILURE;
}
