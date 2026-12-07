/*
 * matrix.c - implementation of the shared helpers (see matrix.h).
 */
#define _POSIX_C_SOURCE 199309L
#include "matrix.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif

/* ------------------------------------------------------------------ */
/* allocation                                                          */
/* ------------------------------------------------------------------ */
double *mat_alloc(size_t rows, size_t cols)
{
    double *m = (double *)calloc(rows * cols, sizeof(double));
    if (!m) {
        fprintf(stderr, "Out of memory allocating %zu x %zu matrix\n", rows, cols);
        exit(EXIT_FAILURE);
    }
    return m;
}

void mat_free(double *m) { free(m); }

/* ------------------------------------------------------------------ */
/* file I/O                                                            */
/* ------------------------------------------------------------------ */
static int ends_with(const char *s, const char *suffix)
{
    size_t ls = strlen(s), lx = strlen(suffix);
    return ls >= lx && strcmp(s + ls - lx, suffix) == 0;
}

int mat_read(const char *path, int *n, double **out)
{
    int binary = ends_with(path, ".bin");
    FILE *f = fopen(path, binary ? "rb" : "r");
    if (!f) {
        fprintf(stderr, "Cannot open '%s' for reading\n", path);
        return -1;
    }

    int size = 0;
    if (binary) {
        if (fread(&size, sizeof(int), 1, f) != 1) size = 0;
    } else {
        if (fscanf(f, "%d", &size) != 1) size = 0;
    }
    if (size <= 0) {
        fprintf(stderr, "'%s': invalid matrix size\n", path);
        fclose(f);
        return -1;
    }

    size_t count = (size_t)size * (size_t)size;
    double *m = mat_alloc((size_t)size, (size_t)size);
    if (binary) {
        if (fread(m, sizeof(double), count, f) != count) {
            fprintf(stderr, "'%s': file is shorter than %d x %d values\n", path, size, size);
            free(m);
            fclose(f);
            return -1;
        }
    } else {
        for (size_t i = 0; i < count; i++) {
            if (fscanf(f, "%lf", &m[i]) != 1) {
                fprintf(stderr, "'%s': expected %zu values, found %zu\n", path, count, i);
                free(m);
                fclose(f);
                return -1;
            }
        }
    }
    fclose(f);
    *n = size;
    *out = m;
    return 0;
}

int mat_write(const char *path, int n, const double *m)
{
    int binary = ends_with(path, ".bin");
    FILE *f = fopen(path, binary ? "wb" : "w");
    if (!f) {
        fprintf(stderr, "Cannot open '%s' for writing\n", path);
        return -1;
    }
    if (binary) {
        fwrite(&n, sizeof(int), 1, f);
        fwrite(m, sizeof(double), (size_t)n * (size_t)n, f);
    } else {
        fprintf(f, "%d\n", n);
        for (int r = 0; r < n; r++) {
            for (int c = 0; c < n; c++)
                fprintf(f, c + 1 < n ? "%.10g " : "%.10g", m[(size_t)r * n + c]);
            fputc('\n', f);
        }
    }
    fclose(f);
    return 0;
}

/* ------------------------------------------------------------------ */
/* generation (xorshift32 -> identical output on every platform)       */
/* ------------------------------------------------------------------ */
void mat_random(int n, double *m, unsigned int seed)
{
    unsigned int x = seed ? seed : 0x9E3779B9u;
    size_t count = (size_t)n * (size_t)n;
    for (size_t i = 0; i < count; i++) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        m[i] = (double)(x % 10u);
    }
}

/* ------------------------------------------------------------------ */
/* padding                                                             */
/* ------------------------------------------------------------------ */
double *mat_pad(const double *src, int n, int np)
{
    double *dst = mat_alloc((size_t)np, (size_t)np);
    for (int r = 0; r < n; r++)
        memcpy(dst + (size_t)r * np, src + (size_t)r * n, (size_t)n * sizeof(double));
    return dst;
}

void mat_unpad(const double *src, int np, double *dst, int n)
{
    for (int r = 0; r < n; r++)
        memcpy(dst + (size_t)r * n, src + (size_t)r * np, (size_t)n * sizeof(double));
}

/* ------------------------------------------------------------------ */
/* blocks                                                              */
/* ------------------------------------------------------------------ */
void block_extract(const double *M, int N, int bi, int bj, int bs, double *blk)
{
    const double *start = M + (size_t)bi * bs * N + (size_t)bj * bs;
    for (int r = 0; r < bs; r++)
        memcpy(blk + (size_t)r * bs, start + (size_t)r * N, (size_t)bs * sizeof(double));
}

void block_insert(double *M, int N, int bi, int bj, int bs, const double *blk)
{
    double *start = M + (size_t)bi * bs * N + (size_t)bj * bs;
    for (int r = 0; r < bs; r++)
        memcpy(start + (size_t)r * N, blk + (size_t)r * bs, (size_t)bs * sizeof(double));
}

void block_multiply_add(const double *A, const double *B, double *C, int bs)
{
    /* i-k-j order: the inner loop walks B and C row-wise (contiguous). */
    for (int i = 0; i < bs; i++) {
        double *c_row = C + (size_t)i * bs;
        for (int k = 0; k < bs; k++) {
            double a = A[(size_t)i * bs + k];
            const double *b_row = B + (size_t)k * bs;
            for (int j = 0; j < bs; j++)
                c_row[j] += a * b_row[j];
        }
    }
}

/* ------------------------------------------------------------------ */
/* reference + checking                                                */
/* ------------------------------------------------------------------ */
void mat_multiply_naive(int n, const double *A, const double *B, double *C)
{
    memset(C, 0, (size_t)n * n * sizeof(double));
    block_multiply_add(A, B, C, n); /* the whole matrix is one big block */
}

double mat_max_abs_diff(int n, const double *X, const double *Y)
{
    double worst = 0.0;
    size_t count = (size_t)n * (size_t)n;
    for (size_t i = 0; i < count; i++) {
        double d = fabs(X[i] - Y[i]);
        if (d > worst) worst = d;
    }
    return worst;
}

void mat_print(const char *name, int n, const double *m, int max_show)
{
    int show = n < max_show ? n : max_show;
    printf("%s (%d x %d)%s:\n", name, n, n, show < n ? ", top-left corner" : "");
    for (int r = 0; r < show; r++) {
        printf("  ");
        for (int c = 0; c < show; c++) printf("%8.6g ", m[(size_t)r * n + c]);
        printf(show < n ? "...\n" : "\n");
    }
    if (show < n) printf("  ...\n");
}

/* ------------------------------------------------------------------ */
/* helpers                                                             */
/* ------------------------------------------------------------------ */
double wall_time(void)
{
#ifdef _WIN32
    static LARGE_INTEGER freq;
    LARGE_INTEGER now;
    if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart / (double)freq.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
#endif
}

int int_sqrt_floor(int x)
{
    if (x <= 0) return 0;
    int r = (int)sqrt((double)x);
    while (r * r > x) r--;
    while ((r + 1) * (r + 1) <= x) r++;
    return r;
}

int is_perfect_square(int x)
{
    int r = int_sqrt_floor(x);
    return r * r == x;
}
