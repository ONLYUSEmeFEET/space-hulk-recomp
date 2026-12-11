# List top-level windows (optionally only for processes named $Name), visible or not.
param([string]$Name = "hulkhost")
Add-Type @"
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class WL {
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  public static System.Collections.Generic.List<string> Run(System.Collections.Generic.HashSet<uint> pids) {
    var o = new System.Collections.Generic.List<string>();
    EnumWindows((h, l) => {
      uint pid; GetWindowThreadProcessId(h, out pid);
      if (pids.Count == 0 || pids.Contains(pid)) {
        var t = new StringBuilder(256); var c = new StringBuilder(256);
        GetWindowText(h, t, 256); GetClassName(h, c, 256);
        o.Add(String.Format("hwnd=0x{0:X} pid={1} visible={2} class={3} title='{4}'", h.ToInt64(), pid, IsWindowVisible(h), c, t));
      }
      return true; }, IntPtr.Zero);
    return o;
  }
}
"@
$set = New-Object 'System.Collections.Generic.HashSet[uint32]'
Get-Process $Name -ErrorAction SilentlyContinue | ForEach-Object { [void]$set.Add([uint32]$_.Id) }
[WL]::Run($set)
