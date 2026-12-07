/*
 * cannon_seq.c - SEQUENTIAL version.
 *
 * One core simulates the whole q x q grid of "processes" from the project
 * description, step by step:
 *
 *   1-2. Split A and B into q x q blocks A(i,j), B(i,j) of size (n/q)x(n/q).
 *   3.   "Process" (i,j) owns A(i,j), B(i,j) and computes C(i,j).
 *   4-6. Alignment: shift A(i,j) left by i, B(i,j) up by j (wraparound).
 *   7.   Every (i,j): C(i,j) += A(i,j) * B(i,j).
 *   8.   Shift every A block one step left and every B block one step up.
 *   9.   Repeat 7-8 until q multiplications are done.
 *
 * Shifting a block is done by moving pointers, not copying data: in shared
 * memory "sending block X to my neighbour" just means the neighbour now
 * points at X. Storage stays constant (3 blocks per grid position).
 *
 * --naive runs the plain triple loop instead (the classic sequential
 * baseline used for the speed-up comparison in the report).
 *
 * n does not have to be a multiple of q: the matrices are zero-padded up to
 * the next multiple, which does not change the product's top-left n x n part.
 */
#include "../../common/matrix.h"
#include "../../common/options.h"

#include <stdio.h>
#include <stdlib.h>

#define DEFAULT_Q 4

/* index of grid position (i, j) in a q x q array of block pointers */
#define AT(i, j) ((size_t)(i) * q + (j))

static void cannon_sequential(int n, int q, const double *A, const double *B, double *C,
                              double *t_align, double *t_steps)
{
    int N = ((n + q - 1) / q) * q; /* padded size, a multiple of q */
    int bs = N / q;                /* block size */
    size_t blk = (size_t)bs * bs;

    double *Ap = (N == n) ? (double *)A : mat_pad(A, n, N);
    double *Bp = (N == n) ? (double *)B : mat_pad(B, n, N);

    /* Storage for the blocks (one contiguous slab per matrix). */
    double *slabA = mat_alloc((size_t)q * q, blk);
    double *slabB = mat_alloc((size_t)q * q, blk);
    double *slabC = mat_alloc((size_t)q * q, blk); /* zero-initialised */

    /* a[i][j] / b[i][j] = block currently held by grid position (i,j) */
    double **a = (double **)malloc((size_t)q * q * sizeof(double *));
    double **b = (double **)malloc((size_t)q * q * sizeof(double *));
    double **tmp = (double **)malloc((size_t)q * q * sizeof(double *));

    double t0 = wall_time();

    /* Steps 1-3 + 4-6: split into blocks AND apply the initial alignment in
     * one go. Position (i,j) receives A(i, (j+i) mod q)  -> A shifted left by i
     *                               and  B((i+j) mod q, j) -> B shifted up by j  */
    for (int i = 0; i < q; i++) {
        for (int j = 0; j < q; j++) {
            a[AT(i, j)] = slabA + AT(i, j) * blk;
            b[AT(i, j)] = slabB + AT(i, j) * blk;
            block_extract(Ap, N, i, (j + i) % q, bs, a[AT(i, j)]);
            block_extract(Bp, N, (i + j) % q, j, bs, b[AT(i, j)]);
        }
    }
    double t1 = wall_time();

    /* Steps 7-9 */
    for (int step = 0; step < q; step++) {
        /* 7. local block multiplication at every grid position */
        for (int i = 0; i < q; i++)
            for (int j = 0; j < q; j++)
                block_multiply_add(a[AT(i, j)], b[AT(i, j)], slabC + AT(i, j) * blk, bs);

        if (step == q - 1) break; /* no shift needed after the last multiply */

        /* 8a. every A block moves one step LEFT: (i,j) gets what (i,j+1) had */
        for (int i = 0; i < q; i++)
            for (int j = 0; j < q; j++)
                tmp[AT(i, j)] = a[AT(i, (j + 1) % q)];
        { double **s = a; a = tmp; tmp = s; }

        /* 8b. every B block moves one step UP: (i,j) gets what (i+1,j) had */
        for (int i = 0; i < q; i++)
            for (int j = 0; j < q; j++)
                tmp[AT(i, j)] = b[AT((i + 1) % q, j)];
        { double **s = b; b = tmp; tmp = s; }
    }

    /* Put the C(i,j) blocks back together into one matrix. */
    double *Cp = mat_alloc((size_t)N, (size_t)N);
    for (int i = 0; i < q; i++)
        for (int j = 0; j < q; j++)
            block_insert(Cp, N, i, j, bs, slabC + AT(i, j) * blk);
    mat_unpad(Cp, N, C, n);
    double t2 = wall_time();

    *t_align = t1 - t0;
    *t_steps = t2 - t1;

    free(Cp);
    free(a); free(b); free(tmp);
    free(slabA); free(slabB); free(slabC);
    if (Ap != A) free(Ap);
    if (Bp != B) free(Bp);
}

int main(int argc, char **argv)
{
    const char *desc = "Cannon's algorithm - SEQUENTIAL version (one core simulates the q x q grid)";
    Options opt;
    int rc = parse_options(argc, argv, &opt, desc);
    if (rc != 0) return rc > 0 ? 0 : 1;

    int n;
    double *A, *B;
    if (load_inputs(&opt, &n, &A, &B) != 0) return 1;

    int q = opt.q > 0 ? opt.q : DEFAULT_Q;
    if (q > n) q = n; /* cannot have more blocks per side than rows */

    double *C = mat_alloc((size_t)n, (size_t)n);
    double t_align = 0, t_steps = 0, t_total;

    double start = wall_time();
    if (opt.naive) {
        mat_multiply_naive(n, A, B, C);
        q = 1;
    } else {
        cannon_sequential(n, q, A, B, C, &t_align, &t_steps);
    }
    t_total = wall_time() - start;

    if (opt.print) {
        mat_print("A", n, A, 8);
        mat_print("B", n, B, 8);
        mat_print("C = A x B", n, C, 8);
    }

    int ok = 1;
    if (opt.verify) {
        double *R = mat_alloc((size_t)n, (size_t)n);
        mat_multiply_naive(n, A, B, R);
        double diff = mat_max_abs_diff(n, C, R);
        ok = diff < 1e-6;
        printf("Verification: %s (max |C - C_ref| = %g)\n", ok ? "PASSED" : "FAILED", diff);
        free(R);
    }

    if (opt.file_out && mat_write(opt.file_out, n, C) == 0)
        printf("Result written to %s\n", opt.file_out);

    if (opt.csv) {
        /* version,n,workers,grid_q,total_s,compute_s,comm_s */
        printf("CSV,%s,%d,1,%d,%.6f,%.6f,0\n", opt.naive ? "sequential_naive" : "sequential",
               n, q, t_total, opt.naive ? t_total : t_steps);
    } else {
        printf("Version     : %s\n", opt.naive ? "Sequential (naive triple loop)"
                                               : "Sequential Cannon (simulated grid)");
        printf("Matrix size : %d x %d\n", n, n);
        if (!opt.naive) {
            printf("Grid        : %d x %d blocks (block size %d)\n", q, q, (n + q - 1) / q);
            printf("Split+align : %.6f s\n", t_align);
            printf("Steps 7-9   : %.6f s\n", t_steps);
        }
        printf("Total time  : %.6f s\n", t_total);
    }

    free(A); free(B); free(C);
    return ok ? 0 : 2;
}
