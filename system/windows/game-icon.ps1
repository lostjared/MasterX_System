# Create a multi-resolution Windows icon from the Dashboard artwork.
param(
    [Parameter(Mandatory = $true)] [string] $ImagePath,
    [Parameter(Mandatory = $true)] [string] $IconPath
)

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
$sizes = 16, 20, 24, 32, 40, 48, 64, 96, 128, 256
$source = [System.Drawing.Image]::FromFile($ImagePath)
$images = [System.Collections.Generic.List[byte[]]]::new()
$stream = [System.IO.MemoryStream]::new()
$writer = [System.IO.BinaryWriter]::new($stream)
try {
    # ICONDIR followed by one 16-byte directory entry per PNG.
    $writer.Write([uint16]0)
    $writer.Write([uint16]1)
    $writer.Write([uint16]$sizes.Count)
    $offset = 6 + 16 * $sizes.Count
    foreach ($size in $sizes) {
        $scale = $size / [Math]::Max($source.Width, $source.Height)
        $width = [Math]::Max(1, [int]($source.Width * $scale))
        $height = [Math]::Max(1, [int]($source.Height * $scale))
        $bitmap = [System.Drawing.Bitmap]::new($size, $size)
        $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
        $png = [System.IO.MemoryStream]::new()
        try {
            $graphics.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
            $graphics.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
            $graphics.DrawImage($source, [int](($size - $width) / 2), [int](($size - $height) / 2), $width, $height)

            $bitmap.Save($png, [System.Drawing.Imaging.ImageFormat]::Png)
            $images.Add($png.ToArray())
            # Windows uses a zero dimension to represent 256 pixels.
            $writer.Write([byte]($size % 256))
            $writer.Write([byte]($size % 256))
            $writer.Write([uint16]0)
            $writer.Write([uint16]1)
            $writer.Write([uint16]32)
            $writer.Write([uint32]$png.Length)
            $writer.Write([uint32]$offset)
            $offset += $png.Length
        } finally {
            $png.Dispose()
            $graphics.Dispose()
            $bitmap.Dispose()
        }
    }
    foreach ($image in $images) {
        $writer.Write($image)
    }
    [System.IO.File]::WriteAllBytes($IconPath, $stream.ToArray())
} finally {
    $writer.Dispose()
    $source.Dispose()
}
