/*
 * options.h - command-line options shared by the three programs.
 *
 * Input (pick one):
 *   -n N            generate random N x N matrices A and B
 *   -a FILE -b FILE read A and B from files (.txt or .bin)
 *
 * Other options:
 *   -s SEED         random seed for generated matrices        (default 42)
 *   -o FILE         write the result C to FILE (.txt or .bin)
 *   -q Q            grid size: the matrices are split into Q x Q blocks
 *                   (sequential / OpenMP only; MPI uses sqrt(#processes))
 *   -t T            number of OpenMP threads                   (OpenMP only)
 *   --naive         sequential only: run the plain triple loop instead of
 *                   the sequential (single-core) Cannon simulation
 *   --verify        compare C with the naive triple-loop result
 *   --print         print the top-left corner of A, B and C
 *   --csv           print one machine-readable CSV line (for benchmarks)
 *   -h, --help      show help
 */
#ifndef CANNON_OPTIONS_H
#define CANNON_OPTIONS_H

typedef struct {
    int n;               /* generated size (0 = read from files) */
    unsigned int seed;
    const char *file_a;
    const char *file_b;
    const char *file_out;
    int q;               /* grid size, 0 = choose automatically */
    int threads;         /* OpenMP threads, 0 = OMP_NUM_THREADS / default */
    int naive;
    int verify;
    int print;
    int csv;
} Options;

/* Set to 1 to silence help/error messages (used on MPI ranks != 0). */
extern int options_quiet;

/* Parses argv. Returns 0 on success, 1 if help was printed, -1 on error. */
int  parse_options(int argc, char **argv, Options *opt, const char *program_desc);
void print_usage(const char *prog, const char *program_desc);

/* Loads or generates A and B according to the options.
 * Returns 0 on success; *n, *A, *B are set (caller frees A and B). */
int  load_inputs(const Options *opt, int *n, double **A, double **B);

#endif /* CANNON_OPTIONS_H */
