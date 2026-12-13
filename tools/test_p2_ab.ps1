# Phase 2/3 Replay & A/B Verification Gate:
# Runs every .shrec replay under:
#   1) hulkhost.exe --ab-verify (per-call snapshot/compare against original HULKW95.EXE)
#   2) hulk_standalone.exe (i686 standalone, zero guest .text)
#   3) hulk_x64.exe (native 64-bit PE32+, zero guest .text)
# Separately reports actual A/B-compared functions (pure=0/1) vs replay-only (pure=2).
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo

if (-not (Test-Path 'build\hulkhost.exe'))        { throw "build\hulkhost.exe not found; run tools\build.ps1 first" }
if (-not (Test-Path 'build\hulk_standalone.exe')) { throw "build\hulk_standalone.exe not found; run tools\build.ps1 first" }
if (-not (Test-Path 'build\x64\hulk_x64.exe'))          { throw "build\x64\hulk_x64.exe not found; run tools\build.ps1 first" }
if (-not (Test-Path 'build\x64\hulk_enhanced_x64.exe')) { throw "build\x64\hulk_enhanced_x64.exe not found; run tools\build.ps1 first" }
if (-not (Test-Path 'data\HULKDATA\BIN\HULKW95.EXE')) { throw "data\HULKDATA not found" }

$env:HULKHOST_HEADLESS = '1'
$replays = Get-ChildItem tests\replays\*.shrec | Sort-Object Name
if ($replays.Count -eq 0) { throw "no .shrec files in tests\replays" }

$abTotals = @{}
$replayOnlyTotals = @{}
$abLogs = @()

foreach ($r in $replays) {
    $abLog = "build\user\ab_$($r.BaseName).log"
    $t0 = Get-Date
    $p = Start-Process -FilePath build\hulkhost.exe -ArgumentList `
        '--windowed','2','--fast','--ab-verify','--replay',$r.FullName,'--log',$abLog -PassThru
    if (-not $p.WaitForExit(180000)) {
        Get-Process hulkhost -ErrorAction SilentlyContinue | Stop-Process -Force
        throw "TIMEOUT in A/B verify on $($r.Name)"
    }
    $dt = [math]::Round(((Get-Date) - $t0).TotalSeconds, 2)
    $lines = Get-Content $abLog | Select-String 'ab_verify:|REPLAY VERIFY|FATAL|UNHANDLED'
    Write-Host "=== $($r.Name) [hulkhost --ab-verify] (${dt}s, exit=$($p.ExitCode)) ==="
    foreach ($l in $lines) {
        if ($l.Line -match 'ab_verify: PASS (0x[0-9A-F]+)\s+(\S+)\s+calls=(\d+)') {
            $k = "$($Matches[1]) $($Matches[2])"
            $abTotals[$k] = [int64]($abTotals[$k]) + [int64]$Matches[3]
        } elseif ($l.Line -match 'ab_verify: REPLAY_ONLY (0x[0-9A-F]+)\s+(\S+)\s+calls=(\d+)') {
            $k = "$($Matches[1]) $($Matches[2])"
            $replayOnlyTotals[$k] = [int64]($replayOnlyTotals[$k]) + [int64]$Matches[3]
        }
        if ($l.Line -match 'SUMMARY|REPLAY VERIFY|FATAL|UNHANDLED') { Write-Host "  $($l.Line)" }
    }
    if ($p.ExitCode -ne 0) { throw "A/B VERIFY FAILED on $($r.Name)" }
    $abLogs += $abLog

    foreach ($bin in @(@{n='standalone'; exe='build\hulk_standalone.exe';          log="build\user\stnd_$($r.BaseName).log";        extra=@()},
                       @{n='x64';        exe='build\x64\hulk_x64.exe';             log="build\x64\user\x64_$($r.BaseName).log";     extra=@()},
                       @{n='enh-auth';   exe='build\x64\hulk_enhanced_x64.exe';    log="build\x64\user\enh_$($r.BaseName).log";     extra=@('--authentic')})) {
        $argList = @('--windowed','2','--fast') + $bin.extra + @('--replay',$r.FullName,'--log',$bin.log)
        $p2 = Start-Process -FilePath $bin.exe -ArgumentList $argList -PassThru
        if (-not $p2.WaitForExit(180000)) {
            Stop-Process -Id $p2.Id -Force -ErrorAction SilentlyContinue
            throw "TIMEOUT in $($bin.n) replay on $($r.Name)"
        }
        $v = (Select-String -Path $bin.log -Pattern 'REPLAY VERIFY|FATAL|UNHANDLED' | Select-Object -Last 1).Line
        Write-Host ("  [{0,-10}] exit={1} {2}" -f $bin.n, $p2.ExitCode, ($v -replace '^\[[^\]]*\]\[[^\]]*\]\s*',''))
        if ($p2.ExitCode -ne 0) { throw "$($bin.n) REPLAY FAILED on $($r.Name)" }
    }
}

$abHit = ($abTotals.GetEnumerator() | Where-Object { $_.Value -gt 0 } | Measure-Object).Count
$roHit = ($replayOnlyTotals.GetEnumerator() | Where-Object { $_.Value -gt 0 } | Measure-Object).Count
Write-Host "=== Aggregate across $($replays.Count) replays: $abHit A/B-compared functions hit, $roHit pure=2 replay-only functions hit ==="
python tools\gen_status.py --ab-logs $abLogs
if ($LASTEXITCODE -ne 0) { throw "gen_status.py failed" }
Write-Host "[p2-ab] ALL HOSTED A/B, STANDALONE i686, AND NATIVE x64 REPLAYS PASSED (0 mismatches)"
