# Draws the icons: a square with one corner cut out and moved away.
Add-Type -AssemblyName System.Drawing
$res = Join-Path $PSScriptRoot '..\res'

function New-Frame([int]$size, [string]$color, [bool]$card) {
    $bitmap = New-Object System.Drawing.Bitmap $size, $size, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bitmap)
    $g.SmoothingMode = 'AntiAlias'
    $g.PixelOffsetMode = 'HighQuality'
    $share = 0.88
    if ($card) {
        $r = $size * 0.44
        $path = New-Object System.Drawing.Drawing2D.GraphicsPath
        $path.AddArc(0, 0, $r, $r, 180, 90)
        $path.AddArc(($size - $r), 0, $r, $r, 270, 90)
        $path.AddArc(($size - $r), ($size - $r), $r, $r, 0, 90)
        $path.AddArc(0, ($size - $r), $r, $r, 90, 90)
        $path.CloseFigure()
        $g.FillPath([System.Drawing.Brushes]::White, $path)
        $share = 0.6
    }
    # Whole pixels, so the edges stay sharp at 16 x 16.
    $margin = [math]::Round($size * (1 - $share) / 2)
    $side = $size - 2 * $margin
    $bar = [math]::Round($side * 0.45)
    $piece = $side - $bar - [math]::Max(2, [math]::Round($side * 0.14))
    $brush = New-Object System.Drawing.SolidBrush ([System.Drawing.ColorTranslator]::FromHtml($color))
    $g.FillRectangle($brush, $margin, $margin, $side, $bar)
    $g.FillRectangle($brush, $margin, $margin + $bar, $bar, $side - $bar)
    $g.FillRectangle($brush, $size - $margin - $piece, $size - $margin - $piece, $piece, $piece)
    $g.Dispose()
    $stream = New-Object System.IO.MemoryStream
    $bitmap.Save($stream, [System.Drawing.Imaging.ImageFormat]::Png)
    $bitmap.Dispose()
    return , $stream.ToArray()
}

function Save-Icon([string]$name, [string]$color, [bool]$card, [int[]]$sizes) {
    $frames = New-Object System.Collections.Generic.List[byte[]]
    foreach ($size in $sizes) { $frames.Add((New-Frame $size $color $card)) }
    $w = New-Object System.IO.BinaryWriter ([System.IO.File]::Create((Join-Path $res $name)))
    $w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$sizes.Count)
    $offset = 6 + 16 * $sizes.Count
    for ($i = 0; $i -lt $sizes.Count; $i++) {
        $side = [byte]($sizes[$i] % 256)
        $w.Write($side); $w.Write($side); $w.Write([uint16]0)
        $w.Write([uint16]1); $w.Write([uint16]32)
        $w.Write([uint32]$frames[$i].Length); $w.Write([uint32]$offset)
        $offset += $frames[$i].Length
    }
    foreach ($frame in $frames) { $w.Write($frame) }
    $w.Dispose()
}

Save-Icon 'tray-dark.ico' '#FFFFFF' $false @(16, 20, 24, 32)
Save-Icon 'tray-light.ico' '#1A1A1A' $false @(16, 20, 24, 32)
Save-Icon 'app.ico' '#111111' $true @(16, 24, 32, 48, 256)
