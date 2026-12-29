# Erzeugt tools\art\out\g3\T_GrassHeight.png: Hoehenfaktor der Rasenhalme in
# denselben Weltkoordinaten wie T_FieldMask (X -5376..5376, Y -4352..4352).
# Weiss = volle Hoehe, Schwarz = kein Halm (LED-Linien, Boost-Pads, Rampen).
Add-Type -AssemblyName System.Drawing
$ErrorActionPreference = "Stop"
$out = Join-Path $PSScriptRoot "out\g3"
$cfg = Get-Content (Join-Path $PSScriptRoot "..\..\Source\Blechfussball\BFConfig.h") -Raw
$pads = [regex]::Matches($cfg, '\{\s*(-?[\d.]+)f?(?:\s*\*\s*ArenaHorizontalScale)?\s*,\s*(-?[\d.]+)f?(?:\s*\*\s*ArenaHorizontalScale)?\s*,\s*(true|false)\s*\}')
if ($pads.Count -ne 34) { throw "34 Boost-Pads erwartet, gefunden: $($pads.Count)" }

Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System; using System.Drawing; using System.Drawing.Imaging; using System.Runtime.InteropServices;
public static class GrassHeight {
  static float[] Blur(float[] s, int w, int h, int r, bool horizontal) {
    var o = new float[s.Length]; int n = horizontal ? w : h, m = horizontal ? h : w, step = horizontal ? 1 : w, line = horizontal ? w : 1;
    for (int j = 0; j < m; j++) { double sum = 0; int b = j * line;
      for (int k = -r; k <= r; k++) sum += s[b + Math.Min(n - 1, Math.Max(0, k)) * step];
      for (int k = 0; k < n; k++) { o[b + k * step] = (float)(sum / (2 * r + 1)); sum += s[b + Math.Min(n - 1, k + r + 1) * step] - s[b + Math.Max(0, k - r) * step]; } }
    return o;
  }
  // Abstand zur Wand nach innen (BFConfig: Feld 5120x4096, 45-Grad-Ecken
  // |x|+|y| = 8064, Uebergangsradius 900) fuer den ersten Quadranten.
  static float Segment(float x, float y, float x0, float y0, float x1, float y1) {
    float dx = x1 - x0, dy = y1 - y0, t = Math.Max(0f, Math.Min(1f, ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy)));
    float ex = x - x0 - t * dx, ey = y - y0 - t * dy; return (float)Math.Sqrt(ex * ex + ey * ey);
  }
  static float WallDistance(float x, float y) {
    float c = 6791.21f, inner = Math.Max(Math.Max(x - 4220f, y - 3196f), (x + y - c) / 1.41421356f);
    if (inner <= 0f) return 900f - inner;
    return 900f - Math.Min(Segment(x, y, 0f, 3196f, 3595.21f, 3196f), Math.Min(Segment(x, y, 3595.21f, 3196f, 4220f, 2571.21f), Segment(x, y, 4220f, 2571.21f, 4220f, 0f)));
  }
  public static void Run(string led, string dst, float[] pads) {
    using (var src = new Bitmap(led)) {
      int w = src.Width, h = src.Height; var r = new Rectangle(0, 0, w, h);
      var d = src.LockBits(r, ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
      var a = new byte[d.Stride * h]; Marshal.Copy(d.Scan0, a, 0, a.Length); src.UnlockBits(d);
      using (var o = new Bitmap(w, h, PixelFormat.Format32bppArgb)) {
        var e = o.LockBits(r, ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb); var b = new byte[e.Stride * h];
        // Neben den Linien werden die Halme kuerzer (Weichzeichner ca. 42 uu),
        // sonst verdecken sie die Linien aus flachem Winkel.
        var soft = new float[w * h]; for (int i = 0; i < soft.Length; i++) soft[i] = a[(i / w) * d.Stride + (i % w) * 4 + 3] / 255f;
        soft = Blur(Blur(soft, w, h, 14, true), w, h, 14, false);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
          int i = y * d.Stride + x * 4;
          float X = -5376f + (x + 0.5f) * 10752f / w, Y = -4352f + (y + 0.5f) * 8704f / h, ax = Math.Abs(X), ay = Math.Abs(Y);
          float v = a[i + 3] > 40 ? 0f : Math.Max(0f, 1f - 2.2f * soft[y * w + x]);
          if (!(ay < 770f && ax > 4600f)) v *= Math.Min(1f, Math.Max(0f, (WallDistance(ax, ay) - 262f) / 30f));
          for (int p = 0; p < pads.Length; p += 3) {
            float dx = X - pads[p], dy = Y - pads[p + 1];
            if (dx * dx + dy * dy < pads[p + 2] * pads[p + 2]) v = 0f;
          }
          byte c = (byte)(v * 255f); b[i] = b[i + 1] = b[i + 2] = c; b[i + 3] = 255;
        }
        Marshal.Copy(b, 0, e.Scan0, b.Length); o.UnlockBits(e); o.Save(dst, ImageFormat.Png);
      }
    }
  }
}
"@
$inv = [Globalization.CultureInfo]::InvariantCulture
# Radien: Gehaeuse aus BFArena.cpp (gross 88*1.48, klein 49.6*1.55) plus Rand.
[float[]]$list = foreach ($m in $pads) {
    [float]::Parse($m.Groups[1].Value, $inv); [float]::Parse($m.Groups[2].Value, $inv)
    if ($m.Groups[3].Value -eq "true") { 136 } else { 82 }
}
[GrassHeight]::Run((Join-Path $out "T_FieldLed.png"), (Join-Path $out "T_GrassHeight.png"), $list)
Write-Host "GRASSHEIGHT OK"
