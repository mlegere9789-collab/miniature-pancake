param([string]$StepsFile,[int]$Period=58)
$steps = Get-Content $StepsFile -Raw | ConvertFrom-Json
$t0 = Get-Date
for ($k=0; $k -lt $steps.Count; $k++) {
  $due = $t0.AddSeconds($k*$Period)
  $wait = ($due - (Get-Date)).TotalSeconds; if ($wait -gt 0) { Start-Sleep -Seconds ([int][Math]::Ceiling($wait)) }
  $f = "C:\Dino8Observer\work\sched_ops.json"
  $j = @($steps[$k].ops) | ConvertTo-Json -Depth 4
  if (-not $j.TrimStart().StartsWith("[")) { $j = "[" + $j + "]" }
  Set-Content -Path $f -Value $j
  powershell -NoProfile -ExecutionPolicy Bypass -File C:\Dino8Observer\fresh\enscape_ops.ps1 -OpsFile $f | Out-Null
  Add-Content C:\Dino8Observer\work\sched_log.txt ("{0} step {1} {2}" -f (Get-Date -Format HH:mm:ss), $k, $steps[$k].id)
}
