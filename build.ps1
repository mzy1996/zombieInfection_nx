# Build the Nintendo Switch build of the Zombie Infection port.
#
# The runtime layer is a pinned git submodule (runtime/), so a plain clone plus
# this script is all you need: it initialises the submodule if necessary, then
# builds through the runtime's own build script with -GameDir pointing at this
# repository's game layer.
param(
    [string]$DevkitPro = $env:DEVKITPRO,
    [switch]$Smoke,
    [switch]$Clean
)

$ErrorActionPreference = "Stop"
Push-Location $PSScriptRoot

if (-not (Test-Path "runtime/CMakeLists.nx.txt")) {
    Write-Host "[*] fetching the runtime submodule..."
    git submodule update --init --recursive
    if ($LASTEXITCODE -ne 0) { throw "could not fetch the runtime submodule" }
}

if (-not $DevkitPro) { $DevkitPro = "C:\devkitPro" }
$env:IOSRT_DEVKITPRO = $DevkitPro

$gameDir = (Resolve-Path "game/zombieinfection").Path
$script = Join-Path $PWD "runtime/tools/build_nx.ps1"
$params = @{ GameDir = $gameDir }
if ($Smoke) { $params.Smoke = $true }
if ($Clean) { $params.Clean = $true }

& $script @params
if ($LASTEXITCODE -ne 0) { throw "build failed" }

$nro = "runtime/build_nx/zombieinfection.nro"
if (-not (Test-Path $nro)) { throw "the build did not produce $nro (see the CMake output above)" }
Copy-Item $nro . -Force
Write-Host "[+] built: $(Join-Path $PWD 'zombieinfection.nro')"
Write-Host "    copy it to sdmc:/switch/zombieinfection_nx/zombieinfection.nro"

Pop-Location
