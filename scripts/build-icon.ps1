# Compile the campfire display and its small-size variant into Windows icon frames.
# The master uses only absolute M/H/V/Z paths with even-odd cutouts.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$source = Join-Path $PSScriptRoot '..\src\asciiwall.svg'
[xml]$master = Get-Content -Raw -LiteralPath $source
[xml]$small = Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot '..\src\asciiwall-small.svg')
$sizes = 16,20,24,32,40,44,48,50,64,96,128,150,256
$frames = foreach ($size in $sizes) {
    $art = if ($size -le 24) { $small } else { $master }
    $grid = [int]$art.svg.viewBox.Split(' ')[2]
    $bmp = [Drawing.Bitmap]::new($size,$size)
    $g = [Drawing.Graphics]::FromImage($bmp)
    try {
        foreach ($shape in $art.svg.path) {
            $path = [Drawing.Drawing2D.GraphicsPath]::new()
            $ink = [Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml($shape.fill))
            try {
                if ($shape.d -notmatch '^(M\d+ \d+([HV]\d+)+Z)+$') { throw 'Unsupported icon path' }
                foreach ($token in [regex]::Matches($shape.d,'M(\d+) (\d+)|[HV]\d+|Z')) {
                    $op = $token.Value[0]
                    if ($op -eq 'Z') { $path.CloseFigure(); continue }
                    if ($op -eq 'M') {
                        $path.StartFigure()
                        $x = [Math]::Round([int]$token.Groups[1].Value*$size/$grid)
                        $y = [Math]::Round([int]$token.Groups[2].Value*$size/$grid)
                        continue
                    }
                    $edge = [Math]::Round([int]$token.Value.Substring(1)*$size/$grid)
                    $a = $x
                    $b = $y
                    if ($op -eq 'H') { $x = $edge } else { $y = $edge }
                    $path.AddLine([int]$a,[int]$b,[int]$x,[int]$y)
                }
                $g.FillPath($ink,$path)
            } finally { $ink.Dispose(); $path.Dispose() }
        }
        $stand = [int][Math]::Floor($size*0.85)
        if ($bmp.GetPixel(0,0).A -or $bmp.GetPixel(1,$stand).A -or
            !$bmp.GetPixel($size/2,$stand).A -or !$bmp.GetPixel($size/2,$size/2).A) {
            throw "Invalid display or stand at $size px"
        }
        # DIB frames also work with the .NET Framework Store asset generator.
        $pixels = $bmp.LockBits([Drawing.Rectangle]::new(0,0,$size,$size),
            [Drawing.Imaging.ImageLockMode]::ReadOnly,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
        try {
            $stride = [int]([Math]::Ceiling($size/32.0)*4)
            $data = [byte[]]::new(40+$size*($size*4+$stride))
            [BitConverter]::GetBytes([int]40).CopyTo($data,0)
            [BitConverter]::GetBytes([int]$size).CopyTo($data,4)
            [BitConverter]::GetBytes([int]($size*2)).CopyTo($data,8)
            $data[12] = 1
            $data[14] = 32
            for ($row=0; $row -lt $size; $row++) {
                $ptr = [IntPtr]::Add($pixels.Scan0,($size-1-$row)*$pixels.Stride)
                $start = 40+$row*$size*4
                [Runtime.InteropServices.Marshal]::Copy($ptr,$data,$start,$size*4)
                $mask = 40+$size*$size*4+$row*$stride
                for ($col=0; $col -lt $size; $col++) {
                    if (!$data[$start+4*$col+3]) {
                        $index = $mask+($col -shr 3)
                        $data[$index] = $data[$index] -bor (128 -shr ($col%8))
                    }
                }
            }
            [pscustomobject]@{ Size=$size; Bytes=$data }
        } finally { $bmp.UnlockBits($pixels) }
    } finally { $g.Dispose(); $bmp.Dispose() }
}
$buffer = [IO.MemoryStream]::new()
$ico = [IO.BinaryWriter]::new($buffer)
try {
    $ico.Write([uint16]0)
    $ico.Write([uint16]1)
    $ico.Write([uint16]$frames.Count)
    $offset = 6+16*$frames.Count
    foreach ($frame in $frames) {
        $ico.Write([byte]($frame.Size % 256))
        $ico.Write([byte]($frame.Size % 256))
        $ico.Write([uint16]0)
        $ico.Write([uint16]1)
        $ico.Write([uint16]32)
        $ico.Write([int]$frame.Bytes.Length)
        $ico.Write([int]$offset)
        $offset += $frame.Bytes.Length
    }
    foreach ($frame in $frames) { $ico.Write([byte[]]$frame.Bytes) }
    [IO.File]::WriteAllBytes([IO.Path]::ChangeExtension($source,'ico'),$buffer.ToArray())
} finally { $ico.Dispose(); $buffer.Dispose() }
