# Phase 1 Determinism Gate:
# Records deterministic oracle traces (.shrec) across multiple missions (TUT1, TUT3, CMP01)
# and replays each trace twice in separate processes, requiring 0 mismatches on both
# simulation globals (sim_hash) and the 320x240 front buffer + palette (fb_hash).
param([int]$Frames = 500, [switch]$ReuseExisting)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo

if (-not (Test-Path 'build\hulkhost.exe')) { throw "build\hulkhost.exe not found; run tools\build.ps1 first" }
if (-not (Test-Path 'data\HULKDATA\BIN\HULKW95.EXE')) { throw "data\HULKDATA not found" }

$env:HULKHOST_HEADLESS = '1'
$dir = 'tests\replays'
New-Item -ItemType Directory -Force $dir | Out-Null

$missions = @('TUT1', 'TUT3', 'CMP01')
foreach ($m in $missions) {
    $rec = "$dir\$($m.ToLower())_${Frames}.shrec"
    if (-not $ReuseExisting -or -not (Test-Path $rec)) {
        $p = Start-Process -FilePath build\hulkhost.exe -ArgumentList `
            '--windowed','2','--mission',$m,'--fast','--max-frames',"$Frames",`
            '--script','tests\scripts\oracle_action.txt','--record',$rec -PassThru
        if (-not $p.WaitForExit(30000)) {
            Get-Process hulkhost -ErrorAction SilentlyContinue | Stop-Process -Force
            throw "TIMEOUT recording $m"
        }
        if ($p.ExitCode -ne 0) { throw "RECORD failed for $m (exit $($p.ExitCode))" }
    }
    python tools\inspect_shrec.py $rec
    if ($LASTEXITCODE -ne 0) { throw "inspect_shrec failed for $rec" }

    for ($r = 1; $r -le 2; $r++) {
        $p = Start-Process -FilePath build\hulkhost.exe -ArgumentList `
            '--windowed','2','--fast','--replay',$rec -PassThru
        if (-not $p.WaitForExit(30000)) {
            Get-Process hulkhost -ErrorAction SilentlyContinue | Stop-Process -Force
            throw "TIMEOUT replaying $m run #$r"
        }
        $line = (Get-Content build\user\hulkhost.log | Select-String 'REPLAY VERIFY' | Select-Object -Last 1).Line
        Write-Host "  [run #$r] $line"
        if ($p.ExitCode -ne 0) { throw "REPLAY FAILED for $m run #$r (exit $($p.ExitCode))" }
    }
}
Write-Host "[p1-gate] ALL DETERMINISM REPLAYS PASSED (0 mismatches)"
