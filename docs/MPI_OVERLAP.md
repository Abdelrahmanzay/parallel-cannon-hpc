# MPI with Overlapped Shifts (`cannon_mpi_overlap`)

**Result:** on one machine, overlapping the shifts gives no reliable speed-up. The processes share memory, so there is little communication to hide, and the measured shift time did not go down. The design is meant for processes connected by a network.

## 1. The idea

`cannon_mpi` multiplies, then stops and waits while A and B are shifted. `cannon_mpi_overlap` gives each matrix a second buffer and does both at once:

1. `MPI_Irecv` the next blocks into the spare buffers and `MPI_Isend` the current blocks.
2. Multiply the current blocks while the messages travel.
3. `MPI_Waitall`, then swap the current and spare pointers.

This is safe because the multiplication only reads the blocks being sent, and nobody touches the spare buffers before `MPI_Waitall` returns. In the best case a step costs max(compute, shift) instead of compute + shift. The price is memory: 5 blocks per process instead of 3.

The first alignment is still blocking, because the first multiplication needs the aligned blocks. Options, padding and handling of any process count are the same as in `cannon_mpi`.

## 2. Comparison

**Test machine:** laptop with an Intel Core i7-1195G7 (**4 physical cores**, 8 threads), Windows, MS-MPI, Release build.

Average of 3 runs with `--csv`. A negative difference means the overlapped version was faster.

| n | Processes | `cannon_mpi` total (s) | `cannon_mpi_overlap` total (s) | Difference | `cannon_mpi` shifts (s) | `cannon_mpi_overlap` shifts (s) |
|---|---|---|---|---|---|---|
| 1024 | 4 | 0.145 | 0.148 | +2% | 0.015 | 0.015 |
| 1536 | 4 | 0.690 | 0.656 | −5% | 0.046 | 0.042 |
| 2048 | 4 | 2.024 | 2.048 | +1% | 0.059 | 0.044 |
| 1024 | 9 | 0.168 | 0.165 | −2% | 0.067 | 0.057 |
| 1536 | 9 | 0.469 | 0.467 | 0% | 0.108 | 0.108 |
| 2048 | 9 | 1.708 | 1.698 | −1% | 0.195 | 0.216 |

*Shifts* is the time the slowest process spent in communication calls, including the first alignment. For the overlapped version it is the part that was **not** hidden.

**The 4-process rows are the main result**, because each process can have its own core. With 9 processes there are more processes than the 8 threads, so they wait for a CPU. Those times are probably slower than on a machine with 9 or more cores.

To see whether the small differences are real, every setting was run 10 times (the first 3 are the runs above), alternating which version went first:

| n | Processes | `cannon_mpi` median (min–max) (s) | `cannon_mpi_overlap` median (min–max) (s) | Difference | Overlap faster in |
|---|---|---|---|---|---|
| 1024 | 4 | 0.150 (0.125–0.183) | 0.161 (0.142–0.191) | +7% | 5 of 10 |
| 1536 | 4 | 0.676 (0.638–0.790) | 0.671 (0.645–0.733) | −1% | 7 of 10 |
| 2048 | 4 | 1.946 (1.853–2.220) | 1.965 (1.834–2.214) | +1% | 4 of 10 |
| 1024 | 9 | 0.170 (0.136–0.198) | 0.161 (0.145–0.201) | −5% | 6 of 10 |
| 1536 | 9 | 0.478 (0.442–0.530) | 0.470 (0.437–0.506) | −2% | 6 of 10 |
| 2048 | 9 | 1.643 (1.606–1.721) | 1.628 (1.584–1.760) | −1% | 5 of 10 |

They are not. The ranges overlap in every row, and the overlapped version was faster in only 33 of the 60 pairs of runs, close to a coin toss. An earlier test on a 2-core Linux virtual machine with Open MPI also showed no reliable difference.

## 3. Why it is not faster on one machine

Medians of the 10 laptop runs with 4 processes:

| n | Multiply (s) | `cannon_mpi` shifts (s) | `cannon_mpi_overlap` shifts (s) |
|---|---|---|---|
| 1024 | 0.123 | 0.015 | 0.016 |
| 1536 | 0.625 | 0.033 | 0.037 |
| 2048 | 1.856 | 0.048 | 0.054 |

* **There is little to hide.** For n = 2048 the shifts take about 3% of the multiplication time, and part of that is the first alignment, which is not overlapped. The share is larger for small matrices (about 11% for n = 1024), but then the times are so short that normal variation between runs is bigger than any gain.
* **The shift time was not hidden.** It is about the same in both versions. Two likely reasons are that the MPI library copies large messages mainly while the program is inside an MPI call, and that a process still has to wait in `MPI_Waitall` for a slower neighbour.

A separate small test supports this. It timed one multiplication and one shift of A and B with 2 processes on 2 cores (Linux virtual machine, Open MPI), so no process had to wait for a CPU:

| Block size | Multiply (ms) | Shift A and B (ms) | Left in `MPI_Waitall` after overlapping (ms) |
|---|---|---|---|
| 342 | 12–16 | 0.4–0.6 | 0.5–1.4 |
| 683 | 191–226 | 2.4–2.6 | 2.1–2.2 |
| 1024 | 534–710 | 5.9–7.0 | 4.7–81 |

The copy itself costs only about 1–5% of the multiplication, and most of it was still left for `MPI_Waitall`.

## 4. When it would help

Across a network, a shift takes much longer while the multiplication stays the same. For example, with n = 2048 and 4 processes on different machines, each process sends two 8.4 MB blocks per shift. On 1 Gbit/s Ethernet (at most 125 MB/s) that is at least 0.13 s. One multiplication took about 0.93 s on the laptop, so a shift would cost about 14% of it or more. This is an estimate, not a measurement.

The gain depends on:

* **Shift time compared with multiply time.** The most that can be saved per step is the smaller of the two. Shift time grows with m² and multiply time with m³ (m = block size), so smaller blocks and slower networks benefit more.
* **Background progress.** The network card or MPI library must move data while the program computes. If it does not, the transfer still waits for `MPI_Waitall`. Calling `MPI_Test` during the multiplication is a common fix, and a possible next step here.

## 5. Reproduce

```bash
make
mpirun --oversubscribe -np 4 ./bin/cannon_mpi -n 2048 --csv
mpirun --oversubscribe -np 4 ./bin/cannon_mpi_overlap -n 2048 --csv
```

On Windows, this script builds the programs and repeats the whole comparison:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\run_overlap_timings.ps1
```

CSV columns: `version,n,processes,q,total,compute,shifts`. For steadier times, use a machine with at least as many physical cores as processes.

**Correctness:** `make test` runs the overlapped version on the same 10 sizes and 6 process counts as `cannon_mpi` (60 checks). All 255 checks in the script pass.
