# MPI with Overlapped Shifts (`cannon_mpi_overlap`)

**Result:** on one machine, overlapping the shifts gives no reliable speed-up. A shift there is only a memory copy that takes about 1–5% of the multiplication time, so there is almost nothing to hide. The design is meant for processes connected by a network.

## 1. The idea

`cannon_mpi` multiplies, then stops and waits while A and B are shifted. `cannon_mpi_overlap` gives each matrix a second buffer and does both at once:

1. `MPI_Irecv` the next blocks into the spare buffers and `MPI_Isend` the current blocks.
2. Multiply the current blocks while the messages travel.
3. `MPI_Waitall`, then swap the current and spare pointers.

This is safe because the multiplication only reads the blocks being sent, and nobody touches the spare buffers before `MPI_Waitall` returns. In the best case a step costs max(compute, shift) instead of compute + shift. The price is memory: 5 blocks per process instead of 3.

The first alignment is still blocking, because the first multiplication needs the aligned blocks. Options, padding and handling of any process count are the same as in `cannon_mpi`.

## 2. Comparison

Average of 3 runs with `--csv`. A negative difference means the overlapped version was faster.

| n | Processes | `cannon_mpi` total (s) | `cannon_mpi_overlap` total (s) | Difference | `cannon_mpi` shifts (s) | `cannon_mpi_overlap` shifts (s) |
|---|---|---|---|---|---|---|
| 1024 | 4 | 0.330 | 0.429 | +30% | 0.094 | 0.066 |
| 1024 | 9 | 0.294 | 0.267 | -9% | 0.104 | 0.053 |
| 1536 | 4 | 1.211 | 1.208 | 0% | 0.183 | 0.100 |
| 1536 | 9 | 1.407 | 1.528 | +9% | 0.322 | 0.159 |
| 2048 | 4 | 2.566 | 2.824 | +10% | 0.145 | 0.321 |
| 2048 | 9 | 3.488 | 2.472 | -29% | 0.430 | 0.254 |

*Shifts* is the time the slowest rank spent in communication calls. For the overlapped version this is only the part that was **not** hidden.

**Test machine:** Linux cloud VM, Intel Xeon 2.30 GHz, **2 cores**, Open MPI 4.1.6, `-O3`. With 4 and 9 processes on 2 cores, processes wait for a CPU, so times vary a lot between runs of the same program. The differences above, in both directions, are within that variation.

To check this, the comparison was repeated with 12 runs per setting:

| n | Processes | `cannon_mpi` median (min–max) (s) | `cannon_mpi_overlap` median (min–max) (s) | Difference |
|---|---|---|---|---|
| 1024 | 4 | 0.37 (0.26–0.55) | 0.32 (0.24–0.43) | -13% |
| 1024 | 9 | 0.27 (0.21–0.39) | 0.26 (0.22–0.40) | -5% |
| 1536 | 4 | 1.19 (0.81–1.96) | 1.22 (0.92–1.42) | +3% |
| 1536 | 9 | 1.19 (0.85–1.41) | 1.15 (0.87–1.38) | -3% |
| 2048 | 4 | 2.92 (2.20–3.59) | 2.82 (2.05–3.91) | -3% |
| 2048 | 9 | 3.00 (2.39–4.05) | 2.93 (2.17–3.44) | -2% |

The medians are closer and the ranges overlap in every row, so neither version can be called faster here.

## 3. Why it is not faster on one machine

To remove the CPU sharing, one multiplication and one shift of A and B were timed with 2 processes on 2 cores, using a small separate test program. The ranges are the medians of three launches, 15 repetitions each.

| Block size | Used by | Multiply (ms) | Shift A and B (ms) | Left in `MPI_Waitall` after overlapping (ms) |
|---|---|---|---|---|
| 342 | n = 1024, 9 processes | 12–16 | 0.4–0.6 | 0.5–1.4 |
| 683 | n = 2048, 9 processes | 191–226 | 2.4–2.6 | 2.1–2.2 |
| 1024 | n = 2048, 4 processes | 534–710 | 5.9–7.0 | 4.7–81 |

* **There is little to hide.** The processes share memory, so a shift is a copy. It costs about 1% of the multiplication for the large blocks and 3–5% for the smallest. Even perfect overlap could not save more than that.
* **Most of it was not hidden anyway.** The time left in `MPI_Waitall` is close to the shift time itself. In some launches it was much longer, probably because the other process finished its multiplication later. This suggests that Open MPI copies large messages mainly while the program is inside an MPI call, not during the multiplication.

## 4. When it would help

Across a network, a shift takes much longer while the multiplication stays the same. For example, with n = 2048 and 4 processes on different machines, each process sends two 8.4 MB blocks per shift. On 1 Gbit/s Ethernet (at most 125 MB/s) that is at least 0.13 s, or roughly 19–25% of the multiplication time above. This is an estimate, not a measurement.

The gain depends on:

* **Shift time compared with multiply time.** The most that can be saved per step is the smaller of the two. Shift time grows with m² and multiply time with m³ (m = block size), so smaller blocks and slower networks benefit more.
* **Background progress.** The network card or MPI library must move data while the program computes. If it does not, the transfer still waits for `MPI_Waitall`. Calling `MPI_Test` during the multiplication is a common fix, and a possible next step here.

## 5. Reproduce

```bash
make
mpirun --oversubscribe -np 4 ./bin/cannon_mpi -n 2048 --csv
mpirun --oversubscribe -np 4 ./bin/cannon_mpi_overlap -n 2048 --csv
```

CSV columns: `version,n,processes,q,total,compute,shifts`. For steadier times, use a machine with at least as many physical cores as processes.

**Correctness:** `make test` runs the overlapped version on the same 10 sizes and 6 process counts as `cannon_mpi` (60 checks). All 255 checks in the script pass.
