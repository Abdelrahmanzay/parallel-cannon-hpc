/*
 * options.c - a tiny portable argument parser (no getopt, so it also
 * builds with Visual Studio on Windows).
 */
#include "options.h"
#include "matrix.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int options_quiet = 0;

void print_usage(const char *prog, const char *program_desc)
{
    if (options_quiet) return;
    printf("%s\n\n", program_desc);
    printf("Usage:\n");
    printf("  %s -n N [options]              (random N x N matrices)\n", prog);
    printf("  %s -a A.txt -b B.txt [options] (matrices from files)\n\n", prog);
    printf("Options:\n");
    printf("  -s SEED     random seed for generated matrices (default 42)\n");
    printf("  -o FILE     write result C to FILE (.txt or .bin)\n");
    printf("  -q Q        split matrices into Q x Q blocks (sequential/OpenMP)\n");
    printf("  -t T        number of OpenMP threads (OpenMP)\n");
    printf("  --naive     plain triple loop instead of Cannon (sequential)\n");
    printf("  --verify    check C against the naive triple-loop result\n");
    printf("  --print     print the top-left corner of A, B and C\n");
    printf("  --csv       print one CSV result line\n");
    printf("  -h          show this help\n");
}

static int need_value(int i, int argc, const char *flag)
{
    if (i + 1 >= argc) {
        if (!options_quiet) fprintf(stderr, "Option %s needs a value\n", flag);
        return 0;
    }
    return 1;
}

int parse_options(int argc, char **argv, Options *opt, const char *program_desc)
{
    memset(opt, 0, sizeof(*opt));
    opt->seed = 42;

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "-h") || !strcmp(a, "--help")) {
            print_usage(argv[0], program_desc);
            return 1;
        } else if (!strcmp(a, "-n")) {
            if (!need_value(i, argc, a)) return -1;
            opt->n = atoi(argv[++i]);
        } else if (!strcmp(a, "-s")) {
            if (!need_value(i, argc, a)) return -1;
            opt->seed = (unsigned int)strtoul(argv[++i], NULL, 10);
        } else if (!strcmp(a, "-a")) {
            if (!need_value(i, argc, a)) return -1;
            opt->file_a = argv[++i];
        } else if (!strcmp(a, "-b")) {
            if (!need_value(i, argc, a)) return -1;
            opt->file_b = argv[++i];
        } else if (!strcmp(a, "-o")) {
            if (!need_value(i, argc, a)) return -1;
            opt->file_out = argv[++i];
        } else if (!strcmp(a, "-q")) {
            if (!need_value(i, argc, a)) return -1;
            opt->q = atoi(argv[++i]);
        } else if (!strcmp(a, "-t")) {
            if (!need_value(i, argc, a)) return -1;
            opt->threads = atoi(argv[++i]);
        } else if (!strcmp(a, "--naive")) {
            opt->naive = 1;
        } else if (!strcmp(a, "--verify")) {
            opt->verify = 1;
        } else if (!strcmp(a, "--print")) {
            opt->print = 1;
        } else if (!strcmp(a, "--csv")) {
            opt->csv = 1;
        } else {
            if (!options_quiet) fprintf(stderr, "Unknown option '%s' (use -h for help)\n", a);
            return -1;
        }
    }

    int from_files = opt->file_a || opt->file_b;
    if (from_files && !(opt->file_a && opt->file_b)) {
        if (!options_quiet) fprintf(stderr, "Give both -a and -b\n");
        return -1;
    }
    if (from_files && opt->n > 0) {
        if (!options_quiet) fprintf(stderr, "Use either -n or -a/-b, not both\n");
        return -1;
    }
    if (!from_files && opt->n <= 0) {
        if (!options_quiet) fprintf(stderr, "Give a size with -n N (N > 0) or input files with -a/-b\n");
        return -1;
    }
    if (opt->q < 0 || opt->threads < 0) {
        if (!options_quiet) fprintf(stderr, "-q and -t must be positive\n");
        return -1;
    }
    return 0;
}

int load_inputs(const Options *opt, int *n, double **A, double **B)
{
    if (opt->file_a) {
        int na = 0, nb = 0;
        if (mat_read(opt->file_a, &na, A) != 0) return -1;
        if (mat_read(opt->file_b, &nb, B) != 0) {
            free(*A);
            return -1;
        }
        if (na != nb) {
            if (!options_quiet) fprintf(stderr, "A is %d x %d but B is %d x %d: sizes must match\n", na, na, nb, nb);
            free(*A);
            free(*B);
            return -1;
        }
        *n = na;
    } else {
        *n = opt->n;
        *A = mat_alloc((size_t)*n, (size_t)*n);
        *B = mat_alloc((size_t)*n, (size_t)*n);
        mat_random(*n, *A, opt->seed);
        mat_random(*n, *B, opt->seed * 2654435761u + 1u);
    }
    return 0;
}
