/*
 * Command-line options shared by all programs. Run any of them with -h
 * to see the list (-n, -a/-b, -s, -o, -q, -t, --naive, --verify, --print, --csv).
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
