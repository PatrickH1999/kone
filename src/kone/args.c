#include "args.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <string.h>

static struct option long_options[] = {
    {"bootfile", required_argument, NULL, 'b'},
    {"clockspeed", required_argument, NULL, 't'},
    {"verbose", optional_argument, NULL, 'v'},
    {"log", no_argument, NULL, 'l'},
    {"help", no_argument, NULL, 'h'},
    {NULL, 0, NULL, 0}};

void print_usage(char *argv[]) {
    fprintf(stderr, "Usage: %s -b BOOTFILE [-v[v[v]]] [-t USEC] [-l] [-h]\n",
            basename(argv[0]));
    exit(EXIT_FAILURE);
}

void print_help(char *argv[]) {
    printf("Usage: %s -b BOOTFILE [-v[v[v]]] [-t USEC] [-l] [-h]\n\n",
           basename(argv[0]));

    printf("-b, --bootfile BOOTFILE\n");
    printf("    Default: (none, required)\n");
    printf("    Path to the binary boot file that is loaded into memory\n");
    printf("    before execution starts. This argument is required.\n\n");

    printf("-t, --clockspeed USEC\n");
    printf("    Default: 0 (run as fast as possible)\n");
    printf("    Number of microseconds to sleep between clock cycles.\n");
    printf("    Lower values run the simulation faster.\n\n");

    printf("-v, --verbose [0-3]\n");
    printf("    Default: 0\n");
    printf("    Sets the verbosity level of the output. Can be stacked\n");
    printf("    (e.g. -vvv) to increase the verbosity level by one per\n");
    printf("    occurrence, used bare (-v or --verbose) to increase it by\n");
    printf("    one, or given an explicit level (-v2 or --verbose=2) to\n");
    printf("    set it directly.\n\n");

    printf("-l, --log\n");
    printf("    Default: disabled\n");
    printf("    Enables continuous logging mode, where state is written to\n");
    printf("    the log at every clock cycle, instead of the interactive\n");
    printf("    display.\n\n");

    printf("-h, --help\n");
    printf("    Default: disabled\n");
    printf("    Prints this help page and exits.\n");

    exit(EXIT_SUCCESS);
}

// A plain decimal number up to max: no sign, no spaces, no trailing text.
static int parse_number(const char *s, const unsigned long max,
                        unsigned long *out) {
    if (!isdigit((unsigned char)s[0])) return 0;
    char *end;
    errno = 0;
    const unsigned long value = strtoul(s, &end, 10);
    if (*end != '\0' || errno || value > max) return 0;
    *out = value;
    return 1;
}

static void invalid_value(char *argv[], const char opt, const char *value) {
    fprintf(stderr, "%s: invalid value '%s' for -%c\n", basename(argv[0]),
            value, opt);
    print_usage(argv);
}

void parse_args(Args *args, const int argc, char *argv[]) {
    args->bootfile = NULL;
    args->cycle_sleep = 0; // [us]; 0 = run as fast as possible
    args->v = 0;
    args->log = 0;
    int opt;
    int found = 0;
    while ((opt = getopt_long(argc, argv, "b:t:v::lh", long_options, NULL)) !=
           -1) {
        switch (opt) {
        case 'b':
            args->bootfile = optarg;
            found++;
            break;
        case 'l':
            args->log = 1;
            break;
        case 't': {
            unsigned long usec;
            if (!parse_number(optarg, UINT_MAX, &usec))
                invalid_value(argv, 't', optarg);
            args->cycle_sleep = (unsigned int)usec;
            break;
        }
        case 'v':
            if (optarg != NULL) {
                unsigned long level;
                if (optarg[strspn(optarg, "v")] == '\0') {
                    // stacked short flags folded into optarg by getopt_long,
                    // e.g. -vvv is parsed as opt='v' with optarg="vv"
                    args->v += 1 + (int)strlen(optarg);
                } else if (parse_number(optarg, 3, &level)) {
                    // explicit level attached directly, e.g. --verbose=2 or
                    // -v2
                    args->v = (int)level;
                } else {
                    invalid_value(argv, 'v', optarg);
                }
            } else if (optind < argc &&
                       isdigit((unsigned char)argv[optind][0])) {
                // getopt_long only attaches optional arguments directly
                // (-v2, --verbose=2); check for a space-separated level too
                // (-v 2, --verbose 2) by peeking at the next argument.
                unsigned long level;
                if (!parse_number(argv[optind], 3, &level))
                    invalid_value(argv, 'v', argv[optind]);
                args->v = (int)level;
                optind++;
            } else {
                args->v++;
            }
            break;
        case 'h':
            print_help(argv);
            break;
        default:
            print_usage(argv);
        }
    }
    if (args->v > 3) args->v = 3; // -vvvv and up
    if (found < 1) print_usage(argv);
}
