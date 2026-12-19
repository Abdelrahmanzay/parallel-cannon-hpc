# Benchmark log

[results.txt](results.txt) contains two complete local trials on an Intel Core i7-9750H (12 logical processors), Windows x64, source c00bd21, MSVC 14.43 /O2, Microsoft MPI SDK 10.1.3 and the conda-forge msmpi 10.1.1 h10f94be_9 runtime. The launcher banner was added to the log header from mpiexec -help. Program output is unchanged.

All eight local checks passed. Each placement starts with a hostname probe. A Pair section and screenshot are still outstanding. Follow the [setup and comparison guide](../MULTI_NODE.md) to collect them.
