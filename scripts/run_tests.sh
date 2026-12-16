#!/usr/bin/env bash
# Correctness tests for all three versions.
# Every run multiplies with Cannon and checks the result against the plain
# triple loop (--verify). Sizes include odd values that are NOT divisible by
# the grid size, to exercise the padding, and process/thread counts that are
# not perfect squares.
#
#   bash scripts/run_tests.sh
set -u
cd "$(dirname "$0")/.."

MPIRUN=${MPIRUN:-mpirun}
MPI_FLAGS=${MPI_FLAGS:-"--oversubscribe"}
# OpenMPI refuses to run as root unless told to (only relevant in containers)
if [ "$(id -u)" = "0" ]; then MPI_FLAGS="$MPI_FLAGS --allow-run-as-root"; fi

pass=0; fail=0
check() {
  local label=$1; shift
  if out=$("$@" 2>&1) && grep -q "PASSED" <<<"$out"; then
    pass=$((pass + 1))
  else
    fail=$((fail + 1)); echo "FAIL: $label"; echo "$out" | tail -5
  fi
}

SIZES="1 2 3 5 7 16 31 64 100 129"

echo "== Sequential =="
for n in $SIZES; do
  check "seq naive n=$n" ./bin/cannon_seq -n "$n" --naive --verify
  for q in 1 2 3 4 5; do check "seq n=$n q=$q" ./bin/cannon_seq -n "$n" -q "$q" --verify; done
done

echo "== OpenMP =="
for n in $SIZES; do
  for t in 1 2 3 4 6 9 16; do check "omp n=$n t=$t" ./bin/cannon_omp -n "$n" -t "$t" --verify; done
done

echo "== MPI =="
for n in $SIZES; do
  for p in 1 2 4 5 9 16; do
    check "mpi n=$n p=$p" $MPIRUN $MPI_FLAGS -np "$p" ./bin/cannon_mpi -n "$n" --verify
  done
done

echo "== MPI (overlapped shifts) =="
for n in $SIZES; do
  for p in 1 2 4 5 9 16; do
    check "mpi_overlap n=$n p=$p" $MPIRUN $MPI_FLAGS -np "$p" ./bin/cannon_mpi_overlap -n "$n" --verify
  done
done

echo "== File input / output (all versions must write identical C) =="
tmp=$(mktemp -d)
./bin/matgen 37 "$tmp/A.txt" 7 >/dev/null
./bin/matgen 37 "$tmp/B.txt" 8 >/dev/null
check "seq files"  ./bin/cannon_seq -a "$tmp/A.txt" -b "$tmp/B.txt" -q 3 -o "$tmp/C_seq.txt" --verify
check "omp files"  ./bin/cannon_omp -a "$tmp/A.txt" -b "$tmp/B.txt" -t 4 -o "$tmp/C_omp.txt" --verify
check "mpi files"  $MPIRUN $MPI_FLAGS -np 4 ./bin/cannon_mpi -a "$tmp/A.txt" -b "$tmp/B.txt" -o "$tmp/C_mpi.txt" --verify
if cmp -s "$tmp/C_seq.txt" "$tmp/C_omp.txt" && cmp -s "$tmp/C_seq.txt" "$tmp/C_mpi.txt"; then
  pass=$((pass + 1))
else
  fail=$((fail + 1)); echo "FAIL: output files differ between versions"
fi
./bin/matgen 64 "$tmp/A.bin" 3 >/dev/null
./bin/matgen 64 "$tmp/B.bin" 4 >/dev/null
check "binary files" $MPIRUN $MPI_FLAGS -np 4 ./bin/cannon_mpi -a "$tmp/A.bin" -b "$tmp/B.bin" --verify
rm -rf "$tmp"

echo
echo "Passed: $pass   Failed: $fail"
[ "$fail" -eq 0 ]
