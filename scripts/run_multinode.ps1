[CmdletBinding()]
param(
    [ValidateSet('Local','Pair','Both')][string]$Mode = 'Both',
    [string]$HostFile = 'build\hosts.txt',
    [string]$Output = 'docs\multinode\results.txt',
    [string]$Launcher = "$env:ProgramFiles\Microsoft MPI\Bin\mpiexec.exe"
)
$ErrorActionPreference = 'Stop'
Push-Location (Split-Path $PSScriptRoot)
try {
    $exe = (Resolve-Path 'build\Release\cannon_mpi.exe').Path
    $mpi = (Get-Item -LiteralPath $Launcher).FullName
    $oldPath = $env:Path
    $env:Path = "$(Split-Path $mpi);$oldPath"
    if ($Mode -ne 'Local') {
        $nodes = @(Get-Content -LiteralPath $HostFile | ForEach-Object {
            ($_ -split '#',2)[0].Trim()
        } | Where-Object { $_ })
        if ($nodes.Count -ne 2 -or $nodes[0] -ne $env:COMPUTERNAME -or
            $nodes[1] -eq $nodes[0] -or $nodes[1] -notmatch '^[a-z0-9][a-z0-9-]*$') {
            throw 'Expected two distinct computer names, this PC first.'
        }
    }
    function Record([string]$line) {
        Write-Host $line
        Add-Content -LiteralPath $Output -Value $line -Encoding UTF8
    }
    function Launch([string[]]$Arguments) {
        Record "mpiexec $($Arguments -join ' ')"
        $lines = @(& $mpi @Arguments 2>&1)
        $status = $LASTEXITCODE
        foreach ($line in $lines) { Record "$line" }
        if ($status -ne 0) { throw "mpiexec failed ($status)" }
        return $lines
    }
    $helpText = & $mpi -help
    $version = $helpText[0]
    Record "=== $Mode | $(Get-Date -Format o) | $version ==="
    foreach ($kind in @('Local','Pair')) {
        if ($Mode -ne 'Both' -and $Mode -ne $kind) { continue }
        foreach ($p in 4,9) {
            if ($kind -eq 'Local') {
                $placement = @('-n', "$p")
                $expected = @{$env:COMPUTERNAME = $p}
            } else {
                $a = [int][Math]::Ceiling($p / 2.0)
                $b = $p - $a
                $placement = @('-hosts','2',$nodes[0],"$a",$nodes[1],"$b")
                $expected = @{}
                $expected[$nodes[0]] = $a
                $expected[$nodes[1]] = $b
            }
            Record "--- $kind / $p ranks ---"
            $names = @(Launch ($placement + 'hostname.exe'))
            foreach ($name in $expected.Keys) {
                if (@($names | Where-Object { $_.Trim() -eq $name }).Count -ne $expected[$name]) {
                    throw "Unexpected rank count on $name"
                }
            }
            foreach ($n in 1024,2048) {
                $lines = Launch ($placement + @($exe,'-n',"$n",'-s','42','--verify'))
                if (!($lines -match '^Verification:\s+PASSED') -or
                    !($lines -match "^Processes\s+: $p ") -or
                    !($lines -match "^Matrix size\s+: $n x $n$")) {
                    throw "Invalid result for $kind, p=$p, n=$n"
                }
            }
        }
    }
} finally {
    if ($oldPath) { $env:Path = $oldPath }
    Pop-Location
}
