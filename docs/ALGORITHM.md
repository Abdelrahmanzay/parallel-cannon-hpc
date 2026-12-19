# Notes on Cannon's algorithm

Our notes for the report and the discussion.

## Idea

C(i,j) = sum over k of A(i,k) * B(k,j), for k = 0 .. q-1, where A, B and C are split into a q x q grid of blocks and worker P(i,j) computes block C(i,j).

So P(i,j) needs all of row i of A and all of column j of B, but only one pair at a time. Instead of copying whole rows and columns to everyone, the blocks move around: A blocks go left along their row and B blocks go up along their column. After q steps every worker has multiplied every pair it needs, and it only ever holds one A block, one B block and its C block. That's why the memory per worker stays the same no matter how many workers there are.

## Steps (same numbers as the project PDF)

| Step | What happens | In the code |
|---|---|---|
| 1-2 | split A and B into q x q blocks | `block_extract` |
| 3 | P(i,j) gets A(i,j) and B(i,j) | MPI: `MPI_Scatter`, seq/OpenMP: block arrays |
| 4-6 | align: row i of A left by i, column j of B up by j | MPI: `shift_block(a, ..., 1, -my_i)`, seq/OpenMP: done while splitting |
| 7 | C(i,j) += A * B | `block_multiply_add` |
| 8 | A one step left, B one step up | MPI: `shift_block(..., -1)`, seq/OpenMP: pointer swap |
| 9 | repeat 7-8 q times | the `step` loop |

### Why the alignment works (3 x 3)

After aligning, P(i,j) has A(i, i+j) and B(i+j, j) (mod q). Both have the same k = i+j, so their product is a real term of C(i,j). Every shift adds 1 to k for everybody, so after q steps each k from 0 to q-1 was used once.

```
A after alignment     B after alignment
A00 A01 A02           B00 B11 B22
A11 A12 A10           B10 B21 B02
A22 A20 A21           B20 B01 B12
```

## The versions

Sequential: one core loops over all (i,j) every step. A shift just changes which block each position points to, nothing is copied. `--naive` runs the normal triple loop, which is what we compare speed against.

OpenMP: the threads share memory so a shift is the same pointer swap, done by one thread in `omp single`. The q*q multiplications in a step don't depend on each other (each one writes only its own C(i,j)), so `omp for collapse(2)` runs them in parallel without locks. There are two barriers per step: after the multiply (so nobody shifts while someone is still multiplying) and after the shift (so nobody multiplies old blocks).

MPI: this is the real version where every process has its own memory.
- `MPI_Cart_create` makes a periodic q x q grid so wraparound is automatic.
- `MPI_Cart_shift` gives the neighbour to send to and receive from (dim 1 = left/right, dim 0 = up/down, negative = left/up).
- `MPI_Sendrecv_replace` sends our block and receives the new one in the same buffer, so it can't deadlock.
- Rank 0 reads the matrices, scatters the blocks and gathers C at the end.
- The program prints scatter, compute, shift and gather times. Compute and shift are the max over all ranks (`MPI_Reduce` with `MPI_MAX`).

## Any n and any number of workers

- n not divisible by q: pad with zeros to the next multiple of q. The zeros don't change the product and we cut them off at the end.
- MPI process count not a perfect square: q = floor(sqrt(p)), the extra ranks leave with `MPI_Comm_split(..., MPI_UNDEFINED, ...)`.
- OpenMP: q = ceil(sqrt(threads)) so every thread has at least one block.
- If q > n we set q = n.

## Cost

With p = q*q workers and block size m = n/q:
- each worker does q multiplications of m x m blocks = n^3/p work, so the best speed-up is p
- MPI sends about 2(q-1) blocks per matrix plus the alignment, so roughly 2n^2/sqrt(p) values per process
- memory is 3 blocks per worker = 3n^2/p (rank 0 also keeps the full matrices for input/output)

What we expect (and saw):
- small n: parallel can be slower than sequential because of thread start-up, barriers and messages
- big n: speed-up goes up towards the number of physical cores
- more workers than cores: no more gain
- on one machine MPI pays for copying messages that OpenMP doesn't need, but MPI can run on many machines

## Checking results

Random matrices only have integers 0-9, so every sum is exact in double. That's why `--verify` expects a difference of exactly 0 from the triple loop.
