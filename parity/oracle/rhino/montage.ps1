param([string]$Dir = "C:\Dino8Observer\work\enui", [string]$Out = "C:\Dino8Observer\work\enui_sheet.png", [int]$Cols = 5, [int]$TW = 560)
Add-Type -AssemblyName System.Drawing
$files = Get-ChildItem $Dir -Filter *.png | Sort-Object Name
$th = 0
$imgs = @(); foreach ($f in $files) { $i = [System.Drawing.Image]::FromFile($f.FullName); $imgs += $i; if ($th -eq 0) { $th = [int]($i.Height * $TW / $i.Width) } }
$rows = [math]::Ceiling($imgs.Count / $Cols)
$bmp = New-Object System.Drawing.Bitmap ($Cols * $TW), ($rows * $th)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$font = New-Object System.Drawing.Font("Arial", 18, [System.Drawing.FontStyle]::Bold)
for ($k = 0; $k -lt $imgs.Count; $k++) {
  $x = ($k % $Cols) * $TW; $y = [math]::Floor($k / $Cols) * $th
  $g.DrawImage($imgs[$k], $x, $y, $TW, $th)
  $g.DrawString(("{0:D2}" -f ($k + 1)), $font, [System.Drawing.Brushes]::Red, $x + 6, $y + 4)
}
$bmp.Save($Out)
