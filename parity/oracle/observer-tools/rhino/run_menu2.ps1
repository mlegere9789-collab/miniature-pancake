$out = "C:\Dino8Observer\fresh\out\menu_walk4.jsonl"
$n = 0
while (-not (Test-Path "$out.done") -and $n -lt 80) {
  $p = Start-Process "C:\Program Files\Rhino 8\System\Rhino.exe" -ArgumentList '/nosplash /scheme="D8Sweep7" /runscript="-_RunPythonScript C:\Dino8Observer\fresh\menu_walk2.py"' -PassThru
  $last = -1; $lc = Get-Date
  while (-not $p.HasExited -and -not (Test-Path "$out.done")) {
    Start-Sleep 5
    $sz = if (Test-Path $out) { (Get-Item $out).Length } else { 0 }
    if ($sz -ne $last) { $last = $sz; $lc = Get-Date } elseif (((Get-Date) - $lc).TotalSeconds -gt 90) { Stop-Process -Id $p.Id -Force; break }
  }
  if (Test-Path "$out.done") { Start-Sleep 3; if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }; break }
  $n++; Start-Sleep 3
}
