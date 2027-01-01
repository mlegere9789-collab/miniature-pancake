Add-Type -Name KO -Namespace NK -MemberDefinition '[DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h,int c); [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h,int x,int y,int w,int ht,bool r); [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr l); public delegate bool EnumProc(IntPtr h, IntPtr l); [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid); [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h); [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, System.Text.StringBuilder s, int n); [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);'
$userPid = (Get-Process Rhino | Sort-Object StartTime | Select-Object -First 1).Id
while ($true) {
  if (Test-Path C:\Dino8Observer\fresh\out\STOP_KEEP) { break }
  $shard = @(Get-Process Rhino -ErrorAction SilentlyContinue | Where-Object { $_.Id -ne $userPid } | ForEach-Object { $_.Id })
  $cb = [NK.KO+EnumProc]{ param($h, $l)
    $pid2 = 0; [void][NK.KO]::GetWindowThreadProcessId($h, [ref]$pid2)
    if ($shard -contains [int]$pid2 -and [NK.KO]::IsWindowVisible($h)) {
      $sb = New-Object System.Text.StringBuilder 300; [void][NK.KO]::GetWindowText($h, $sb, 300)
      if ($sb.ToString() -match "Autosave Recovery") { [void][NK.KO]::PostMessage($h, 0x10, [IntPtr]::Zero, [IntPtr]::Zero) }
      else { [void][NK.KO]::MoveWindow($h, -6000, -6000, 900, 600, $true) }
    }
    return $true }
  [void][NK.KO]::EnumWindows($cb, [IntPtr]::Zero)
  Start-Sleep -Milliseconds 700
}

