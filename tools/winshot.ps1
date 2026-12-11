# Capture a top-level window (by title substring) to PNG using PrintWindow, and optionally
# list its child controls. Development aid for driving/inspecting hosted windows.
#   powershell -File tools\winshot.ps1 -Title "Space Hulk" -Out shot.png [-ListChildren]
param([Parameter(Mandatory)][string]$Title, [string]$Out = "", [switch]$ListChildren)
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class W {
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr p, EnumProc cb, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern int GetDlgCtrlID(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
}
"@
$found = [IntPtr]::Zero
$cb = [W+EnumProc]{ param($h, $l)
  $sb = New-Object System.Text.StringBuilder 256
  [void][W]::GetWindowText($h, $sb, 256)
  if ([W]::IsWindowVisible($h) -and $sb.ToString().Contains($Title)) { $script:found = $h; return $false }
  return $true }
[void][W]::EnumWindows($cb, [IntPtr]::Zero)
if ($found -eq [IntPtr]::Zero) { Write-Host "window not found: $Title"; exit 1 }
"hwnd=0x{0:X}" -f $found.ToInt64()
if ($ListChildren) {
  $ccb = [W+EnumProc]{ param($h, $l)
    $t = New-Object System.Text.StringBuilder 256; $c = New-Object System.Text.StringBuilder 256
    [void][W]::GetWindowText($h, $t, 256); [void][W]::GetClassName($h, $c, 256)
    "  child 0x{0:X} id={1} class={2} text='{3}' visible={4}" -f $h.ToInt64(), [W]::GetDlgCtrlID($h), $c, $t, [W]::IsWindowVisible($h)
    return $true }
  [void][W]::EnumChildWindows($found, $ccb, [IntPtr]::Zero)
}
if ($Out) {
  $r = New-Object W+RECT; [void][W]::GetWindowRect($found, [ref]$r)
  $bmp = New-Object System.Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T)
  $g = [System.Drawing.Graphics]::FromImage($bmp); $dc = $g.GetHdc()
  [void][W]::PrintWindow($found, $dc, 2); $g.ReleaseHdc($dc); $g.Dispose()
  $bmp.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
  "saved $Out"
}
