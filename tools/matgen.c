/*
 * matgen N FILE [SEED]
 * Writes an N x N matrix of random values 0..9 to FILE (.txt or .bin).
 * e.g.  matgen 6 data/A_6.txt 1
 */
#include "../common/matrix.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "Usage: %s N OUT_FILE [SEED]\n", argv[0]);
        return 1;
    }
    int n = atoi(argv[1]);
    unsigned int seed = argc > 3 ? (unsigned int)strtoul(argv[3], NULL, 10) : 1u;
    if (n <= 0) {
        fprintf(stderr, "N must be positive\n");
        return 1;
    }
    double *m = mat_alloc((size_t)n, (size_t)n);
    mat_random(n, m, seed);
    int rc = mat_write(argv[2], n, m);
    free(m);
    if (rc == 0) printf("Wrote %d x %d matrix to %s\n", n, n, argv[2]);
    return rc == 0 ? 0 : 1;
}
