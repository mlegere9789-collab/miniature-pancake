param([string]$Out = "C:\Dino8Observer\work\shot.png", [int]$X = 1400, [int]$Y = 0, [int]$W = 2440, [int]$H = 2400, [int]$OutW = 1300)
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type -TypeDefinition 'using System.Runtime.InteropServices; public class Dpi2 { [DllImport("user32.dll")] public static extern bool SetProcessDPIAware(); }'
[Dpi2]::SetProcessDPIAware() | Out-Null
$bmp = New-Object System.Drawing.Bitmap $W, $H
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.CopyFromScreen($X, $Y, 0, 0, $bmp.Size)
$oh = [int]($H * $OutW / $W)
$s = New-Object System.Drawing.Bitmap $OutW, $oh
$gg = [System.Drawing.Graphics]::FromImage($s)
$gg.DrawImage($bmp, 0, 0, $OutW, $oh)
$s.Save($Out)
