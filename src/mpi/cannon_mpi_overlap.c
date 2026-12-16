/*
 * cannon_mpi_overlap.c - MPI version that overlaps communication with
 * computation.
 *
 * Same algorithm, options and output as cannon_mpi.c. Only steps 7-9 (the
 * main loop) differ:
 *
 *   cannon_mpi.c            multiply, then wait while A and B are shifted
 *   cannon_mpi_overlap.c    start the shift (MPI_Irecv / MPI_Isend),
 *                           multiply while the messages travel,
 *                           MPI_Waitall, swap the buffers
 *
 * Each matrix has two buffers: the current block (being multiplied and sent)
 * and a spare one (being received into). This is safe because the
 * multiplication only READS the current blocks, which MPI (since 2.2) allows
 * during a pending send, and nobody touches the spare blocks before
 * MPI_Waitall returns.
 *
 * Cost: 5 blocks per process (2 x A, 2 x B, C) instead of 3. It is still
 * independent of the number of steps.
 *
 * The initial alignment stays blocking: the first multiplication needs the
 * aligned blocks, so there is no work to overlap it with.
 *
 * Any process count and any n work exactly as in cannon_mpi.c: the largest
 * q x q grid is used, and the matrices are zero-padded to a multiple of q.
 */
#include "../../common/matrix.h"
#include "../../common/options.h"

#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Blocking shift, used only for the initial alignment.
 * Shift 'block' by 'disp' positions along grid dimension 'dim' (0 = rows /
 * vertical, 1 = columns / horizontal) with wraparound. Negative disp moves
 * data towards lower indices (left / up). */
static void shift_block(double *block, int count, int dim, int disp, MPI_Comm grid)
{
    if (disp == 0) return;
    int source, dest;
    MPI_Cart_shift(grid, dim, disp, &source, &dest);
    MPI_Sendrecv_replace(block, count, MPI_DOUBLE, dest, 0, source, 0, grid, MPI_STATUS_IGNORE);
}

static void swap_buffers(double **x, double **y)
{
    double *tmp = *x;
    *x = *y;
    *y = tmp;
}

