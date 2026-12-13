# Phase 3 Vanilla Multiplayer Verification Gate:
# Runs automated 2-instance loopback multiplayer tests on Windows:
#   - Coop        : hulk_x64 Host <-> hulk_x64 Client on Sacrifice (SFICE)
#   - Deathmatch  : hulk_x64 Host <-> hulk_x64 Client on Hunt (HUNT)
#   - Difficulty  : --difficulty hard (255) propagation from Host -> Client on SFICE
#   - Disconnect  : Mid-mission Client kill -> Host heartbeat timeout & DPMSG_DELETEPLAYER retirement
#   - CrossBinary : hulk_x64 Host <-> unmodified 1996 HULKW95.EXE (hulkhost.exe --no-reimpl) Client
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File tools\test_p3_multiplayer.ps1 [-TestMode All|Coop|Deathmatch|Difficulty|Disconnect|CrossBinary]
param([ValidateSet('All','Coop','Deathmatch','Difficulty','Disconnect','CrossBinary')][string]$TestMode = 'All')
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo

if (-not (Test-Path 'build\x64\hulk_x64.exe')) { throw "build\x64\hulk_x64.exe not found; run tools\build.ps1 first" }
if (-not (Test-Path 'build\hulkhost.exe'))     { throw "build\hulkhost.exe not found; run tools\build.ps1 first" }
if (-not (Test-Path 'data\HULKDATA\BIN\HULKW95.EXE')) { throw "data\HULKDATA not found" }

$env:HULKHOST_HEADLESS = '1'
$logDir = 'build\user\mp_gate'
New-Item -ItemType Directory -Force $logDir | Out-Null

function Stop-Leftover {
    Get-Process hulk_x64,hulkhost -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
    Start-Sleep -Milliseconds 300
}

function Assert-LogPattern($path, $pattern, $desc) {
    if (-not (Select-String -Path $path -Pattern $pattern -Quiet)) {
        throw "ASSERT FAILED ($desc): pattern '$pattern' not found in $path"
    }
}

function Assert-LogAbsent($path, $pattern, $desc) {
    $hit = Select-String -Path $path -Pattern $pattern -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($hit) {
        throw "ASSERT FAILED ($desc): unexpected '$($hit.Line)' in $path"
    }
}

