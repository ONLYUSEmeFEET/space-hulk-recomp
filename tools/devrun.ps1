# Development run: launch hulkhost, let it run for N seconds inside this command (the agent
# sandbox kills child processes when a command ends), then print the filtered log tail.
#   powershell -File tools\devrun.ps1 [-Seconds 12] [-ShotEvery 30] [-Tail 40] [-HostArgs "..."]
param([int]$Seconds = 12, [int]$ShotEvery = 0, [int]$Tail = 40, [string]$HostArgs = "")
$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo
$env:HULKHOST_HEADLESS = '1'
Remove-Item build\user\shots -Recurse -ErrorAction SilentlyContinue
$a = @('--windowed', '3')
if ($ShotEvery -gt 0) { $a += @('--shot-every', "$ShotEvery") }
if ($HostArgs) { $a += $HostArgs.Split(' ') }
$p = Start-Process -FilePath build\hulkhost.exe -ArgumentList $a -PassThru
Start-Sleep -Seconds $Seconds
$alive = @(Get-Process hulkhost -ErrorAction SilentlyContinue).Count
"[devrun] hulkhost processes alive after ${Seconds}s: $alive"
if (Test-Path build\user\shots) { "[devrun] shots: " + ((Get-ChildItem build\user\shots).Name -join ' ') }
Get-Content build\user\hulkhost.log | Where-Object { $_ -notmatch 'bind:|pe: section' } | Select-Object -Last $Tail
Get-Process hulkhost -ErrorAction SilentlyContinue | Stop-Process -Force
