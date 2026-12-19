# Offline packer. Supply 00.png through 15.png (or .jpg) in sRGB.
# Missing numbers keep the sample artwork. Never overwrite an existing output.
param(
    [Parameter(Mandatory=$true)][string]$InputFolder,
    [Parameter(Mandatory=$true)][string]$OutputFile
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$folder = Get-Item -LiteralPath $InputFolder
if (-not $folder.PSIsContainer) { throw "InputFolder must be a directory" }
$destination = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputFile)
if ([IO.Path]::GetExtension($destination) -ne '.tga') { throw 'OutputFile must end in .tga' }
$base = Join-Path (Split-Path -Parent $PSScriptRoot) 'Results/V2/Atlas-linear.tga'
$bytes = [IO.File]::ReadAllBytes($base)
if ($bytes.Length -ne (18+512*512*4)) { throw 'Unexpected template' }
$linear = [double[]]::new(256)
for ($i=0; $i -lt 256; $i++) {
    $value = $i/255.0
    if ($value -le 0.04045) { $linear[$i] = $value / 12.92 }
    else { $linear[$i] = [Math]::Pow(($value+0.055)/1.055, 2.4) }
}
$written = 0
for ($tile=0; $tile -lt 16; $tile++) {
    $name = '{0:D2}' -f $tile
    $inputs = @(foreach ($ext in 'png','jpg','jpeg') {
        $src = Join-Path $folder.FullName "$name.$ext"
        if (Test-Path -LiteralPath $src -PathType Leaf) { $src }
    })
    if ($inputs.Count -gt 1) { throw "Use only one image for slot $name" }
    if ($inputs.Count -eq 0) { continue }
    $source = [System.Drawing.Image]::FromFile($inputs[0])
    $bitmap = [System.Drawing.Bitmap]::new(122,122)
    $g = [System.Drawing.Graphics]::FromImage($bitmap)
    $wrap = [System.Drawing.Imaging.ImageAttributes]::new()
    try {
        $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
        $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
        $wrap.SetWrapMode([System.Drawing.Drawing2D.WrapMode]::TileFlipXY)
        $g.DrawImage($source,[System.Drawing.Rectangle]::new(0,0,122,122),0,0,$source.Width,$source.Height,
                     [System.Drawing.GraphicsUnit]::Pixel,$wrap)
        $x0 = 128*($tile%4)
        $y0 = 128*($tile -shr 2)
        for ($y=0; $y -lt 128; $y++) {
            $v = [Math]::Min(121,[Math]::Max(0,$y-3))
            for ($x=0; $x -lt 128; $x++) {
                $u = [Math]::Min(121,[Math]::Max(0,$x-3))
                $c = $bitmap.GetPixel($u,$v)
                $offset = 18+4*($x0+$x+512*($y0+$y))
                # Premultiply on black, store linear BGRA8 with opaque alpha.
                $bytes[$offset] = [byte]($linear[$c.B]*$c.A)
                $bytes[$offset+1] = [byte]($linear[$c.G]*$c.A)
                $bytes[$offset+2] = [byte]($linear[$c.R]*$c.A)
                $bytes[$offset+3] = 255
            }
        }
        $written++
        Write-Output "$name <- $($inputs[0])"
    } finally {
        $wrap.Dispose()
        $g.Dispose()
        $bitmap.Dispose()
        $source.Dispose()
    }
}
if (!$written) { throw 'No posters found. Supply e.g. 00.png, 01.jpg, ... 15.png.' }
$stream = [IO.File]::Open($destination,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write)
try { $stream.Write($bytes,0,$bytes.Length) } finally { $stream.Dispose() }
Write-Output "$written slot(s) replaced in $destination"
