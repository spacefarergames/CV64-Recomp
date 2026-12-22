param([string]$Directory = 'assets/models/malus')
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$folder=(Resolve-Path $Directory).Path
$source=[Drawing.Bitmap]::FromFile((Join-Path $folder 'diffuse.png'))
$format=if([Drawing.Image]::IsAlphaPixelFormat($source.PixelFormat)){[Drawing.Imaging.PixelFormat]::Format32bppArgb}else{[Drawing.Imaging.PixelFormat]::Format24bppRgb}
$output=[Drawing.Bitmap]::new($source.Width,$source.Height,$format)
$graphics=[Drawing.Graphics]::FromImage($output);$graphics.DrawImageUnscaled($source,0,0);$graphics.Dispose()
$patch=[Drawing.Bitmap]::FromFile((Join-Path $folder 'violin-eye-patches.png'))
$sheet=[Drawing.Bitmap]::new(1660,800,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
$graphics=[Drawing.Graphics]::FromImage($sheet);$graphics.InterpolationMode=[Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic;$graphics.DrawImage($patch,0,0,1660,800);$graphics.Dispose()
# Only eye texels change. The rest of the original 4K atlas remains exact.
$eyes=@(@(3260,40,0,270,151,29,63),@(3140,2080,760,216,255,31,66))
try {
 foreach($eye in $eyes){
  $ox,$oy,$panel,$cx,$cy,$rx,$ry=$eye
  for($y=[int]($cy-$ry);$y -le $cy+$ry;$y++){
   for($x=[int]($cx-$rx);$x -le $cx+$rx;$x++){
    $radius=[Math]::Sqrt([Math]::Pow(($x-$cx)/$rx,2)+[Math]::Pow(($y-$cy)/$ry,2))
    if($radius -ge 1){continue}
    $weight=[Math]::Max(0.0,[Math]::Min(1.0,(1-$radius)/0.12));$weight=$weight*$weight*(3-2*$weight)
    $original=$source.GetPixel($ox+$x,$oy+$y);$closed=$sheet.GetPixel($panel+$x*2,$y*2)
    $red=[int][Math]::Round($original.R*(1-$weight)+$closed.R*$weight)
    $green=[int][Math]::Round($original.G*(1-$weight)+$closed.G*$weight)
    $blue=[int][Math]::Round($original.B*(1-$weight)+$closed.B*$weight)
    $output.SetPixel($ox+$x,$oy+$y,[Drawing.Color]::FromArgb($original.A,$red,$green,$blue))
   }
  }
 }
 $output.Save((Join-Path $folder 'diffuse-violin.png'),[Drawing.Imaging.ImageFormat]::Png)
 Write-Output 'Closed-eye violin atlas saved; original diffuse atlas retained.'
} finally {$sheet.Dispose();$patch.Dispose();$output.Dispose();$source.Dispose()}