function Run-PairTest($name, $hostExe, $hostExtra, $clientExe, $clientExtra, $hostScript, $clientScript, $port, $expectMission, $expectDiff) {
    Stop-Leftover
    $hlog = "$logDir\${name}_host.log"
    $clog = "$logDir\${name}_client.log"
    if (Test-Path $hlog) { Remove-Item -Force $hlog }
    if (Test-Path $clog) { Remove-Item -Force $clog }

    $hArgs = @('--windowed','2','--netplay','--port',"$port",'--name','Host1','--script',$hostScript,'--log',$hlog) + $hostExtra
    $cArgs = @('--windowed','2','--netplay','--port',"$port",'--connect','127.0.0.1','--name','Client2','--script',$clientScript,'--log',$clog) + $clientExtra

    Write-Host "=== [mp-gate] $name ($hostExe <-> $clientExe, port=$port) ==="
    $ph = Start-Process -FilePath $hostExe -ArgumentList $hArgs -PassThru
    $pc = Start-Process -FilePath $clientExe -ArgumentList $cArgs -PassThru

    $deadline = (Get-Date).AddSeconds(135)
    while (((-not $ph.HasExited) -or (-not $pc.HasExited)) -and (Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 500
    }
    $okH = $ph.HasExited
    $okC = $pc.HasExited
    if (-not $okH) { Stop-Process -Id $ph.Id -Force -ErrorAction SilentlyContinue }
    if (-not $okC) { Stop-Process -Id $pc.Id -Force -ErrorAction SilentlyContinue }
    Stop-Leftover

    if (-not $okH -or -not $okC) { throw "$name TIMEOUT (hostDone=$okH clientDone=$okC)" }
    if ($ph.ExitCode -ne 0) { throw "$name HOST exited $($ph.ExitCode)" }
    if ($pc.ExitCode -ne 0) { throw "$name CLIENT exited $($pc.ExitCode)" }

    Assert-LogPattern $hlog "dplay: Open\(CREATESESSION\).*diff=$expectDiff" "$name host Open(CREATESESSION) diff=$expectDiff"
    Assert-LogPattern $clog "dplay: Open\(OPENSESSION\) joined.*diff=$expectDiff" "$name client Open(OPENSESSION) diff=$expectDiff"
    Assert-LogPattern $hlog "dplay: host added player dpid=2" "$name host added client"
    Assert-LogPattern $clog "dplay: CreatePlayer\(client\) -> dpid=2" "$name client created player"
    Assert-LogPattern $hlog "Missions\\${expectMission}\.mis" "$name host loaded $expectMission"
    Assert-LogPattern $clog "Missions\\${expectMission}\.mis" "$name client loaded $expectMission"
    Assert-LogPattern $hlog "CalibrateNetworkLatency\(host\) -> OK" "$name host calibration"
    if ($clientExtra -notcontains '--no-reimpl') {
        Assert-LogPattern $clog "CalibrateNetworkLatency\(client\) -> OK" "$name client calibration"
    }
    Assert-LogAbsent $hlog "DESYNC|UNHANDLED EXCEPTION|FATAL" "$name host clean"
    Assert-LogAbsent $clog "DESYNC|UNHANDLED EXCEPTION|FATAL" "$name client clean"
    Write-Host "  PASS: $name (0 desyncs, 0 crashes, diff=$expectDiff, mission=$expectMission)"
}

function Run-DisconnectTest($port) {
    Stop-Leftover
    $hlog = "$logDir\disconnect_host.log"
    $clog = "$logDir\disconnect_client.log"
    if (Test-Path $hlog) { Remove-Item -Force $hlog }
    if (Test-Path $clog) { Remove-Item -Force $clog }

    Write-Host "=== [mp-gate] Disconnect (force-kill client mid-mission -> verify host heartbeat timeout) ==="
    $ph = Start-Process -FilePath build\x64\hulk_x64.exe -ArgumentList `
        '--windowed','2','--netplay','--port',"$port",'--name','Host1','--script','tests\scripts\mp_host_coop.txt','--log',$hlog -PassThru
    $pc = Start-Process -FilePath build\x64\hulk_x64.exe -ArgumentList `
        '--windowed','2','--netplay','--port',"$port",'--connect','127.0.0.1','--name','Client2','--script','tests\scripts\mp_client_coop.txt','--log',$clog -PassThru

    # Wait until calibration completes, then wait 3 s and force-kill Client mid-mission!
    $calibDeadline = (Get-Date).AddSeconds(90)
    $calibrated = $false
    while ((Get-Date) -lt $calibDeadline) {
        if ((Test-Path $hlog) -and (Select-String -Path $hlog -Pattern "CalibrateNetworkLatency\(host\) -> OK" -Quiet)) {
            $calibrated = $true
            break
        }
        Start-Sleep -Milliseconds 500
    }
    if (-not $calibrated) { Stop-Leftover; throw "Disconnect test: calibration never completed" }
    Start-Sleep -Seconds 3
    Write-Host "  [mp-gate] Force-killing Client (pid $($pc.Id)) mid-mission..."
    # Kill both launcher and child client processes (keep Host PID tree alive)
    Get-CimInstance Win32_Process | Where-Object { $_.ParentProcessId -eq $pc.Id -or $_.ProcessId -eq $pc.Id } |
        ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }

    # Wait up to 15 s for Host to detect heartbeat timeout (8 s) and retire peer slot 1
    $hbDeadline = (Get-Date).AddSeconds(16)
    $retired = $false
    while ((Get-Date) -lt $hbDeadline) {
        if (Select-String -Path $hlog -Pattern "heartbeat timeout" -Quiet) {
            if (Select-String -Path $hlog -Pattern "peer dpid=2 slot=1 left mid-mission -> retired" -Quiet) {
                $retired = $true
                break
            }
        }
        Start-Sleep -Milliseconds 500
    }
    Stop-Leftover
    if (-not $retired) { throw "Disconnect test FAILED: Host did not detect heartbeat timeout & retire client" }
    Assert-LogAbsent $hlog "DESYNC|UNHANDLED EXCEPTION|FATAL" "Disconnect host clean"
    Write-Host "  PASS: Disconnect (Host detected heartbeat timeout & retired dpid=2 cleanly)"
}

if ($TestMode -in @('All','Coop')) {
    Run-PairTest 'coop_sfice' 'build\x64\hulk_x64.exe' @() 'build\x64\hulk_x64.exe' @() `
        'tests\scripts\mp_host_coop.txt' 'tests\scripts\mp_client_coop.txt' 23458 'SFICE' 128
}
if ($TestMode -in @('All','Deathmatch')) {
    Run-PairTest 'dm_hunt' 'build\x64\hulk_x64.exe' @() 'build\x64\hulk_x64.exe' @() `
        'tests\scripts\mp_host_dm.txt' 'tests\scripts\mp_client_coop.txt' 23459 'HUNT' 128
}
if ($TestMode -in @('All','Difficulty')) {
    Run-PairTest 'diff_hard' 'build\x64\hulk_x64.exe' @('--difficulty','hard') 'build\x64\hulk_x64.exe' @() `
        'tests\scripts\mp_host_coop.txt' 'tests\scripts\mp_client_coop.txt' 23460 'SFICE' 255
}
if ($TestMode -in @('All','CrossBinary')) {
    Run-PairTest 'cross_x64_vs_retail' 'build\x64\hulk_x64.exe' @() 'build\hulkhost.exe' @('--no-reimpl') `
        'tests\scripts\mp_host_coop.txt' 'tests\scripts\mp_client_coop.txt' 23461 'SFICE' 128
}
if ($TestMode -in @('All','Disconnect')) {
    Run-DisconnectTest 23462
}

Write-Host "[mp-gate] ALL MULTIPLAYER TESTS PASSED"
