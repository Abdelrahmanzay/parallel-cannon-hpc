# Timings: cannon_mpi vs cannon_mpi_overlap (Windows + MS-MPI).
# Run from the main repo folder, on branch mariam/mpi-overlap:
#     powershell -ExecutionPolicy Bypass -File scripts\run_overlap_timings.ps1
# Send back overlap_results.txt.
param([int]$Runs = 10, [int[]]$Sizes = @(1024, 1536, 2048))
function Stop-Run([string]$Why) { Write-Host "STOPPED: $Why"; exit 1 }

if (-not (Test-Path "src/mpi/cannon_mpi_overlap.c")) { Stop-Run "run this inside the repo folder, on branch mariam/mpi-overlap" }
foreach ($t in "cmake", "mpiexec") {
    if (-not (Get-Command $t -ErrorAction SilentlyContinue)) { Stop-Run "$t is not installed (see docs\WINDOWS.md), or open a new terminal" }
}
cmake -S . -B build
if ($LASTEXITCODE -ne 0) { Stop-Run "cmake configure failed" }
cmake --build build --config Release
if ($LASTEXITCODE -ne 0) { Stop-Run "the build failed" }

$exe = @{}
foreach ($v in "cannon_mpi", "cannon_mpi_overlap") {
    $found = @("build/Release/$v.exe", "build/$v.exe", "build/$v") | Where-Object { Test-Path $_ } | Select-Object -First 1
    if (-not $found) { Stop-Run "$v was not built" }
    $exe[$v] = (Resolve-Path $found).Path
}

$out = Join-Path (Get-Location).Path "overlap_results.txt"
$lines = @("# system: Windows")
if (Get-Command Get-CimInstance -ErrorAction SilentlyContinue) {
    $cpu = @(Get-CimInstance Win32_Processor)
    $cores = ($cpu | Measure-Object -Property NumberOfCores -Sum).Sum
    $lines += "# cpu: $($cpu[0].Name)"
    $lines += "# physical cores: $cores"
}
$lines += "# mpi: MS-MPI"
$lines += "# run,version,n,processes,q,total_s,compute_s,shifts_s"
Set-Content -Path $out -Value $lines -Encoding ASCII

for ($r = 1; $r -le $Runs; $r++) {
    Write-Host "run $r of $Runs"
    $order = "cannon_mpi", "cannon_mpi_overlap"
    if ($r % 2 -eq 0) { $order = "cannon_mpi_overlap", "cannon_mpi" }
    foreach ($n in $Sizes) { foreach ($p in 4, 9) { foreach ($v in $order) {
        $text = & mpiexec -n $p $exe[$v] -n $n --csv
        $row = @($text | Where-Object { $_ -like "CSV,*" })
        if ($LASTEXITCODE -ne 0 -or $row.Count -ne 1) { Stop-Run "$v with n=$n, $p processes failed" }
        Add-Content -Path $out -Value "$r,$($row[0].Trim().Substring(4))" -Encoding ASCII
    } } }
}
Add-Content -Path $out -Value "# finished" -Encoding ASCII
Write-Host "DONE. Send back this file: $out"
