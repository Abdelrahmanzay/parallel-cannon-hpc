# CMake build - works on Linux and on Windows (Visual Studio + MS-MPI).
#
#   cmake -S . -B build
#   cmake --build build --config Release
#
# The executables end up in build/ (or build/Release/ with Visual Studio).
cmake_minimum_required(VERSION 3.12)
project(ParallelCannon C)

set(CMAKE_C_STANDARD 11)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(cannon_common STATIC common/matrix.c common/options.c)
target_include_directories(cannon_common PUBLIC common)
if(NOT MSVC)
  target_link_libraries(cannon_common PUBLIC m)
endif()

# Sequential
add_executable(cannon_seq src/sequential/cannon_seq.c)
target_link_libraries(cannon_seq PRIVATE cannon_common)

# Matrix file generator
add_executable(matgen tools/matgen.c)
target_link_libraries(matgen PRIVATE cannon_common)

# OpenMP
find_package(OpenMP)
if(OpenMP_C_FOUND)
  add_executable(cannon_omp src/openmp/cannon_omp.c)
  target_link_libraries(cannon_omp PRIVATE cannon_common OpenMP::OpenMP_C)
  if(MSVC)
    # MSVC's default OpenMP 2.0 has no collapse(); the LLVM runtime does.
    target_compile_options(cannon_omp PRIVATE -openmp:llvm)
  endif()
else()
  message(WARNING "OpenMP not found - cannon_omp will not be built")
endif()

# MPI
find_package(MPI COMPONENTS C)
if(MPI_C_FOUND)
  add_executable(cannon_mpi src/mpi/cannon_mpi.c)
  target_link_libraries(cannon_mpi PRIVATE cannon_common MPI::MPI_C)
  add_executable(cannon_mpi_overlap src/mpi/cannon_mpi_overlap.c)
  target_link_libraries(cannon_mpi_overlap PRIVATE cannon_common MPI::MPI_C)
else()
  message(WARNING "MPI not found - the MPI versions will not be built (install MS-MPI SDK on Windows)")
endif()
