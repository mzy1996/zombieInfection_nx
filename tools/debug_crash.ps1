# Run the port under WinDbg's console debugger (cdb) and print the call stack when
# it faults.  cdb lives inside the WinDbg store package, so it is not on PATH.
#
#   tools\debug_crash.ps1              # the real cutscene crash
#   tools\debug_crash.ps1 -SelfTest    # guaranteed crash (verifies the setup)
param(
    [switch]$SelfTest,
    [string]$Exe = "build_host_dev\zombie.exe",
    [string]$DataDir = "work\hostdata_dbg"
)
$ErrorActionPreference = "Stop"

$cdb = $null
foreach ($p in @(
    "C:\Program Files\WindowsApps\Microsoft.WinDbg_1.2612.1001.0_x64__8wekyb3d8bbwe\amd64\cdb.exe",
    "C:\Program Files (x86)\Windows Kits\10\Debuggers\x64\cdb.exe",
    "C:\Program Files\Windows Kits\10\Debuggers\x64\cdb.exe"
)) {
    if (Test-Path $p) { $cdb = $p; break }
}
if (-not $cdb) { throw "cdb.exe not found (install the WinDbg package or the Windows SDK debuggers)" }

New-Item -ItemType Directory -Force -Path $DataDir | Out-Null
$env:ZI_DATA = $DataDir
$env:ZI_QUICK_START = "1"
$env:ZI_MOVIE_VIDEO = "1"
$env:ZI_CUTSCENE_DIR = "work/frames_cut"
if ($SelfTest) { $env:ZI_TEST_CRASH = "1" } else { Remove-Item Env:\ZI_TEST_CRASH -ErrorAction SilentlyContinue }

Write-Host "[dbg] cdb   = $cdb"
Write-Host "[dbg] exe   = $Exe"
Write-Host "[dbg] data  = $DataDir"
Write-Host "[dbg] selftest = $($SelfTest.IsPresent)"
Write-Host "[dbg] running; the stack is printed when the process faults..."
Write-Host ""

$log = Join-Path $DataDir "cdb_out.txt"
Remove-Item $log -ErrorAction SilentlyContinue
& $cdb -g -G -c "sxe av; g; kb; .lastevent; q" -- $Exe *> $log
$code = $LASTEXITCODE
Write-Host ""
Write-Host "[dbg] cdb exit code: $code"
if (Test-Path $log) {
    Write-Host "[dbg] ---- cdb output ----"
    Get-Content $log | ForEach-Object { Write-Host $_ }
    Write-Host "[dbg] full log: $log"
} else {
    Write-Host "[dbg] cdb produced no output (it may be blocked by policy; try running this script from an elevated PowerShell outside any sandbox)"
}
