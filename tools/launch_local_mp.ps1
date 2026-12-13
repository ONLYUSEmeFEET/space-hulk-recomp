<#
.SYNOPSIS
    Launch 2 to 4 tiled local multiplayer instances of Space Hulk: VOTBA on one PC.
.DESCRIPTION
    Spawns Player 1 as the UDP host on 127.0.0.1 and Players 2..N as clients,
    each positioned in its own tiled window with a dedicated SDL2 gamepad index
    (--gamepad-index 0..3) and background gamepad input (--bg-gamepad) so all
    players can play simultaneously on one machine.
.EXAMPLE
    powershell -ExecutionPolicy Bypass -File tools\launch_local_mp.ps1 -Players 2
    powershell -ExecutionPolicy Bypass -File tools\launch_local_mp.ps1 -Players 4 -Mode enhanced -Port 23456
#>
param(
    [ValidateRange(2, 4)]
    [int]$Players = 2,

    [int]$Port = 23456,

    [ValidateSet("enhanced", "authentic")]
    [string]$Mode = "enhanced",

    [string]$Exe = "",

    [string]$Root = "",

    [string[]]$ExtraArgs = @()
)

$ErrorActionPreference = "Stop"

# Resolve executable path
if (-not $Exe) {
    $scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
    $repoRoot = Split-Path -Parent $scriptDir
    $candidates = @(
        (Join-Path $repoRoot "build\x64\hulk_enhanced_x64.exe"),
        (Join-Path $scriptDir "hulk_enhanced_x64.exe"),
        (Join-Path (Get-Location) "hulk_enhanced_x64.exe")
    )
    foreach ($c in $candidates) {
        if (Test-Path $c) { $Exe = $c; break }
    }
}
if (-not $Exe -or -not (Test-Path $Exe)) {
    throw "Could not locate hulk_enhanced_x64.exe. Pass -Exe <path>."
}

$exeDir = Split-Path -Parent (Resolve-Path $Exe)
$logDir = Join-Path $exeDir "user"
if (-not (Test-Path $logDir)) { New-Item -ItemType Directory -Path $logDir | Out-Null }

# Detect primary monitor working area (fallback 1920x1080)
$waX = 0; $waY = 0; $waW = 1920; $waH = 1080
try {
    Add-Type -AssemblyName System.Windows.Forms
    $wa = [System.Windows.Forms.Screen]::PrimaryScreen.WorkingArea
    $waX = $wa.X; $waY = $wa.Y; $waW = $wa.Width; $waH = $wa.Height
} catch {
    # Headless fallback
}

# Compute tiled window geometry (2 = side-by-side, 3-4 = 2x2 grid)
$cols = 2
$rows = if ($Players -le 2) { 1 } else { 2 }
$tileW = [int][Math]::Floor($waW / $cols)
$tileH = [int][Math]::Floor($waH / $rows)

$names = @("P1_HOST", "P2_MARINE", "P3_MARINE", "P4_MARINE")
$procs = @()

Write-Host "Launching $Players local multiplayer instance(s) of Space Hulk ($Mode, UDP 127.0.0.1:$Port)..."

for ($i = 0; $i -lt $Players; $i++) {
    $col = $i % $cols
    $row = [int][Math]::Floor($i / $cols)
    $wx = $waX + $col * $tileW
    $wy = $waY + $row * $tileH

    $argList = @()
    if ($Root) { $argList += @("--root", $Root) }
    $argList += if ($Mode -eq "authentic") { "--authentic" } else { "--enhanced" }
    $argList += @(
        "--windowed",
        "--window-pos", "$wx,$wy",
        "--window-size", "${tileW}x${tileH}",
        "--gamepad-index", "$i",
        "--bg-gamepad",
        "--name", $names[$i],
        "--log", (Join-Path $logDir "local_mp_p$($i + 1).log")
    )
    if ($i -eq 0) {
        $argList += @("--netplay", "--port", "$Port")
    } else {
        $argList += @("--connect", "127.0.0.1:$Port")
    }
    if ($ExtraArgs.Count -gt 0) {
        $argList += $ExtraArgs
    }

    Write-Host ("  [P{0}] {1} at ({2},{3}) {4}x{5} pad={6}" -f ($i + 1), $names[$i], $wx, $wy, $tileW, $tileH, $i)
    $p = Start-Process -FilePath $Exe -ArgumentList $argList -PassThru
    $procs += $p
    if ($i -eq 0) {
        Start-Sleep -Milliseconds 600
    }
}

Write-Host "All $Players instances launched. Close any game window or press Ctrl+C to finish."
