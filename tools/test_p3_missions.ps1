# Phase 3 69-Mission Boot & Runtime Verification Gate:
# Launches every one of the 69 retail missions on build\x64\hulk_x64.exe (30 presented flips each,
# entering active gameplay simulation) and verifies 0 crashes and 0 timeouts.
param([int]$Flips = 30, [string]$Exe = 'build\x64\hulk_x64.exe')
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo

if (-not (Test-Path $Exe)) { throw "$Exe not found; run tools\build.ps1 first" }
if (-not (Test-Path 'data\HULKDATA\BIN\HULKW95.EXE')) { throw "data\HULKDATA not found" }

$env:HULKHOST_HEADLESS = '1'
$logDir = 'build\user\m69_gate'
New-Item -ItemType Directory -Force $logDir | Out-Null

$missions = @(
  'M1','M2','M3','M4','M5','M6',
  'ORIG1','ORIG2','ORIG3','ORIG4','ORIG5','ORIG6',
  'TUT1','TUT2','TUT3','TUT4',
  'HIST1_1','HIST1_2','HIST1_3','HIST1_4','HIST2_1','HIST2_2','HIST2_3','HIST2_4',
  'HIST3_1','HIST3_2','HIST3_3','HIST3_4','HIST4_1','HIST4_2','HIST4_3','HIST4_4',
  'CM1','CM2','CM3','CM4','CM5','GRNDHALL','CJP1','MIKE','BEN','HLR1','NICK1',
  'SFICE','BAPTISM','HUNT','MAYHEM','CHAOS','PUNISH',
  'CMP01','CMP02','CMP03','CMP04','CMP05','CMP06','CMP07','CMP08','CMP09','CMP10',
  'CMP11','CMP12','CMP13','CMP14','CMP15','CMP16','CMP17','CMP18','CMP19','CMP20'
)

$pass = 0
$fails = @()
foreach ($m in $missions) {
    $log = "$logDir\$m.log"
    $errLog = "$logDir\$m.stderr.log"
    if (Test-Path $log) { Remove-Item -Force $log }
    if (Test-Path $errLog) { Remove-Item -Force $errLog }
    $p = Start-Process -FilePath $Exe -ArgumentList `
        '--windowed','2','--mission',$m,'--deterministic','--fast','--exit-after',"$Flips",'--log',$log `
        -RedirectStandardError $errLog -NoNewWindow -PassThru
    $null = $p.Handle
    if (-not $p.WaitForExit(15000)) {
        Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
        $fails += "$m : TIMEOUT"
        continue
    }
    if ($p.ExitCode -ne 0) {
        $detail = ''
        if (Test-Path $log) {
            $hit = Select-String -Path $log -Pattern 'UNHANDLED EXCEPTION|FATAL' -ErrorAction SilentlyContinue | Select-Object -Last 1
            if ($hit) { $detail = $hit.Line -replace '^\[[^\]]*\]\[[^\]]*\]\s*','' }
        }
        if (-not $detail -and (Test-Path $errLog)) {
            $detail = (Get-Content $errLog -Raw -ErrorAction SilentlyContinue)
            if ($detail) { $detail = $detail.Trim() -replace '\r?\n',' | ' }
        }
        $fails += ("{0} : exit={1} {2}" -f $m, $p.ExitCode, $detail)
    } else {
        $pass++
    }
}

Write-Host "[p3-missions] $Exe : $pass / $($missions.Count) missions passed ($Flips flips each)"
if ($fails.Count -gt 0) {
    foreach ($f in $fails) { Write-Host "  FAIL: $f" }
    throw "69-mission gate failed ($($fails.Count) failures)"
}
Write-Host "[p3-missions] ALL 69/69 MISSIONS PASSED (0 crashes)"
