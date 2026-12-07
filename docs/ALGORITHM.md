# How Cannon's Algorithm Works in This Project

Notes for the report and the discussion.

## 1. The idea

Normal matrix multiplication: `C[i][j] = Σ_k A[i][k] · B[k][j]`.

Cannon splits the matrices into a **q × q grid of blocks** and gives every block position (i, j) to one worker P(i, j), which is responsible for C(i, j):

```
C(i,j) = Σ_k  A(i,k) · B(k,j)        k = 0 .. q-1
```

So P(i, j) needs every block of **row i of A** and every block of **column j of B** — but only one pair at a time. Instead of each worker fetching all of them (lots of memory and traffic), the blocks **rotate**: A blocks travel left along their row, B blocks travel up along their column. After q steps every worker has seen every pair it needs, and each worker only ever stores **one A block, one B block and one C block**. That is why storage stays constant no matter how many processes there are (the "main advantage" in the project description).

## 2. Steps (matching the project PDF)

| PDF step | What happens | Where in the code |
|---|---|---|
| 1–2 | Split A and B into q × q blocks of size (n/q) × (n/q) | `block_extract` |
| 3 | P(i,j) holds A(i,j), B(i,j) and will compute C(i,j) | MPI: `MPI_Scatter`; Seq/OMP: block arrays |
| 4–6 | Alignment: A(i,j) moves **left by i**, B(i,j) moves **up by j** (wraparound) | MPI: `shift_block(a, …, 1, -my_i)`; Seq/OMP: done while splitting |
| 7 | C(i,j) += A_local · B_local | `block_multiply_add` |
| 8 | A one step left, B one step up (wraparound) | MPI: `shift_block(…, -1)`; Seq/OMP: pointer rotation |
| 9 | Repeat 7–8 until q multiplications are done | `for (step = 0; step < q; step++)` |

### Why the alignment works (3 × 3 example)

After alignment, P(i,j) holds A(i, i+j) and B(i+j, j) (indices mod q) — the **same k = i+j** for both, so the product is a valid term of C(i,j). Each step adds 1 to k for everyone, so after q steps every k = 0 … q-1 has been used exactly once.

```
A after alignment            B after alignment
A00 A01 A02                  B00 B11 B22
A11 A12 A10                  B10 B21 B02
A22 A20 A21                  B20 B01 B12
```

## 3. The three versions

### Sequential (`cannon_seq`)
One core simulates the grid: it loops over all (i, j) for each step. Shifting is done by **rotating pointers** to the blocks (no copying). `--naive` runs the plain triple loop instead; that is the baseline for speed-up.

### OpenMP (`cannon_omp`)
Shared memory, so blocks never have to be sent: a shift is the same pointer rotation, done by one thread (`#pragma omp single`). The q² block multiplications of a step are independent (each writes only its own C(i,j)), so they run in parallel with `#pragma omp for collapse(2)` — **no locks or atomics**.
Synchronisation = the implicit barriers:
* after multiplying (nobody shifts while others still multiply),
* after the shift (nobody multiplies with old blocks).

### MPI (`cannon_mpi`)
Distributed memory — this is the "real" Cannon:
* `MPI_Cart_create` builds a **periodic** q × q grid, so wraparound is automatic.
* `MPI_Cart_shift(grid, dim, disp, &src, &dst)` gives the neighbour to send to and receive from (dim 1 = left/right, dim 0 = up/down; negative disp = left/up).
* `MPI_Sendrecv_replace` sends my block and receives the new one into the same buffer → one buffer per matrix, no deadlock.
* Rank 0 reads/generates the matrices, `MPI_Scatter`s the blocks and `MPI_Gather`s C at the end.
* Timing reports scatter, compute, shift (communication) and gather separately; compute/shift use the **slowest** rank (`MPI_Reduce` with `MPI_MAX`).

## 4. Handling any n and any number of workers

* **n not divisible by q** — pad A and B with zeros up to N = ⌈n/q⌉·q. Zero rows/columns add nothing to the product, and the extra part of C is cut off.
* **MPI process count not a perfect square** — use q = ⌊√P⌋; the extra P − q² ranks are removed with `MPI_Comm_split(… MPI_UNDEFINED …)` and exit cleanly.
* **OpenMP thread count** — q = ⌈√T⌉ so every thread has at least one block.
* **q > n** (tiny matrix) — q is reduced to n.

## 5. Complexity (for the report)

With p = q² workers and blocks of size m = n/q:

* Computation per worker: q steps × m³ = n³/p → ideal speed-up p.
* Communication per worker (MPI): 2(q−1) + alignment shifts, each m² values → about 2·n²/√p values.
* Memory per worker: 3 blocks = 3·n²/p values (+ rank 0 keeps the full matrices for I/O).

Expected behaviour to discuss:
* Small n → parallel versions can be **slower** than sequential (thread start-up, barriers, message latency dominate).
* Large n → computation dominates and speed-up grows toward the number of physical cores.
* More workers than physical cores → no further gain (oversubscription).
* MPI on one machine pays for copying messages that OpenMP avoids; MPI's advantage is that it scales to many machines.

## 6. Verification

Random matrices contain the integers 0–9, so every partial sum is an exact integer in double precision. That makes the comparison with the naive triple loop exact: `--verify` expects a max difference of **0**.
