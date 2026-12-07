#!/usr/bin/env bash
# Timing comparison: Sequential vs OpenMP vs MPI for several matrix sizes
# and worker counts. Each configuration runs REPEATS times; every run is one
# line in results/benchmark.csv. Then make the charts with:
#     python3 scripts/plot_results.py
#
# Change the defaults with environment variables, e.g.
#     SIZES="512 1024 2048" WORKERS="1 4 9 16" REPEATS=5 bash scripts/run_benchmarks.sh
#
# Workers: for OpenMP this is the thread count; for MPI it is the process
# count (use perfect squares - 1, 4, 9, 16 - so no process stays idle).
set -eu
cd "$(dirname "$0")/.."

SIZES=${SIZES:-"256 512 1024 1536"}
WORKERS=${WORKERS:-"1 4 9 16"}
REPEATS=${REPEATS:-3}
MPIRUN=${MPIRUN:-mpirun}
MPI_FLAGS=${MPI_FLAGS:-"--oversubscribe"}
if [ "$(id -u)" = "0" ]; then MPI_FLAGS="$MPI_FLAGS --allow-run-as-root"; fi

mkdir -p results
OUT=results/benchmark.csv
echo "version,n,workers,grid_q,total_s,compute_s,comm_s" > "$OUT"

run() { "$@" --csv | grep '^CSV,' | cut -d, -f2- >> "$OUT"; }

echo "Machine: $(nproc 2>/dev/null || echo '?') cores"
for n in $SIZES; do
  echo "n = $n"
  for r in $(seq "$REPEATS"); do
    run ./bin/cannon_seq -n "$n" --naive
    run ./bin/cannon_seq -n "$n" -q 4
    for w in $WORKERS; do
      run ./bin/cannon_omp -n "$n" -t "$w"
      run $MPIRUN $MPI_FLAGS -np "$w" ./bin/cannon_mpi -n "$n"
    done
  done
done

echo "Saved $OUT"
echo "Average total time (s):"
awk -F, 'NR>1 { k=$1","$2","$3; s[k]+=$5; c[k]++ }
         END { for (k in s) printf "  %-28s %.4f\n", k, s[k]/c[k] }' "$OUT" | sort -t, -k2,2n -k1,1 -k3,3n
