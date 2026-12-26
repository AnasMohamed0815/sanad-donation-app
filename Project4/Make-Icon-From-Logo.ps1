# Make-Icon-From-Logo.ps1 - builds assets\app.ico from assets\logo.png (run once, then Rebuild the project).
# How to run: open PowerShell in the PROJECT folder (where Sanad.rc is) and run:   powershell -ExecutionPolicy Bypass -File .\Make-Icon-From-Logo.ps1
Add-Type -AssemblyName System.Drawing
$logo = Join-Path (Get-Location) "assets\logo.png"
if (-not (Test-Path $logo)) { Write-Host "assets\logo.png not found. Run this from the project folder." -ForegroundColor Red; exit 1 }
$src = [System.Drawing.Image]::FromFile($logo)
$sizes = 16, 24, 32, 48, 64, 128, 256
$pngs = @()
foreach ($s in $sizes) {
    $bmp = New-Object System.Drawing.Bitmap $s, $s, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::HighQuality
    $g.Clear([System.Drawing.Color]::Transparent)
    $r = [Math]::Max(2, $s * 0.2); $d = $r * 2                                  # rounded tile so the cream background looks like an icon
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $path.AddArc(0, 0, $d, $d, 180, 90); $path.AddArc($s - $d - 1, 0, $d, $d, 270, 90)
    $path.AddArc($s - $d - 1, $s - $d - 1, $d, $d, 0, 90); $path.AddArc(0, $s - $d - 1, $d, $d, 90, 90); $path.CloseFigure()
    $g.SetClip($path)
    $scale = [Math]::Min($s / $src.Width, $s / $src.Height)
    $w = $src.Width * $scale; $h = $src.Height * $scale
    $g.DrawImage($src, ($s - $w) / 2, ($s - $h) / 2, $w, $h)
    $ms = New-Object System.IO.MemoryStream
    $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    $pngs += , $ms.ToArray()
    $g.Dispose(); $bmp.Dispose()
}
$out = New-Object System.IO.MemoryStream
$bw = New-Object System.IO.BinaryWriter $out
$bw.Write([UInt16]0); $bw.Write([UInt16]1); $bw.Write([UInt16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $s = $sizes[$i]; if ($s -ge 256) { $dim = 0 } else { $dim = $s }
    $bw.Write([byte]$dim); $bw.Write([byte]$dim); $bw.Write([byte]0); $bw.Write([byte]0)
    $bw.Write([UInt16]1); $bw.Write([UInt16]32); $bw.Write([UInt32]$pngs[$i].Length); $bw.Write([UInt32]$offset)
    $offset += $pngs[$i].Length
}
foreach ($p in $pngs) { $bw.Write($p) }
$bw.Flush()
[System.IO.File]::WriteAllBytes((Join-Path (Get-Location) "assets\app.ico"), $out.ToArray())
$src.Dispose()
Write-Host "assets\app.ico created from your logo. Now Rebuild the project." -ForegroundColor Green
