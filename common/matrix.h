/*
 * matrix.h - shared helpers for all three versions of Cannon's algorithm
 * (Sequential, OpenMP, MPI).
 *
 * Matrices are square n x n, stored row-major in one contiguous array of
 * doubles: element (r, c) lives at m[r * n + c].
 *
 * File formats (picked by extension):
 *   *.txt  -> first number is n, then n*n numbers (whitespace separated)
 *   *.bin  -> int32 n, then n*n float64 values (fast for big matrices)
 */
#ifndef CANNON_MATRIX_H
#define CANNON_MATRIX_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------- allocation ---------- */
double *mat_alloc(size_t rows, size_t cols);          /* zero-initialised */
void    mat_free(double *m);

/* ---------- file I/O ---------- */
/* Reads a square matrix. Returns 0 on success, sets *n and *out (caller frees). */
int mat_read(const char *path, int *n, double **out);
/* Writes a square matrix. Returns 0 on success. */
int mat_write(const char *path, int n, const double *m);

/* ---------- generation ---------- */
/* Fills with small random integers in [0, 9] (stored as double) so that
 * every product is computed exactly and results can be compared with ==.
 * Uses its own generator, so the same seed gives the same matrix on
 * Linux, macOS and Windows. */
void mat_random(int n, double *m, unsigned int seed);

/* ---------- padding (lets n be any size, not only a multiple of q) ---------- */
/* Copies an n x n matrix into the top-left corner of a zeroed np x np matrix. */
double *mat_pad(const double *src, int n, int np);
/* Copies the top-left n x n corner of an np x np matrix into dst. */
void mat_unpad(const double *src, int np, double *dst, int n);

/* ---------- blocks (the sub-matrices A(i,j), B(i,j), C(i,j)) ---------- */
/* Copy block (bi, bj) of size bs x bs out of / into an N x N matrix. */
void block_extract(const double *M, int N, int bi, int bj, int bs, double *blk);
void block_insert(double *M, int N, int bi, int bj, int bs, const double *blk);
/* C += A * B for bs x bs blocks (i-k-j loop order: cache friendly). */
void block_multiply_add(const double *A, const double *B, double *C, int bs);

/* ---------- reference + checking ---------- */
/* Plain triple-loop C = A * B (used as the baseline and to verify results). */
void   mat_multiply_naive(int n, const double *A, const double *B, double *C);
double mat_max_abs_diff(int n, const double *X, const double *Y);
void   mat_print(const char *name, int n, const double *m, int max_show);

/* ---------- helpers ---------- */
double wall_time(void);          /* seconds, monotonic, portable */
int    int_sqrt_floor(int x);    /* floor(sqrt(x)) using integers only */
int    is_perfect_square(int x);

#ifdef __cplusplus
}
#endif

#endif /* CANNON_MATRIX_H */
