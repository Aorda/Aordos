# Turns Source Code Pro (SIL Open Font License) into the bitmap font "Aordos Mono" for the firmware.
# Usage: powershell -ExecutionPolicy Bypass -File tools\make-font.ps1 [-Font C:\Windows\Fonts\SourceCodePro-Semibold.ttf]
param([string]$Font = 'C:\Windows\Fonts\SourceCodePro-Semibold.ttf')
$ErrorActionPreference = 'Stop'
$out = Join-Path $PSScriptRoot '..\firmware\aordos\src\core\font_data.h'
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System; using System.Drawing; using System.Drawing.Drawing2D; using System.Drawing.Text; using System.Collections.Generic; using System.Text; using System.Globalization;
public static class FontMaker {
  // Glyphs are stored column by column, each from bottom to top, because that is how the GIGA's screen memory runs.
  public static string Make(string file, string name, int em, int[] codes) {
    var pc = new PrivateFontCollection(); pc.AddFontFile(file); var fam = pc.Families[0];
    var style = fam.IsStyleAvailable(FontStyle.Regular) ? FontStyle.Regular : FontStyle.Bold;
    double unit = (double)em / fam.GetEmHeight(style); int ascent = (int)Math.Ceiling(fam.GetCellAscent(style) * unit), height = ascent + (int)Math.Ceiling(fam.GetCellDescent(style) * unit);
    int advance = (int)Math.Round(em * 0.6), M = em; const int SS = 8;
    var bits = new List<byte>(); var table = new StringBuilder(); Array.Sort(codes);
    foreach (int code in codes) {
      int W = advance + 2 * M, H = height + 2 * M; var cover = new int[W, H];
      using (var bmp = new Bitmap(W * SS, H * SS)) using (var g = Graphics.FromImage(bmp)) using (var path = new GraphicsPath()) {
        g.Clear(Color.Black); g.SmoothingMode = SmoothingMode.None;
        path.AddString(((char)code).ToString(), fam, (int)style, em * SS, new PointF(M * SS, M * SS), StringFormat.GenericTypographic); g.FillPath(Brushes.White, path);
        var d = bmp.LockBits(new Rectangle(0, 0, W * SS, H * SS), System.Drawing.Imaging.ImageLockMode.ReadOnly, System.Drawing.Imaging.PixelFormat.Format32bppArgb);
        var raw = new byte[d.Stride * H * SS]; System.Runtime.InteropServices.Marshal.Copy(d.Scan0, raw, 0, raw.Length); bmp.UnlockBits(d);
        for (int y = 0; y < H * SS; y++) for (int x = 0; x < W * SS; x++) if (raw[y * d.Stride + x * 4] > 127) cover[x / SS, y / SS]++;
      }
      int x0 = W, x1 = -1, y0 = H, y1 = -1;
      for (int x = 0; x < W; x++) for (int y = 0; y < H; y++) if ((cover[x, y] * 15 + SS * SS / 2) / (SS * SS) > 0) { x0 = Math.Min(x0, x); x1 = Math.Max(x1, x); y0 = Math.Min(y0, y); y1 = Math.Max(y1, y); }
      int offset = bits.Count, w = 0, h = 0; if (x1 >= 0) { w = x1 - x0 + 1; h = y1 - y0 + 1; int n = 0, hold = 0;
        for (int x = x0; x <= x1; x++) for (int y = y1; y >= y0; y--) { int v = (cover[x, y] * 15 + SS * SS / 2) / (SS * SS); if ((n++ & 1) == 0) hold = v; else bits.Add((byte)(hold | v << 4)); }
        if ((n & 1) == 1) bits.Add((byte)hold); } else { x0 = M; y0 = M; }
      table.AppendFormat("{{{0},{1},{2},{3},{4},{5}}},", code, offset, x0 - M, y0 - M, w, h);
    }
    var s = new StringBuilder(); s.AppendFormat("static const uint8_t {0}_BITS[] = {{", name);
    for (int i = 0; i < bits.Count; i++) { if (i % 64 == 0) s.Append('\n'); s.Append(bits[i]).Append(','); }
    s.AppendFormat("}};\nstatic const Glyph {0}_GLYPHS[] = {{{1}}};\nstatic const Font {0} = {{{2}, {3}, {4}, {0}_GLYPHS, {0}_BITS}};\n", name, table, codes.Length, advance, height);
    Console.WriteLine("{0}: {1} characters, {2} px wide, {3} px high, {4} KB", name, codes.Length, advance, height, (bits.Count + codes.Length * 10) / 1024);
    return s.ToString();
  }
}
'@
$text = @(32..126) + @(160..255) + @(0x11E,0x11F,0x130,0x131,0x15E,0x15F,0x2013,0x2014,0x2018,0x2019,0x201C,0x201D,0x2022,0x2026,0x20AC,0x2190,0x2191,0x2192,0x2193)
$digits = @(32,45,46,58) + @(48..57)
$head = "// Made by tools/make-font.ps1 from Source Code Pro, (c) 2010-2020 Adobe, with Reserved Font Name 'Source'.`n// SIL Open Font License 1.1, see firmware/aordos/OFL.txt. This changed version is called Aordos Mono.`n#pragma once`n"
$body = [FontMaker]::Make($Font,'FONT_SMALL',20,$text) + [FontMaker]::Make($Font,'FONT_NORMAL',25,$text) + [FontMaker]::Make($Font,'FONT_LARGE',40,$text) + [FontMaker]::Make($Font,'FONT_HUGE',90,$digits)
[IO.File]::WriteAllText($out, $head + $body)
