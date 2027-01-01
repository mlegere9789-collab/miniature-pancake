param([int]$ProcId = 10952, [string]$Title = "Rhino Options", [string]$Out = "C:\Dino8Observer\fresh\out\options_pages.jsonl")
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
Add-Type -TypeDefinition @'
using System; using System.Text; using System.Runtime.InteropServices; using System.Collections.Generic;
public class TV {
  [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h, int m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(int a, bool i, uint pid);
  [DllImport("kernel32.dll")] public static extern IntPtr VirtualAllocEx(IntPtr p, IntPtr a, int s, int t, int pr);
  [DllImport("kernel32.dll")] public static extern bool VirtualFreeEx(IntPtr p, IntPtr a, int s, int t);
  [DllImport("kernel32.dll")] public static extern bool WriteProcessMemory(IntPtr p, IntPtr a, byte[] b, int s, out int w);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr p, IntPtr a, byte[] b, int s, out int r);
  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
  const int TVM_GETNEXTITEM = 0x110A, TVM_GETITEMW = 0x113E, TVM_SELECTITEM = 0x110B, TVM_EXPAND = 0x1102;
  const int TVGN_ROOT = 0, TVGN_NEXT = 1, TVGN_CHILD = 4, TVGN_CARET = 9, TVGN_NEXTVISIBLE = 6;
  public static IntPtr Next(IntPtr tv, int code, IntPtr item) { return SendMessage(tv, TVM_GETNEXTITEM, (IntPtr)code, item); }
  public static string Text(IntPtr tv, IntPtr item) {
    uint pid; GetWindowThreadProcessId(tv, out pid);
    IntPtr proc = OpenProcess(0x1F0FFF, false, pid);
    int is64 = IntPtr.Size;
    int sz = 80; IntPtr rem = VirtualAllocEx(proc, IntPtr.Zero, 4096, 0x3000, 4);
    byte[] buf = new byte[sz]; // TVITEMW 64-bit layout: mask(4) pad(4) hItem(8) state(4) stateMask(4) pszText(8) cchTextMax(4) ...
    BitConverter.GetBytes((uint)0x1).CopyTo(buf, 0);               // TVIF_TEXT
    BitConverter.GetBytes(item.ToInt64()).CopyTo(buf, 8);
    BitConverter.GetBytes(rem.ToInt64() + 256).CopyTo(buf, 24);     // pszText
    BitConverter.GetBytes(256).CopyTo(buf, 32);                     // cchTextMax (wchars)
    int w; WriteProcessMemory(proc, rem, buf, sz, out w);
    SendMessage(tv, TVM_GETITEMW, IntPtr.Zero, rem);
    byte[] tb = new byte[512]; int r; ReadProcessMemory(proc, (IntPtr)(rem.ToInt64() + 256), tb, 512, out r);
    VirtualFreeEx(proc, rem, 0, 0x8000); CloseHandle(proc);
    string s = Encoding.Unicode.GetString(tb); int z = s.IndexOf('\0'); return z >= 0 ? s.Substring(0, z) : s;
  }
  [DllImport("user32.dll")] public static extern int GetWindowLong(IntPtr h, int i);
  public static int Check(IntPtr h) { return (int)SendMessage(h, 0xF0, IntPtr.Zero, IntPtr.Zero); }
  public static int Style(IntPtr h) { return GetWindowLong(h, -16) & 0xF; }
  public static void Expand(IntPtr tv, IntPtr item) { SendMessage(tv, TVM_EXPAND, (IntPtr)2, item); }
  public static void Select(IntPtr tv, IntPtr item) { SendMessage(tv, TVM_SELECTITEM, (IntPtr)TVGN_CARET, item); }
  public static List<string> Walk(IntPtr tv, IntPtr first, string path, List<IntPtr> handles) {
    var names = new List<string>();
    for (IntPtr it = first; it != IntPtr.Zero; it = Next(tv, TVGN_NEXT, it)) {
      string t = Text(tv, it); string p = path + "/" + t; names.Add(p); handles.Add(it);
      Expand(tv, it);
      IntPtr ch = Next(tv, TVGN_CHILD, it);
      if (ch != IntPtr.Zero) names.AddRange(Walk(tv, ch, p, handles));
    }
    return names;
  }
}
'@
$AE = [System.Windows.Automation.AutomationElement]
$root = $AE::RootElement
$main = $root.FindFirst([System.Windows.Automation.TreeScope]::Children, (New-Object System.Windows.Automation.PropertyCondition($AE::ProcessIdProperty, $ProcId)))
$win = $main.FindFirst([System.Windows.Automation.TreeScope]::Descendants, (New-Object System.Windows.Automation.PropertyCondition($AE::NameProperty, $Title)))
if (-not $win) { "dialog not found"; exit 1 }
$tvEl = $win.FindFirst([System.Windows.Automation.TreeScope]::Descendants, (New-Object System.Windows.Automation.PropertyCondition($AE::ClassNameProperty, "SysTreeView32")))
$tv = [IntPtr]$tvEl.Current.NativeWindowHandle
$handles = New-Object 'System.Collections.Generic.List[IntPtr]'
$root1 = [TV]::Next($tv, 0, [IntPtr]::Zero)
$names = [TV]::Walk($tv, $root1, "", $handles)
"tree items: " + $names.Count
function Dump-Pane($win) {
  $all = $win.FindAll([System.Windows.Automation.TreeScope]::Descendants, [System.Windows.Automation.Condition]::TrueCondition)
  $rows = New-Object System.Collections.Generic.List[object]
  foreach ($e in $all) {
    $c = $e.Current
    if ($c.ClassName -in @("SysTreeView32", "#32770") -or $c.Name -in @("OK", "Cancel", "Help", "Restore Defaults")) { continue }
    $val = $null; $tog = $null
    try { $p = $e.GetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern); $val = $p.Current.Value } catch {}
    try { $p = $e.GetCurrentPattern([System.Windows.Automation.TogglePattern]::Pattern); $tog = "$($p.Current.ToggleState)" } catch {}
    $chk = $null; $sty = $null
    if ($c.ClassName -eq "Button" -and $c.NativeWindowHandle -ne 0) { $chk = [TV]::Check([IntPtr]$c.NativeWindowHandle); $sty = [TV]::Style([IntPtr]$c.NativeWindowHandle) }
    $rows.Add([ordered]@{ cls = $c.ClassName; n = $c.Name; v = $val; tog = $tog; chk = $chk; sty = $sty; en = $c.IsEnabled })
  }
  return $rows
}
if (Test-Path $Out) { Remove-Item $Out }
for ($i = 0; $i -lt $handles.Count; $i++) {
  [TV]::Select($tv, $handles[$i])
  Start-Sleep -Milliseconds 500
  $rows = Dump-Pane $win
  $rec = [ordered]@{ page = $names[$i]; controls = $rows }
  ($rec | ConvertTo-Json -Depth 5 -Compress) | Add-Content -Path $Out -Encoding UTF8
}
"pages dumped: " + $handles.Count

