# Benchmark machine

Results in this folder (`benchmark.csv`, `summary.md`, `time_vs_workers.png`,
`speedup.png`) were produced on 2026-12-16 by Jana Wael (Team 18) on the
machine below. The report's earlier timings came from a 2-core machine.

## Hardware

| | |
|---|---|
| CPU | 11th Gen Intel(R) Core(TM) i7-1195G7 @ 2.90GHz (laptop, plugged in, other apps closed) |
| Physical cores | 4 (1 socket x 4 cores) |
| Hardware threads | 8 (2 threads per core, Hyper-Threading) |
| RAM | 11.7 GB installed; 5.7 GiB visible inside WSL |

## Software

| | |
|---|---|
| Host OS | Windows 11 Home, version 10.0.26300 (build 26300) |
| WSL | WSL 2, version 2.6.2.0, kernel 6.6.87.2-microsoft-standard-WSL2 |
| Linux distro | Ubuntu 24.04.5 LTS |
| Compiler | gcc (Ubuntu 13.3.0-6ubuntu2~24.04.2) 13.3.0, flags `-O3 -std=c11 -Wall -Wextra` (OpenMP: `-fopenmp`) |
| MPI | Open MPI 4.1.6 (`mpicc` / `mpirun`) |
| Python | Python 3.12.3, matplotlib 3.6.3 |

## Where the repo was cloned

- Windows: `C:\Users\janaw\OneDrive\Documents\GitHub\parallel-cannon-hpc`
- WSL: `/mnt/c/Users/janaw/OneDrive/Documents/GitHub/parallel-cannon-hpc`
- Branch `jana/benchmarks`, created from `main` at commit `301e464`.

## Commands run (inside WSL, from the repo folder)

```bash
make && make test        # all 4 programs built; run_tests.sh: Passed: 195   Failed: 0
SIZES="512 1024 1536 2048" WORKERS="1 4 9" REPEATS=3 make bench
python3 scripts/plot_results.py
```

## Notes

- WORKERS is the OpenMP thread count and the MPI process count. MPI uses a
  sqrt(p) x sqrt(p) process grid, so only perfect squares were used: 1, 4
  (= physical cores, 2x2 grid) and 9 (3x3 grid). 16 was skipped as far above
  the core count. 9 is above both the physical cores (4) and hardware threads
  (8); `run_benchmarks.sh` passes `--oversubscribe` to `mpirun` so it can run.
- Every configuration ran 3 times; `benchmark.csv` has every run (96 rows),
  `summary.md` and the charts use the average.
- Run-to-run spread was largest at n = 2048 (for example MPI with 4 processes:
  2.58 s to 5.54 s), which suggests the laptop CPU changing its clock speed
  (turbo / thermal limits) during the long runs. Treat n = 2048 averages with
  that in mind.
- `make` printed a "clock skew" warning, caused by file timestamps on the
  Windows drive (`/mnt/c`) as seen from WSL. All programs were built fresh and
  all tests passed.
