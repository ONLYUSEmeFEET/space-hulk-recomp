# Build + verify entry point (also used by CI).
#   powershell -ExecutionPolicy Bypass -File tools\build.ps1 [-Clean] [-SkipManifest] [-VerifyOracle] [-VerifyAB]
param([switch]$Clean, [switch]$SkipManifest, [switch]$VerifyOracle, [switch]$VerifyAB)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo

# Pinned toolchain: MSYS2 mingw32 (i686) GCC 15.1 for the host; make from ucrt64.
$mingw32 = 'C:\msys64\mingw32\bin'
$ucrt64  = 'C:\msys64\ucrt64\bin'
if (-not (Test-Path "$mingw32\gcc.exe")) { throw "i686 GCC not found at $mingw32 (pacman -S mingw-w64-i686-gcc mingw-w64-i686-SDL2)" }
$env:PATH = "$mingw32;$ucrt64;$env:PATH"
$make = "$ucrt64\mingw32-make.exe"

if ($Clean) { & $make clean }
& $make all "CC=$mingw32\gcc.exe"
if ($LASTEXITCODE -ne 0) { throw "build failed" }

if (-not $SkipManifest) {
    if (Test-Path 'data\HULKDATA') {
        python tools\retail_manifest.py verify data\HULKDATA manifests\retail_pc_hulkdata.sha256 | Select-Object -Last 1
        if ($LASTEXITCODE -ne 0) { throw "retail manifest verification failed" }
    } else {
        Write-Host "[build] data\HULKDATA not present - skipping retail manifest verification"
    }
}
if ($VerifyOracle) {
    if (Test-Path 'data\HULKDATA') {
        powershell -ExecutionPolicy Bypass -File tools\test_p1_determinism.ps1 -ReuseExisting
        if ($LASTEXITCODE -ne 0) { throw "P1 determinism gate failed" }
    } else {
        Write-Host "[build] data\HULKDATA not present - skipping P1 determinism gate"
    }
}
if ($VerifyAB) {
    if (Test-Path 'data\HULKDATA') {
        powershell -ExecutionPolicy Bypass -File tools\test_p2_ab.ps1
        if ($LASTEXITCODE -ne 0) { throw "P2 A/B verification gate failed" }
    } else {
        Write-Host "[build] data\HULKDATA not present - skipping P2 A/B gate"
    }
}
Write-Host "[build] OK"
