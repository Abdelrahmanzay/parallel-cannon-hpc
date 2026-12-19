# Cannon on two Windows laptops

Team 18 · Hassan Hazem · CSE421

## Measurements

One laptop completed all four checks with maximum absolute error 0. Each row shows the first trial with seed 42. Times are in seconds. The two-laptop columns await a second Windows host. [Raw output](multinode/results.txt)

| Matrix n | Ranks | Split across laptops | One total | One shifts | Two total | Two shifts |
| ---: | ---: | :---: | ---: | ---: | ---: | ---: |
| 1024 | 4 | 2 + 2 | 0.489862 | 0.024902 | pending | pending |
| 2048 | 4 | 2 + 2 | 8.205975 | 0.123532 | pending | pending |
| 1024 | 9 | 5 + 4 | 0.238743 | 0.058964 | pending | pending |
| 2048 | 9 | 5 + 4 | 6.054003 | 0.189270 | pending | pending |

In a second local trial with nine ranks at n = 2048, shifts rose from 0.189270 to 0.619859 s while total time changed from 6.054003 to 6.066083 s. Repeat both placements several times before attributing a difference to Wi-Fi.

In the first trial at n = 2048, nine local ranks cut total time by 2.15 s while spending 0.066 s longer in shifts. The smaller blocks reduced computation time enough to offset the extra communication in this run. Nine ranks use a 3 × 3 grid, so Cannon pads 1024 to 1026 and 2048 to 2049. Four ranks need no padding.

[The MPI code](../src/mpi/cannon_mpi.c) sums the time for initial alignment and each later pair of left/up shifts on each rank, then reports the largest sum. It includes waiting for neighbors. The maximum compute and shift times may come from different ranks. Total time includes scatter and gather and ends before verification.

Local ranks can exchange data through shared memory. Across Wi-Fi, blocks that cross laptops also pass through the network stack and share airtime. A single 1024 × 1024 block of doubles at n = 2048 with four ranks occupies 8 MiB. Transferring it can leave its neighbor waiting. Compare **two shifts minus one shifts** within each row. A positive change is consistent with extra communication cost. CPU speeds, rank placement and load imbalance also affect it. No Wi-Fi penalty has been measured yet.

## Prepare both laptops

Windows with MS-MPI keeps the existing Visual Studio toolchain. Use the same trusted private Wi-Fi with client isolation off, matching Windows accounts authorized on both PCs, and identical absolute checkout paths. Use a normal terminal for MPI. The commands below assume an x64 Native Tools Command Prompt for Visual Studio 2022 with PowerShell started inside it.

1. On each laptop run `hostname` and `ipconfig`. Check that each computer name resolves to its Wi-Fi address from the other PC with `Resolve-DnsName LAPTOP-B` (reverse the name on B). Use actual names throughout.
2. Install matching [Microsoft MPI runtime and SDK](https://github.com/microsoft/Microsoft-MPI#ms-mpi-downloads) on both machines and reopen the terminals. Alternatively, on both machines with Conda, run `conda create -n cannon -c conda-forge msmpi=10.1.1=h10f94be_9` then `conda activate cannon`. Keep the same runtime on both. A system msmpi.dll can take precedence over Conda. Compare `mpiexec -help` banners and `where.exe mpiexec`. Repeat the baseline whenever the runtime or build changes.
3. On each machine use a writable common path and the same revision. From the prepared PowerShell terminal run the following.

```powershell
git clone -b hassan/multi-node https://github.com/Abdelrahmanzay/parallel-cannon-hpc.git C:\HPC\cannon
cd C:\HPC\cannon
git rev-parse HEAD
New-Item -ItemType Directory -Force build\Release | Out-Null
cl /nologo /O2 /std:c11 /I"$env:MSMPI_INC" /I"$env:MSMPI_INC\x64" src\mpi\cannon_mpi.c common\matrix.c common\options.c /Fo:build\ /Fe:build\Release\cannon_mpi.exe "$env:MSMPI_LIB64\msmpi.lib"
```

4. On each laptop in administrator PowerShell, set the other laptop's actual IPv4 address and the local MPI bin path. Check the network profile with `Get-NetConnectionProfile`. Use these temporary inbound rules only on a trusted Private network. Leave the firewall enabled.

```powershell
$peer = '192.168.1.42'  # replace on each PC
$bin = 'C:\Program Files\Microsoft MPI\Bin'  # adjust for Conda
foreach ($program in "$bin\smpd.exe","$bin\mpiexec.exe",'C:\HPC\cannon\build\Release\cannon_mpi.exe') {
    $path = (Resolve-Path $program).Path
    New-NetFirewallRule -DisplayName "Cannon18 $(Split-Path $path -Leaf)" -Group Cannon18 -Direction Inbound -Action Allow -Profile Private -RemoteAddress $peer -Protocol TCP -Program $path
}
```

5. On both machines run `smpd -d` in a separate prepared terminal and leave it open. Use only one process manager per machine. If its port is occupied, check for an existing MPI service. On A, in the build terminal, copy the example and edit it to contain the two actual Windows names, A first.

```powershell
Copy-Item hostfile.example build\hosts.txt
notepad build\hosts.txt
mpiexec -hosts 2 LAPTOP-A 1 LAPTOP-B 1 hostname.exe
```

Proceed only when both names appear. For a timeout check name resolution, Wi-Fi isolation, the peer addresses, firewall profile and both smpd consoles. For access denied check that both sessions use authorized accounts with matching credentials. Keep passwords out of scripts.

## Run and collect evidence

On A run the following from the repository root. The script appends results. Use a fresh output file for a separate trial.

```powershell
$mpi = (Get-Command mpiexec.exe).Source
.\scripts\run_multinode.ps1 -Mode Both -Launcher $mpi
```

Use `-Mode Local` for the baseline alone or `-Mode Pair` to append just the two-laptop trial. The runner checks hostname counts for each placement with the same launch options used for Cannon. It stops on a failed check. The two placements expand to the following commands at n = 1024, then also run at 2048.

```powershell
mpiexec -hosts 2 LAPTOP-A 2 LAPTOP-B 2 C:\HPC\cannon\build\Release\cannon_mpi.exe -n 1024 -s 42 --verify
mpiexec -hosts 2 LAPTOP-A 5 LAPTOP-B 4 C:\HPC\cannon\build\Release\cannon_mpi.exe -n 1024 -s 42 --verify
```

Capture the terminal with both hostnames, rank counts, verification and timing visible. Update the table from the matching runs. Stop both debug consoles with Ctrl+C. Remove the temporary rules on each PC with `Get-NetFirewallRule -Group Cannon18 | Remove-NetFirewallRule` in administrator PowerShell.
