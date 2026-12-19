# Parallel Cannon's Algorithm (CSE421 HPC Project, Fall 2026)

Team 18: Ahmed ElSayed (23P0019), Abdelrahman Zayed (23P0094), Hassan Hazem (23P0415), Jana Wael (23P0200), Mariam Shemies (23P0178).

Multiplying two n x n matrices (C = A x B) with Cannon's algorithm. We wrote three versions as the project asks:

| Version | Program | Source |
|---|---|---|
| Sequential | `cannon_seq` | `src/sequential/cannon_seq.c` |
| OpenMP | `cannon_omp` | `src/openmp/cannon_omp.c` |
| MPI | `cannon_mpi` | `src/mpi/cannon_mpi.c` |

We also tried an extra MPI version, `cannon_mpi_overlap`, that sends the next blocks while it multiplies the current ones. It's not one of the required versions. See `docs/MPI_OVERLAP.md`.

The number of threads/processes and the matrix size can be anything. If n doesn't divide by the grid size we pad with zeros, and if the MPI process count isn't a perfect square we use the biggest square grid that fits and the extra processes just exit. We don't use any library for the algorithm or for reading/writing matrices.

## Build

Linux / WSL (needs gcc with OpenMP and OpenMPI or MPICH):

```bash
make
```

Windows (Visual Studio + MS-MPI):

```bash
cmake -S . -B build
cmake --build build --config Release
```

More details for Windows are in `docs/WINDOWS.md`.

## Run

```bash
./bin/cannon_seq -n 1024 --naive        # normal triple loop (our baseline)
./bin/cannon_seq -n 1024 -q 4           # sequential Cannon with a 4x4 grid
./bin/cannon_omp -n 1024 -t 4           # OpenMP, 4 threads
mpirun -np 9 ./bin/cannon_mpi -n 1024   # MPI, 3x3 grid
```

Options:

| Option | Meaning |
|---|---|
| `-n N` | random N x N matrices (values 0-9) |
| `-a A.txt -b B.txt` | read A and B from files |
| `-s SEED` | seed for the random matrices |
| `-o C.txt` | write C to a file |
| `-q Q` | grid size for sequential/OpenMP |
| `-t T` | number of OpenMP threads |
| `--verify` | check C against the triple loop |
| `--print` | print the top-left part of A, B and C |
| `--csv` | print one CSV line (used by the benchmark script) |

Matrix files: `.txt` is n followed by the n*n values, `.bin` is an int n followed by n*n doubles (faster for big matrices). `bin/matgen` makes them:

```bash
./bin/matgen 6 data/A.txt 1
./bin/matgen 6 data/B.txt 2
mpirun -np 4 ./bin/cannon_mpi -a data/A.txt -b data/B.txt --print --verify
```

## Tests and timing

```bash
make test                         # 255 checks, sizes 1 to 129, 1 to 16 threads/processes
bash scripts/run_test_record.sh   # 7 datasets x all versions x 1-16 workers, saved to results/test_record.csv
make bench                        # timings, saved to results/benchmark.csv
python3 scripts/plot_results.py   # charts + summary table
```

You can change the benchmark settings, e.g. `SIZES="512 1024 2048" WORKERS="1 4 9" REPEATS=5 make bench`. Our results from a 4-core laptop are in `results/` (machine details in `results/MACHINE.md`).

## Folders

```
common/          matrix I/O, blocks, timer, option parser
src/             the sequential, OpenMP and MPI versions
tools/matgen.c   makes input files
scripts/         tests (Linux and Windows), benchmarks, charts
results/         our test and timing results
docs/            notes on the algorithm, Windows build, overlap version
```
