/*
 * Cannon's algorithm - OpenMP version.
 * In each step the threads share the q*q block multiplications
 * (omp for collapse(2)). Each one writes its own C(i,j) so no locks needed.
 * The shift is a pointer swap done by one thread (omp single).
 * Barriers: after the multiply loop and after the shift.
 * Default grid is ceil(sqrt(threads)) so every thread gets at least one block.
 */
#include "../../common/matrix.h"
#include "../../common/options.h"

#include <omp.h>
#include <stdio.h>
#include <stdlib.h>

#define AT(i, j) ((size_t)(i) * q + (j))

static void cannon_openmp(int n, int q, const double *A, const double *B, double *C,
                          double *t_align, double *t_steps)
{
    int N = ((n + q - 1) / q) * q; /* padded size */
    int bs = N / q;
    size_t blk = (size_t)bs * bs;

    double *Ap = (N == n) ? (double *)A : mat_pad(A, n, N);
    double *Bp = (N == n) ? (double *)B : mat_pad(B, n, N);

    double *slabA = mat_alloc((size_t)q * q, blk);
    double *slabB = mat_alloc((size_t)q * q, blk);
    double *slabC = mat_alloc((size_t)q * q, blk);
    double *Cp = mat_alloc((size_t)N, (size_t)N);

    double **a = (double **)malloc((size_t)q * q * sizeof(double *));
    double **b = (double **)malloc((size_t)q * q * sizeof(double *));
    double **tmp = (double **)malloc((size_t)q * q * sizeof(double *));

    double t0 = omp_get_wtime(), t1 = 0;

    #pragma omp parallel
    {
        /* declared here because MSVC doesn't accept for (int i...) with OpenMP;
         * inside the parallel region so each thread has its own */
        int i, j;

        /* split + align, in parallel over the blocks */
        #pragma omp for collapse(2) schedule(static)
        for (i = 0; i < q; i++) {
            for (j = 0; j < q; j++) {
                a[AT(i, j)] = slabA + AT(i, j) * blk;
                b[AT(i, j)] = slabB + AT(i, j) * blk;
                block_extract(Ap, N, i, (j + i) % q, bs, a[AT(i, j)]); /* left by i */
                block_extract(Bp, N, (i + j) % q, j, bs, b[AT(i, j)]); /* up by j  */
            }
        } /* barrier: all blocks aligned before anyone multiplies */

        #pragma omp single
        t1 = omp_get_wtime();

        for (int step = 0; step < q; step++) {
            /* multiply all blocks in parallel */
            #pragma omp for collapse(2) schedule(static)
            for (i = 0; i < q; i++)
                for (j = 0; j < q; j++)
                    block_multiply_add(a[AT(i, j)], b[AT(i, j)], slabC + AT(i, j) * blk, bs);
            /* barrier: nobody shifts while others still multiply */

            if (step == q - 1) break; /* same value of step in every thread */

            /* shift A left by 1 and B up by 1 */
            #pragma omp single
            {
                for (i = 0; i < q; i++)
                    for (j = 0; j < q; j++)
                        tmp[AT(i, j)] = a[AT(i, (j + 1) % q)];
                { double **s = a; a = tmp; tmp = s; }

                for (i = 0; i < q; i++)
                    for (j = 0; j < q; j++)
                        tmp[AT(i, j)] = b[AT((i + 1) % q, j)];
                { double **s = b; b = tmp; tmp = s; }
            } /* barrier: everyone sees the new blocks */
        }

        /* put C back together */
        #pragma omp for collapse(2) schedule(static)
        for (i = 0; i < q; i++)
            for (j = 0; j < q; j++)
                block_insert(Cp, N, i, j, bs, slabC + AT(i, j) * blk);
    }

    mat_unpad(Cp, N, C, n);
    double t2 = omp_get_wtime();
    *t_align = t1 - t0;
    *t_steps = t2 - t1;

    free(a); free(b); free(tmp);
    free(slabA); free(slabB); free(slabC); free(Cp);
    if (Ap != A) free(Ap);
    if (Bp != B) free(Bp);
}

int main(int argc, char **argv)
{
    const char *desc = "Cannon's algorithm - OpenMP version (threads share a q x q block grid)";
    Options opt;
    int rc = parse_options(argc, argv, &opt, desc);
    if (rc != 0) return rc > 0 ? 0 : 1;

    if (opt.threads > 0) omp_set_num_threads(opt.threads);
    int T = omp_get_max_threads();

    int n;
    double *A, *B;
    if (load_inputs(&opt, &n, &A, &B) != 0) return 1;

    int q = opt.q;
    if (q <= 0) {
        q = int_sqrt_floor(T);
        if (q * q < T) q++; /* ceil(sqrt(T)): at least one block per thread */
    }
    if (q > n) q = n;
    if (!opt.csv && q * q < T)
        printf("Note: %d x %d grid has fewer blocks (%d) than threads (%d); "
               "%d threads will be idle.\n", q, q, q * q, T, T - q * q);

    double *C = mat_alloc((size_t)n, (size_t)n);
    double t_align = 0, t_steps = 0;

    double start = omp_get_wtime();
    cannon_openmp(n, q, A, B, C, &t_align, &t_steps);
    double t_total = omp_get_wtime() - start;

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
        printf("CSV,openmp,%d,%d,%d,%.6f,%.6f,0\n", n, T, q, t_total, t_steps);
    } else {
        printf("Version     : OpenMP Cannon\n");
        printf("Matrix size : %d x %d\n", n, n);
        printf("Threads     : %d\n", T);
        printf("Grid        : %d x %d blocks (block size %d)\n", q, q, (n + q - 1) / q);
        printf("Split+align : %.6f s\n", t_align);
        printf("Steps 7-9   : %.6f s\n", t_steps);
        printf("Total time  : %.6f s\n", t_total);
    }

    free(A); free(B); free(C);
    return ok ? 0 : 2;
}
