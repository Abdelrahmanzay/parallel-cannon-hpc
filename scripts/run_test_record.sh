#!/usr/bin/env bash
# Recorded correctness tests for the report.
#
# Runs every version on a fixed set of datasets (input matrices) and with
# several thread / process counts, verifies each result against the naive
# triple loop, and records one line per run in results/test_record.csv:
#
#   dataset,n,input,program,workers,grid_q,result,max_diff,total_s
#
#   bash scripts/run_test_record.sh
set -u
cd "$(dirname "$0")/.."

MPIRUN=${MPIRUN:-mpirun}
MPI_FLAGS=${MPI_FLAGS:-"--oversubscribe"}
if [ "$(id -u)" = "0" ]; then MPI_FLAGS="$MPI_FLAGS --allow-run-as-root"; fi

SEQ_Q="1 2 3 4 5"
OMP_T="1 2 3 4 6 8 9 16"
MPI_P="1 2 4 5 6 9 16"

mkdir -p results data/record
OUT=results/test_record.csv
echo "dataset,n,input,program,workers,grid_q,result,max_diff,total_s" > "$OUT"

# Datasets: name, size, how A and B are given
#   D1 6x6 text files (small enough to check by hand)
#   D2 37x37 text files (prime size: no grid divides it, so padding is used)
#   D3 64x64 binary files
#   D4..D7 random matrices generated in memory from a fixed seed
./bin/matgen 6   data/record/D1_A.txt 1 >/dev/null; ./bin/matgen 6   data/record/D1_B.txt 2 >/dev/null
./bin/matgen 37  data/record/D2_A.txt 7 >/dev/null; ./bin/matgen 37  data/record/D2_B.txt 8 >/dev/null
./bin/matgen 64  data/record/D3_A.bin 3 >/dev/null; ./bin/matgen 64  data/record/D3_B.bin 4 >/dev/null
./bin/matgen 1000 data/record/D7_A.bin 5 >/dev/null; ./bin/matgen 1000 data/record/D7_B.bin 6 >/dev/null

DATASETS=(
  "D1|6|text files|-a data/record/D1_A.txt -b data/record/D1_B.txt"
  "D2|37|text files|-a data/record/D2_A.txt -b data/record/D2_B.txt"
  "D3|64|binary files|-a data/record/D3_A.bin -b data/record/D3_B.bin"
  "D4|100|random (seed 11)|-n 100 -s 11"
  "D5|129|random (seed 12)|-n 129 -s 12"
  "D6|500|random (seed 13)|-n 500 -s 13"
  "D7|1000|binary files|-a data/record/D7_A.bin -b data/record/D7_B.bin"
)

record() { # dataset n input program workers grid_q -- command...
  local ds=$1 n=$2 input=$3 prog=$4 w=$5 q=$6; shift 7
  local out res diff t
  out=$("$@" --verify 2>&1)
  if grep -q "PASSED" <<<"$out"; then res=PASS; else res=FAIL; fi
  diff=$(grep -o 'max |C - C_ref| = [0-9.eE+-]*' <<<"$out" | awk '{print $NF}')
  t=$(grep -E '^Total time' <<<"$out" | awk '{print $(NF-1)}')
  # MPI with a non-square process count uses a smaller grid: record that grid
  local used
  used=$(grep -oE '(Processes +: [0-9]+ \(grid|Grid +:) [0-9]+' <<<"$out" | grep -oE '[0-9]+$')
  [ -n "$used" ] && q=$used
  echo "$ds,$n,$input,$prog,$w,$q,$res,${diff:-NA},${t:-NA}" >> "$OUT"
  [ "$res" = PASS ] || { echo "FAIL: $ds $prog $w"; echo "$out" | tail -3; }
}

for entry in "${DATASETS[@]}"; do
  IFS='|' read -r ds n input args <<<"$entry"
  echo "$ds (n = $n, $input)"
  record "$ds" "$n" "$input" sequential_naive 1 1 -- ./bin/cannon_seq $args --naive
  for q in $SEQ_Q; do
    record "$ds" "$n" "$input" sequential 1 "$q" -- ./bin/cannon_seq $args -q "$q"
  done
  for t in $OMP_T; do
    record "$ds" "$n" "$input" openmp "$t" auto -- ./bin/cannon_omp $args -t "$t"
  done
  for p in $MPI_P; do
    record "$ds" "$n" "$input" mpi "$p" auto -- $MPIRUN $MPI_FLAGS -np "$p" ./bin/cannon_mpi $args
    record "$ds" "$n" "$input" mpi_overlap "$p" auto -- $MPIRUN $MPI_FLAGS -np "$p" ./bin/cannon_mpi_overlap $args
  done
done

total=$(($(wc -l < "$OUT") - 1))
passed=$(grep -c ',PASS,' "$OUT")
echo
echo "Recorded $total runs in $OUT: $passed passed, $((total - passed)) failed"
[ "$passed" -eq "$total" ]
