# Build all three versions of Cannon's algorithm (Linux / macOS / WSL).
#
#   make            -> bin/cannon_seq, bin/cannon_omp, bin/cannon_mpi,
#                      bin/cannon_mpi_overlap, bin/matgen
#   make test       -> correctness tests for every version
#   make bench      -> timing comparison, writes results/benchmark.csv
#   make clean
#
# On Windows with Visual Studio + MS-MPI use CMake instead (see README).

CC      ?= gcc
MPICC   ?= mpicc
CFLAGS  ?= -O3 -std=c11 -Wall -Wextra
LDLIBS  = -lm

COMMON  = common/matrix.c common/options.c
HEADERS = common/matrix.h common/options.h

all: bin/cannon_seq bin/cannon_omp bin/cannon_mpi bin/cannon_mpi_overlap bin/matgen

bin:
	mkdir -p bin

bin/cannon_seq: src/sequential/cannon_seq.c $(COMMON) $(HEADERS) | bin
	$(CC) $(CFLAGS) -o $@ src/sequential/cannon_seq.c $(COMMON) $(LDLIBS)

bin/cannon_omp: src/openmp/cannon_omp.c $(COMMON) $(HEADERS) | bin
	$(CC) $(CFLAGS) -fopenmp -o $@ src/openmp/cannon_omp.c $(COMMON) $(LDLIBS)

bin/cannon_mpi: src/mpi/cannon_mpi.c $(COMMON) $(HEADERS) | bin
	$(MPICC) $(CFLAGS) -o $@ src/mpi/cannon_mpi.c $(COMMON) $(LDLIBS)

bin/cannon_mpi_overlap: src/mpi/cannon_mpi_overlap.c $(COMMON) $(HEADERS) | bin
	$(MPICC) $(CFLAGS) -o $@ src/mpi/cannon_mpi_overlap.c $(COMMON) $(LDLIBS)

bin/matgen: tools/matgen.c $(COMMON) $(HEADERS) | bin
	$(CC) $(CFLAGS) -o $@ tools/matgen.c common/matrix.c $(LDLIBS)

test: all
	bash scripts/run_tests.sh

bench: all
	bash scripts/run_benchmarks.sh

clean:
	rm -rf bin

.PHONY: all test bench clean
