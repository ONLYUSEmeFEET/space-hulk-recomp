# Phase 2 A/B Verification Gate:
# Runs every .shrec replay under --ab-verify (per-call snapshot/compare against the original
# HULKW95.EXE) and verifies 0 mismatches on both A/B calls and per-frame sim/fb hashes.
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo

if (-not (Test-Path 'build\hulkhost.exe')) { throw "build\hulkhost.exe not found; run tools\build.ps1 first" }
if (-not (Test-Path 'data\HULKDATA\BIN\HULKW95.EXE')) { throw "data\HULKDATA not found" }

$env:HULKHOST_HEADLESS = '1'
$replays = Get-ChildItem tests\replays\*.shrec | Sort-Object Name
if ($replays.Count -eq 0) { throw "no .shrec files in tests\replays" }

$totals = @{}
foreach ($r in $replays) {
    $t0 = Get-Date
    $p = Start-Process -FilePath build\hulkhost.exe -ArgumentList `
        '--windowed','2','--fast','--ab-verify','--replay',$r.FullName -PassThru
    if (-not $p.WaitForExit(60000)) {
        Get-Process hulkhost -ErrorAction SilentlyContinue | Stop-Process -Force
        throw "TIMEOUT in A/B verify on $($r.Name)"
    }
    $dt = [math]::Round(((Get-Date) - $t0).TotalSeconds, 2)
    $lines = Get-Content build\user\hulkhost.log | Select-String 'ab_verify:|REPLAY VERIFY|FATAL'
    Write-Host "=== $($r.Name) (${dt}s, exit=$($p.ExitCode)) ==="
    foreach ($l in $lines) {
        if ($l.Line -match 'ab_verify: PASS (0x[0-9A-F]+)\s+(\S+)\s+calls=(\d+)') {
            $k = "$($Matches[1]) $($Matches[2])"
            $totals[$k] = [int64]($totals[$k]) + [int64]$Matches[3]
        }
        if ($l.Line -match 'SUMMARY|REPLAY VERIFY|FATAL') { Write-Host "  $($l.Line)" }
    }
    if ($p.ExitCode -ne 0) { throw "A/B VERIFY FAILED on $($r.Name)" }
}

Write-Host "=== Aggregate A/B coverage across $($replays.Count) replays ==="
foreach ($k in ($totals.Keys | Sort-Object)) {
    Write-Host ("  {0,-44} total_calls={1}" -f $k, $totals[$k])
}
Write-Host "[p2-ab] ALL A/B VERIFICATIONS PASSED (0 mismatches)"
