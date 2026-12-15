# Correctness tests for all three versions (Windows / PowerShell port of
# scripts/run_tests.sh).
# Every run multiplies with Cannon and checks the result against the plain
# triple loop (--verify). Sizes include odd values that are NOT divisible by
# the grid size, to exercise the padding, and process/thread counts that are
# not perfect squares.
#
#   cmake -S . -B build
#   cmake --build build --config Release
#   powershell -ExecutionPolicy Bypass -File scripts\run_tests.ps1
#
# Optional parameters:
#   -BinDir  folder with the .exe files   (default: build\Release, else build)
#   -MpiExec mpiexec to use               (default: mpiexec from PATH or MSMPI_BIN)
param(
    [string]$BinDir = "",
    [string]$MpiExec = ""
)

$ErrorActionPreference = "Continue"
Set-Location (Join-Path $PSScriptRoot "..")

if (-not $BinDir) {
    if (Test-Path "build\Release\cannon_seq.exe") { $BinDir = "build\Release" }
    else { $BinDir = "build" }
}
$BinDir = (Resolve-Path $BinDir).Path
$seq    = Join-Path $BinDir "cannon_seq.exe"
$omp    = Join-Path $BinDir "cannon_omp.exe"
$mpi    = Join-Path $BinDir "cannon_mpi.exe"
$matgen = Join-Path $BinDir "matgen.exe"
foreach ($exe in @($seq, $omp, $mpi, $matgen)) {
    if (-not (Test-Path $exe)) { Write-Host "Missing $exe - build the project first."; exit 1 }
}

if (-not $MpiExec) {
    $cmd = Get-Command mpiexec -ErrorAction SilentlyContinue
    if ($cmd) { $MpiExec = $cmd.Source }
    else {
        $msmpiBin = [Environment]::GetEnvironmentVariable("MSMPI_BIN", "Machine")
        if (-not $msmpiBin) { $msmpiBin = $env:MSMPI_BIN }
        if ($msmpiBin) { $MpiExec = Join-Path $msmpiBin "mpiexec.exe" }
    }
}
if (-not $MpiExec -or -not (Test-Path $MpiExec)) {
    Write-Host "mpiexec not found - install the MS-MPI runtime (msmpisetup.exe)."; exit 1
}

$script:pass = 0
$script:fail = 0
function Test-Run {
    param([string]$Label, [string]$Exe, [string[]]$Arguments)
    $out = & $Exe @Arguments 2>&1 | Out-String
    if ($LASTEXITCODE -eq 0 -and $out -match "PASSED") {
        $script:pass++
    } else {
        $script:fail++
        Write-Host "FAIL: $Label"
        ($out.TrimEnd() -split "`r?`n" | Select-Object -Last 5) | ForEach-Object { Write-Host $_ }
    }
}

$sizes = 1, 2, 3, 5, 7, 16, 31, 64, 100, 129

Write-Host "== Sequential =="
foreach ($n in $sizes) {
    Test-Run "seq naive n=$n" $seq @("-n", "$n", "--naive", "--verify")
    foreach ($q in 1, 2, 3, 4, 5) {
        Test-Run "seq n=$n q=$q" $seq @("-n", "$n", "-q", "$q", "--verify")
    }
}

Write-Host "== OpenMP =="
foreach ($n in $sizes) {
    foreach ($t in 1, 2, 3, 4, 6, 9, 16) {
        Test-Run "omp n=$n t=$t" $omp @("-n", "$n", "-t", "$t", "--verify")
    }
}

Write-Host "== MPI =="
foreach ($n in $sizes) {
    foreach ($p in 1, 2, 4, 5, 9, 16) {
        Test-Run "mpi n=$n p=$p" $MpiExec @("-n", "$p", $mpi, "-n", "$n", "--verify")
    }
}

Write-Host "== File input / output (all versions must write identical C) =="
$tmp = Join-Path ([System.IO.Path]::GetTempPath()) ("cannon_tests_" + [System.Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $tmp | Out-Null
$A = Join-Path $tmp "A.txt"; $B = Join-Path $tmp "B.txt"
& $matgen 37 $A 7 | Out-Null
& $matgen 37 $B 8 | Out-Null
$cSeq = Join-Path $tmp "C_seq.txt"; $cOmp = Join-Path $tmp "C_omp.txt"; $cMpi = Join-Path $tmp "C_mpi.txt"
Test-Run "seq files" $seq @("-a", $A, "-b", $B, "-q", "3", "-o", $cSeq, "--verify")
Test-Run "omp files" $omp @("-a", $A, "-b", $B, "-t", "4", "-o", $cOmp, "--verify")
Test-Run "mpi files" $MpiExec @("-n", "4", $mpi, "-a", $A, "-b", $B, "-o", $cMpi, "--verify")
$same = $false
if ((Test-Path $cSeq) -and (Test-Path $cOmp) -and (Test-Path $cMpi)) {
    $h = @($cSeq, $cOmp, $cMpi) | ForEach-Object { (Get-FileHash $_ -Algorithm SHA256).Hash }
    $same = ($h[0] -eq $h[1]) -and ($h[0] -eq $h[2])
}
if ($same) { $script:pass++ } else { $script:fail++; Write-Host "FAIL: output files differ between versions" }
$Abin = Join-Path $tmp "A.bin"; $Bbin = Join-Path $tmp "B.bin"
& $matgen 64 $Abin 3 | Out-Null
& $matgen 64 $Bbin 4 | Out-Null
Test-Run "binary files" $MpiExec @("-n", "4", $mpi, "-a", $Abin, "-b", $Bbin, "--verify")
Remove-Item -Recurse -Force $tmp

Write-Host ""
Write-Host "Passed: $($script:pass)  Failed: $($script:fail)"
if ($script:fail -eq 0) { exit 0 } else { exit 1 }
