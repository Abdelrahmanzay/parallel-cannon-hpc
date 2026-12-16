# Parallel Cannon's Algorithm — HPC Project (Fall 2026)

Matrix multiplication **C = A × B** (two n × n matrices) with Cannon's algorithm, implemented in three versions as required:

| Version | Program | Source |
|---|---|---|
| Sequential | `cannon_seq` | `src/sequential/cannon_seq.c` |
| OpenMP (threads) | `cannon_omp` | `src/openmp/cannon_omp.c` |
| MPI (processes) | `cannon_mpi` | `src/mpi/cannon_mpi.c` |

There is also an extra MPI variant, `cannon_mpi_overlap` (`src/mpi/cannon_mpi_overlap.c`), that sends the next blocks while it multiplies the current ones. It is not one of the three required versions; [docs/MPI_OVERLAP.md](docs/MPI_OVERLAP.md) explains it and compares it with `cannon_mpi`.

**Team 18**

| ID | Name |
|---|---|
| 23P0019 | Ahmed ElSayed |
| 23P0094 | Abdelrahman Zayed |
| 23P0415 | Hassan Hazem |
| 23P0200 | Jana Wael |
| 23P0178 | Mariam Shemies |

## Project requirements and where they are covered

| Requirement (project PDF + TA answers) | How |
|---|---|
| Sequential, OpenMP and MPI versions (one of each, not mixed) | Three separate programs above |
| Code must solve the problem in parallel | OpenMP: block multiplications of each step run in parallel threads. MPI: each process owns one block and blocks move between processes with `MPI_Sendrecv_replace` on a periodic Cartesian grid |
| Number of processes / threads is dynamic | `-t T` or `OMP_NUM_THREADS` for OpenMP, `mpirun -np P` for MPI — any value works (see below) |
| Input size is dynamic | `-n N` for any N, or read any size from files; N does not need to be divisible by the grid size (zero padding) |
| Steps 1–9 of the description | Followed one by one; the comments in each source file name the step numbers |
| Test on many inputs and node counts | `scripts/run_tests.sh`: 255 checks over 10 sizes, 1–16 threads/processes, file input |
| Time comparison for the report | `scripts/run_benchmarks.sh` + `scripts/plot_results.py` → CSV, table and charts; results from a 4-core laptop are in [results/](results/) (machine details in [results/MACHINE.md](results/MACHINE.md)) |
| External libraries only for I/O | No libraries used for the algorithm; matrix files are read and written by our own code (`common/matrix.c`) |

## Build

**Linux / macOS / WSL** (needs `gcc` with OpenMP and an MPI such as OpenMPI or MPICH):

```bash
make            # builds bin/cannon_seq, bin/cannon_omp, bin/cannon_mpi, bin/cannon_mpi_overlap, bin/matgen
```

**Windows (Visual Studio + MS-MPI)** — install the MS-MPI runtime and SDK, then:

```bash
cmake -S . -B build
cmake --build build --config Release
```

Full Windows instructions (installing the tools, run commands, `scripts\run_tests.ps1`, known issues): [docs/WINDOWS.md](docs/WINDOWS.md).

## Run

```bash
# Sequential: naive triple loop (baseline) and sequential Cannon on a 4x4 block grid
./bin/cannon_seq -n 1024 --naive
./bin/cannon_seq -n 1024 -q 4

# OpenMP with 4 threads (grid chosen automatically: 2x2 blocks)
./bin/cannon_omp -n 1024 -t 4

# MPI with 9 processes (3x3 process grid)
mpirun -np 9 ./bin/cannon_mpi -n 1024
```

Common options:

| Option | Meaning |
|---|---|
| `-n N` | random N × N matrices (integers 0–9, same on every OS) |
| `-a A.txt -b B.txt` | read A and B from files instead |
| `-s SEED` | seed for random matrices |
| `-o C.txt` | write the result |
| `--verify` | compare with the naive triple loop and print PASSED/FAILED |
| `--print` | print the top-left corner of A, B and C (for report screenshots) |
| `--csv` | one CSV line, used by the benchmark script |
| `-q Q` | Q × Q block grid (sequential/OpenMP) |
| `-t T` | OpenMP threads |

Matrix files: `.txt` = the size n followed by n·n numbers; `.bin` = int32 n followed by n·n doubles (fast for big matrices). Create them with:

```bash
./bin/matgen 6 data/A.txt 1
./bin/matgen 6 data/B.txt 2
./bin/cannon_mpi -a data/A.txt -b data/B.txt --print --verify -o data/C.txt   # with mpirun -np 4
```

### Dynamic processes / threads

* **MPI** — Cannon needs a square q × q grid. With `-np P` the program uses the largest q with q² ≤ P; if P is not a perfect square the extra processes are excluded and a note is printed. Use 1, 4, 9, 16, 25 … to use every process.
* **OpenMP** — any thread count. The grid is ceil(√T) × ceil(√T) blocks, so there is at least one block per thread; with T = 4, 9, 16 … each thread is exactly one P(i,j). `-q` overrides the grid.

## Tests and benchmarks

```bash
make test                         # all versions, sizes 1..129, 1..16 workers
make bench                        # writes results/benchmark.csv
python3 scripts/plot_results.py   # results/time_vs_workers.png, speedup.png, summary.md
```

Change the benchmark settings with environment variables:
`SIZES="512 1024 2048" WORKERS="1 4 9 16" REPEATS=5 make bench`.

Run the benchmarks on a machine with at least 4 physical cores; with more workers than cores the parallel versions slow down because the workers share cores.

## Repository layout

```
common/            matrix I/O, blocks, timer, option parser (shared)
src/sequential/    sequential version
src/openmp/        OpenMP version
src/mpi/           MPI version (cannon_mpi.c) and the overlapped variant (cannon_mpi_overlap.c)
tools/matgen.c     input file generator
scripts/           tests (Linux and Windows), benchmarks, charts, overlap timings
results/           benchmark results from a 4-core laptop
docs/ALGORITHM.md    how the algorithm and each version work (for the report/discussion)
docs/WINDOWS.md      building and testing on Windows (Visual Studio + MS-MPI)
docs/MPI_OVERLAP.md  the overlapped MPI variant and its timings
```

## Deadlines

* LMS submission: **19/12/2026, 11:59 pm**
* Discussions: from **20/12/2026**
