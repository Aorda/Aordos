# Turns a picture into what Aordos apps can show: name.jpg, and name-mask.jpg if some of it is see-through.
# Any other program that saves ordinary (baseline) JPEG files works too. In a mask, white is solid and black is see-through.
#   powershell -ExecutionPolicy Bypass -File tools\make-picture.ps1 photo.png okan -Crop 235,55,525,743 -Height 330
param([Parameter(Mandatory)][string]$From, [Parameter(Mandatory)][string]$Name, [int[]]$Crop, [int]$Height = 0, [int]$Quality = 88)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName PresentationCore, WindowsBase
$out = Join-Path $PSScriptRoot '..\firmware\aordos\pictures'; New-Item -ItemType Directory -Force $out | Out-Null
$frame = [Windows.Media.Imaging.BitmapDecoder]::Create([Uri](Resolve-Path $From).Path, 'PreservePixelFormat', 'OnLoad').Frames[0]
$image = New-Object Windows.Media.Imaging.FormatConvertedBitmap $frame, ([Windows.Media.PixelFormats]::Bgra32), $null, 0
Add-Type -TypeDefinition @'
public static class PictureMaker {
  // Shrinks by averaging. Colours count by how solid they are, so nothing from see-through places gets mixed in
  public static byte[] Shrink(byte[] s, int sw, int x0, int y0, int cw, int ch, int w, int h) {
    var o = new byte[w * h * 4];
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
      double a = 0, r = 0, g = 0, b = 0, n = 0, l = x0 + (double)x * cw / w, t = y0 + (double)y * ch / h, e = x0 + (x + 1.0) * cw / w, u = y0 + (y + 1.0) * ch / h;
      for (int j = (int)t; j < u; j++) for (int i = (int)l; i < e; i++) {
        double k = (System.Math.Min(e, i + 1) - System.Math.Max(l, i)) * (System.Math.Min(u, j + 1) - System.Math.Max(t, j)); if (k <= 0) continue;
        int p = (j * sw + i) * 4; double v = s[p + 3] >= 250 ? 1 : s[p + 3] / 255.0; n += k; a += v * k; b += s[p] * v * k; g += s[p + 1] * v * k; r += s[p + 2] * v * k; }
      int q = (y * w + x) * 4; if (a > 0) { o[q] = (byte)(b / a + .5); o[q + 1] = (byte)(g / a + .5); o[q + 2] = (byte)(r / a + .5); } o[q + 3] = (byte)(a / n * 255 + .5);
    }
    return o;
  }
  // JPEG blurs hard edges, so the colours at the outline are continued into the see-through part
  public static bool Continue(byte[] p, int w, int h) {
    var done = new bool[w * h]; bool clear = false; for (int i = 0; i < w * h; i++) { done[i] = p[i * 4 + 3] > 127; if (p[i * 4 + 3] < 250) clear = true; }
    for (bool more = clear; more;) { more = false; var next = (bool[])done.Clone();
      for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { if (done[y * w + x]) continue; int r = 0, g = 0, b = 0, n = 0;
        for (int j = -1; j < 2; j++) for (int i = -1; i < 2; i++) { int u = x + i, v = y + j; if (u < 0 || v < 0 || u >= w || v >= h || !done[v * w + u]) continue; int q = (v * w + u) * 4; b += p[q]; g += p[q + 1]; r += p[q + 2]; n++; }
        if (n == 0) continue; int o = (y * w + x) * 4; p[o] = (byte)(b / n); p[o + 1] = (byte)(g / n); p[o + 2] = (byte)(r / n); next[y * w + x] = true; more = true; }
      done = next; }
    return clear;
  }
  public static byte[] Mask(byte[] p) { var o = new byte[p.Length / 4]; for (int i = 0; i < o.Length; i++) o[i] = p[i * 4 + 3]; return o; }
}
'@
$sw = $image.PixelWidth; $sh = $image.PixelHeight; if (-not $Crop) { $Crop = 0, 0, $sw, $sh }; if (-not $Height) { $Height = $Crop[3] }
$pixels = New-Object byte[] ($sw * $sh * 4); $image.CopyPixels($pixels, $sw * 4, 0)
$w = [int][Math]::Round($Crop[2] * $Height / $Crop[3])
$small = [PictureMaker]::Shrink($pixels, $sw, $Crop[0], $Crop[1], $Crop[2], $Crop[3], $w, $Height); $mask = [PictureMaker]::Mask($small); $clear = [PictureMaker]::Continue($small, $w, $Height)
function Save([string]$file, $format, [byte[]]$data, [int]$stride) {
  $e = New-Object Windows.Media.Imaging.JpegBitmapEncoder; $e.QualityLevel = $Quality
  $e.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create([Windows.Media.Imaging.BitmapSource]::Create($w, $Height, 96, 96, $format, $null, $data, $stride)))
  $s = [IO.File]::Create($file); $e.Save($s); $s.Close(); '{0}: {1} x {2}, {3:N1} KB' -f (Split-Path $file -Leaf), $w, $Height, ((Get-Item $file).Length / 1KB)
}
for ($i = 3; $i -lt $small.Length; $i += 4) { $small[$i] = 255 }
Save "$out\$Name.jpg" ([Windows.Media.PixelFormats]::Bgr32) $small ($w * 4)
if ($clear) { Save "$out\$Name-mask.jpg" ([Windows.Media.PixelFormats]::Gray8) $mask $w }
