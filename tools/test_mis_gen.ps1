# Automated Space Hulk Mission Generator Audit Suite
# Usage:
#   powershell -ExecutionPolicy Bypass -File tools\test_mis_gen.ps1 [-DumpDir <path>] [-Seed <hex_or_int>]
param([string]$DumpDir = "", [string]$Seed = "")
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo

$ucrt64 = 'C:\msys64\ucrt64\bin'
if (-not (Test-Path "$ucrt64\gcc.exe")) {
    throw "x64 GCC not found at $ucrt64"
}
$env:PATH = "$ucrt64;$env:PATH"

New-Item -ItemType Directory -Force -Path "build\tests" | Out-Null
$exe = "build\tests\test_mis_gen.exe"

& gcc -std=c11 -O2 -Wall -Wextra -Werror=implicit-function-declaration -static-libgcc -Isrc `
    tests\test_mis_gen.c `
    src\mission\mis_format.c `
    src\mission\mis_autowall.c `
    src\mission\mis_validate.c `
    src\mission\mis_gen.c `
    -o $exe
if ($LASTEXITCODE -ne 0) { throw "test_mis_gen build failed" }

$runArgs = @()
if ($DumpDir -ne "") {
    New-Item -ItemType Directory -Force -Path $DumpDir | Out-Null
    $runArgs += "--dump-dir"
    $runArgs += $DumpDir
}
if ($Seed -ne "") {
    $runArgs += "--seed"
    $runArgs += $Seed
}
& $exe @runArgs
if ($LASTEXITCODE -ne 0) { throw "test_mis_gen FAILED" }
Write-Host "[test_mis_gen] ALL CHECKS PASSED"
