param([string]$Script, [string]$OutName, [int]$Shard, [int]$N, [string]$Scheme, [string]$Names = "")
$out = "C:\Dino8Observer\fresh\out\$OutName" + "_$Shard.jsonl"
$env:D8_OUT = $out; $env:D8_SHARD = "$Shard/$N"; $env:D8_TIMEOUT = "1.5"
Remove-Item Env:D8_ONLY -ErrorAction SilentlyContinue
if ($Names) { $env:D8_NAMES = $Names } else { Remove-Item Env:D8_NAMES -ErrorAction SilentlyContinue }
$restarts = 0
while (-not (Test-Path "$out.done") -and $restarts -lt 60) {
  if (Test-Path "$out.err") { Remove-Item "$out.err" }
  $p = Start-Process "C:\Program Files\Rhino 8\System\Rhino.exe" -ArgumentList ('/nosplash /scheme="' + $Scheme + '" /runscript="-_RunPythonScript ' + $Script + '"') -PassThru
  $lastSize = -1; $lastChange = Get-Date
  while (-not $p.HasExited -and -not (Test-Path "$out.done")) {
    Start-Sleep 5
    $sz = if (Test-Path $out) { (Get-Item $out).Length } else { 0 }
    if ($sz -ne $lastSize) { $lastSize = $sz; $lastChange = Get-Date }
    elseif (((Get-Date) - $lastChange).TotalSeconds -gt 150) { Stop-Process -Id $p.Id -Force; break }
  }
  if (Test-Path "$out.done") { Start-Sleep 3; if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }; break }
  $restarts++; Start-Sleep 3
}
"finished restarts $restarts" | Out-File "$out.supervisor" -Append