int main(int argc, char **argv)
{
    MPI_Init(&argc, &argv);

    int world_rank, world_size;
    MPI_Comm_rank(MPI_COMM_WORLD, &world_rank);
    MPI_Comm_size(MPI_COMM_WORLD, &world_size);

    const char *desc = "Cannon's algorithm - MPI version with overlapped shifts (q x q process grid, p = q*q)";
    Options opt;
    options_quiet = (world_rank != 0); /* only rank 0 prints help / errors */
    int rc = parse_options(argc, argv, &opt, desc);
    if (rc != 0) {
        /* every rank parsed the same argv, so every rank stops here */
        MPI_Finalize();
        return rc > 0 ? 0 : 1;
    }

    /* ---------------- choose the process grid ---------------- */
    int q = int_sqrt_floor(world_size);
    int p = q * q;

    /* Rank 0 loads the inputs; everyone needs n to size the grid. */
    int n = 0;
    double *A = NULL, *B = NULL;
    if (world_rank == 0) {
        if (load_inputs(&opt, &n, &A, &B) != 0) n = -1;
    }
    MPI_Bcast(&n, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (n <= 0) {
        MPI_Finalize();
        return 1;
    }
    if (q > n) { q = n; p = q * q; } /* tiny matrix: cannot use more blocks than rows */

    if (world_rank == 0 && !opt.csv && p != world_size)
        printf("Note: Cannon's algorithm needs a square number of processes. Using %d x %d = %d "
               "of the %d processes; %d stay idle.\n", q, q, p, world_size, world_size - p);

    /* Processes outside the q x q grid leave the computation. */
    MPI_Comm active;
    MPI_Comm_split(MPI_COMM_WORLD, world_rank < p ? 0 : MPI_UNDEFINED, world_rank, &active);
    if (active == MPI_COMM_NULL) {
        MPI_Finalize();
        return 0;
    }

    /* Periodic (wraparound) 2-D grid. reorder = 0 keeps rank numbers, so
     * world rank 0 is also rank 0 in the grid and owns the full matrices. */
    MPI_Comm grid;
    int dims[2] = {q, q}, periods[2] = {1, 1};
    MPI_Cart_create(active, 2, dims, periods, 0, &grid);

    int rank, coords[2];
    MPI_Comm_rank(grid, &rank);
    MPI_Cart_coords(grid, rank, 2, coords);
    int my_i = coords[0], my_j = coords[1];

    int N = ((n + q - 1) / q) * q; /* padded size */
    int bs = N / q;                /* block size  */
    int blk = bs * bs;

    double *a = mat_alloc((size_t)bs, (size_t)bs);
    double *b = mat_alloc((size_t)bs, (size_t)bs);
    double *c = mat_alloc((size_t)bs, (size_t)bs);
    double *a_next = mat_alloc((size_t)bs, (size_t)bs); /* spare: next A block arrives here */
    double *b_next = mat_alloc((size_t)bs, (size_t)bs); /* spare: next B block arrives here */

    MPI_Barrier(grid);
    double t_start = MPI_Wtime();

    /* ---------------- step 3: distribute the blocks ---------------- */
    double *sendA = NULL, *sendB = NULL;
    if (rank == 0) {
        double *Ap = (N == n) ? A : mat_pad(A, n, N);
        double *Bp = (N == n) ? B : mat_pad(B, n, N);
        sendA = mat_alloc((size_t)p, (size_t)blk);
        sendB = mat_alloc((size_t)p, (size_t)blk);
        /* pack block (i,j) at the slot of the rank that sits at (i,j) */
        for (int r = 0; r < p; r++) {
            int cc[2];
            MPI_Cart_coords(grid, r, 2, cc);
            block_extract(Ap, N, cc[0], cc[1], bs, sendA + (size_t)r * blk);
            block_extract(Bp, N, cc[0], cc[1], bs, sendB + (size_t)r * blk);
        }
        if (Ap != A) free(Ap);
        if (Bp != B) free(Bp);
    }
    MPI_Scatter(sendA, blk, MPI_DOUBLE, a, blk, MPI_DOUBLE, 0, grid);
    MPI_Scatter(sendB, blk, MPI_DOUBLE, b, blk, MPI_DOUBLE, 0, grid);
    free(sendA);
    free(sendB);

    double t_dist = MPI_Wtime();

    /* ---------------- steps 4-6: initial alignment ---------------- */
    double comm = 0.0, compute = 0.0, t;
    t = MPI_Wtime();
    shift_block(a, blk, 1, -my_i, grid); /* A(i,j) left by i */
    shift_block(b, blk, 0, -my_j, grid); /* B(i,j) up by j   */
    comm += MPI_Wtime() - t;

    /* ---------------- steps 7-9: multiply while shifting ---------------- */
    int a_from, a_to, b_from, b_to;
    MPI_Cart_shift(grid, 1, -1, &a_from, &a_to); /* A moves one step left */
    MPI_Cart_shift(grid, 0, -1, &b_from, &b_to); /* B moves one step up   */

    for (int step = 0; step < q; step++) {
        int shifting = (step < q - 1); /* no shift after the last product */
        MPI_Request req[4];

        if (shifting) {                            /* step 8: start the shifts */
            t = MPI_Wtime();
            MPI_Irecv(a_next, blk, MPI_DOUBLE, a_from, 0, grid, &req[0]);
            MPI_Irecv(b_next, blk, MPI_DOUBLE, b_from, 1, grid, &req[1]);
            MPI_Isend(a, blk, MPI_DOUBLE, a_to, 0, grid, &req[2]);
            MPI_Isend(b, blk, MPI_DOUBLE, b_to, 1, grid, &req[3]);
            comm += MPI_Wtime() - t;
        }

        t = MPI_Wtime();
        block_multiply_add(a, b, c, bs);           /* step 7, messages in flight */
        compute += MPI_Wtime() - t;

        if (shifting) {                            /* step 8: finish the shifts */
            t = MPI_Wtime();
            MPI_Waitall(4, req, MPI_STATUSES_IGNORE);
            swap_buffers(&a, &a_next);
            swap_buffers(&b, &b_next);
            comm += MPI_Wtime() - t; /* only the time that was NOT hidden */
        }
    }

    double t_cannon = MPI_Wtime();

    /* ---------------- gather C(i,j) on rank 0 ---------------- */
    double *recvC = (rank == 0) ? mat_alloc((size_t)p, (size_t)blk) : NULL;
    MPI_Gather(c, blk, MPI_DOUBLE, recvC, blk, MPI_DOUBLE, 0, grid);

    double *C = NULL;
    if (rank == 0) {
        double *Cp = mat_alloc((size_t)N, (size_t)N);
        for (int r = 0; r < p; r++) {
            int cc[2];
            MPI_Cart_coords(grid, r, 2, cc);
            block_insert(Cp, N, cc[0], cc[1], bs, recvC + (size_t)r * blk);
        }
        C = mat_alloc((size_t)n, (size_t)n);
        mat_unpad(Cp, N, C, n);
        free(Cp);
        free(recvC);
    }
    double t_end = MPI_Wtime();

    /* slowest process decides the parallel time */
    double max_compute, max_comm;
    MPI_Reduce(&compute, &max_compute, 1, MPI_DOUBLE, MPI_MAX, 0, grid);
    MPI_Reduce(&comm, &max_comm, 1, MPI_DOUBLE, MPI_MAX, 0, grid);

    int ok = 1;
    if (rank == 0) {
        if (opt.print) {
            mat_print("A", n, A, 8);
            mat_print("B", n, B, 8);
            mat_print("C = A x B", n, C, 8);
        }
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

        double total = t_end - t_start;
        if (opt.csv) {
            printf("CSV,mpi_overlap,%d,%d,%d,%.6f,%.6f,%.6f\n", n, p, q, total, max_compute, max_comm);
        } else {
            printf("Version        : MPI Cannon (overlapped shifts)\n");
            printf("Matrix size    : %d x %d\n", n, n);
            printf("Processes      : %d (grid %d x %d, block size %d)\n", p, q, q, bs);
            printf("Scatter        : %.6f s\n", t_dist - t_start);
            printf("Cannon steps   : %.6f s  (compute %.6f s, shifts %.6f s, slowest rank)\n",
                   t_cannon - t_dist, max_compute, max_comm);
            printf("Gather         : %.6f s\n", t_end - t_cannon);
            printf("Total time     : %.6f s\n", total);
        }
        free(A); free(B); free(C);
    }

    free(a); free(b); free(c);
    free(a_next); free(b_next);
    MPI_Comm_free(&grid);
    MPI_Comm_free(&active);

    MPI_Finalize();
    return ok ? 0 : 2;
}
