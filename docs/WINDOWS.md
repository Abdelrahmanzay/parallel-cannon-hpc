# Building and running on Windows

Tested on Windows 11 with Visual Studio 2022 Build Tools (MSVC 19.44),
CMake and MS-MPI 10.1. All three programs build with CMake and
`scripts\run_tests.ps1` passes all 195 checks (the same checks as
`scripts/run_tests.sh` on Linux).

## 1. What to install

| Tool | Why | Install command (PowerShell) |
|---|---|---|
| Visual Studio 2022 (or just the Build Tools) with the **Desktop development with C++** workload | C compiler (MSVC), OpenMP runtime | `winget install --id Microsoft.VisualStudio.2022.BuildTools -e --override "--quiet --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"` |
| CMake 3.12 or newer | generates the Visual Studio project | `winget install --id Kitware.CMake -e` |
| MS-MPI runtime (`msmpisetup.exe`) | `mpiexec` and `msmpi.dll`, needed to **run** the MPI program | `winget install --id Microsoft.msmpi -e` |
| MS-MPI SDK (`msmpisdk.msi`) | `mpi.h` and `msmpi.lib`, needed to **build** the MPI program | `winget install --id Microsoft.msmpisdk -e` |

The MS-MPI installers can also be downloaded from
<https://learn.microsoft.com/message-passing-interface/microsoft-mpi> (install both files).

The MS-MPI installers set the system environment variables `MSMPI_INC`,
`MSMPI_LIB64` and `MSMPI_BIN`, and add `MSMPI_BIN` to `PATH`. **Open a new
terminal after installing** so it sees them; CMake uses them to find MPI.
Check with:

```powershell
$env:MSMPI_INC; $env:MSMPI_LIB64; $env:MSMPI_BIN
Get-Command mpiexec
```

If a terminal that was already open does not have them, load them from the
system settings:

```powershell
foreach ($v in "MSMPI_INC","MSMPI_LIB64","MSMPI_BIN") {
    Set-Item "env:$v" ([Environment]::GetEnvironmentVariable($v, "Machine"))
}
$env:Path = "$env:MSMPI_BIN;$env:Path"
```

## 2. Build

From the repository folder, in a normal PowerShell (no Developer Prompt
needed; CMake finds Visual Studio by itself):

```powershell
cmake -S . -B build
cmake --build build --config Release
```

The configure step should print `Found OpenMP_C` and `Found MPI_C`. The
programs end up in `build\Release\`:

```
build\Release\cannon_seq.exe
build\Release\cannon_omp.exe
build\Release\cannon_mpi.exe
build\Release\matgen.exe
```

Two kinds of warnings are expected and harmless:

* `D9025: overriding '/openmp' with '/openmp:llvm'` - CMake adds `/openmp`
  and our `CMakeLists.txt` switches it to the LLVM OpenMP runtime (see below).
* `C4996: 'fscanf': This function or variable may be unsafe` - MSVC prefers
  its own `fscanf_s`; the standard `fscanf` is used on purpose so the code is
  the same on Linux.

## 3. Run

Same options as on Linux (see the README). Examples:

```powershell
# Sequential: naive triple loop and sequential Cannon on a 4x4 block grid
build\Release\cannon_seq.exe -n 1024 --naive
build\Release\cannon_seq.exe -n 1024 -q 4

# OpenMP with 4 threads (2x2 block grid chosen automatically)
build\Release\cannon_omp.exe -n 1024 -t 4
# or: $env:OMP_NUM_THREADS = 4; build\Release\cannon_omp.exe -n 1024

# MPI with 9 processes (3x3 process grid)
mpiexec -n 9 build\Release\cannon_mpi.exe -n 1024

# Small run that prints the matrices and checks the result
mpiexec -n 4 build\Release\cannon_mpi.exe -n 6 --print --verify

# Matrices from files (the sample 6x6 files in data\, or make new ones)
build\Release\matgen.exe 500 A.txt 1
build\Release\matgen.exe 500 B.txt 2
mpiexec -n 4 build\Release\cannon_mpi.exe -a A.txt -b B.txt -o C.txt --verify
build\Release\cannon_omp.exe -a data\A_6.txt -b data\B_6.txt -t 4 --print
```

MS-MPI uses `mpiexec -n P` (OpenMPI's `-np` also works). It runs more
processes than cores without any extra flag, so OpenMPI's `--oversubscribe`
is not needed.

## 4. Tests

```powershell
powershell -ExecutionPolicy Bypass -File scripts\run_tests.ps1
```

This is a port of `scripts/run_tests.sh` with the same sizes
(1 2 3 5 7 16 31 64 100 129), the same block grids (q = 1..5), thread counts
(1 2 3 4 6 9 16), process counts (`mpiexec -n` 1 2 4 5 9 16) and the same
file-input checks (text and binary files, and all three versions must write
byte-identical result files). It ends with:

```
Passed: 195  Failed: 0
```

It looks for the programs in `build\Release` (or `build`) and for `mpiexec`
on `PATH` or in `MSMPI_BIN`. Use `-BinDir` / `-MpiExec` to point elsewhere.

## 5. Problems hit and how they were fixed

### OpenMP: `collapse(2)` does not compile with MSVC

The first build of `cannon_omp` failed:

```
cannon_omp.c(61): error C3015: initialization in OpenMP 'for' statement has improper form
cannon_omp.c(60): error C3929: 'collapse(2)' specified but found only 1 loops following '#pragma omp for'
```

Two separate MSVC limits are involved:

1. MSVC's default `/openmp` only implements OpenMP 2.0, which has no
   `collapse` clause at all (it is silently ignored with warning C4849).
   `CMakeLists.txt` already handles this by adding `/openmp:llvm` for MSVC,
   which uses the newer LLVM OpenMP runtime (`libomp140.x86_64.dll`,
   installed with the Visual C++ runtime) and supports `collapse`.
2. Even with `/openmp:llvm`, MSVC's **C** compiler does not accept a loop
   variable declared inside the `for` statement (`for (int i = 0; ...)`)
   in an OpenMP loop. It rejects the outer loop, and then cannot find the
   two loops that `collapse(2)` asks for. (The same code compiles as C++,
   and GCC accepts it, which is why it was not noticed on Linux.)

Fix (in `src/openmp/cannon_omp.c`): declare `int i, j;` once at the start of
the `#pragma omp parallel` block and write the loops as
`for (i = 0; i < q; i++)`. Because the variables are declared *inside* the
parallel region every thread has its own copy, and OpenMP makes the loop
variables of a `for` construct private anyway, so the behaviour is unchanged.
This is the classic OpenMP loop form, so GCC and Clang still build it the
same way on Linux.

### MPI not found

CMake finds MS-MPI through the `MSMPI_INC` / `MSMPI_LIB64` environment
variables. A terminal opened before the SDK was installed does not have
them, so `find_package(MPI)` fails and `cannon_mpi` is skipped with a
warning. Open a new terminal (or load the variables as shown in section 1)
and delete the `build` folder before configuring again, because CMake
caches the failed search.

### Nothing else needed changing

The rest of the code was already portable: the argument parser does not use
`getopt`, timing uses `QueryPerformanceCounter` on Windows, the random
matrices come from our own generator (same numbers on every OS), and there
are no variable-length arrays.
