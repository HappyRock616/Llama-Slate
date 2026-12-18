# Llama Slate marketing images for the README, built from screenshots of the app.
# Same look as the other Slate apps: navy gradient, orange accent, icon, big title, coloured pills.
# Usage: make-marketing.ps1 -Shots <screenshot folder> [-Out docs\images]
#   The folder needs real_01_dashboard.png, real_02_lower.png and real_04_tony_hindsight.png (scripts\snapshot.ps1).
param([Parameter(Mandatory)] [string] $Shots, [string] $Out)
$ErrorActionPreference = 'Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..')
if (-not $Out) { $Out = Join-Path $root 'docs\images' }
New-Item -ItemType Directory -Force -Path $Out | Out-Null
$icon = Join-Path $root 'branding\llamaslate-icon-1024.png'

function Shot([string] $name) {
    $f = Join-Path $Shots $name
    if (-not (Test-Path $f)) { throw "missing screenshot $f" }
    return $f
}

Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Drawing.Text;

public static class Art
{
    public static readonly Color Top    = ColorTranslator.FromHtml("#162c48");
    public static readonly Color Bottom = ColorTranslator.FromHtml("#091321");
    public static readonly Color Accent = ColorTranslator.FromHtml("#FF8A1F");
    public static readonly Color Text   = ColorTranslator.FromHtml("#F1EFE8");
    public static readonly Color Muted  = ColorTranslator.FromHtml("#9DB4CF");

    public static Bitmap Canvas(int w, int h, out Graphics g)
    {
        var b = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        g = Graphics.FromImage(b);
        g.SmoothingMode = SmoothingMode.AntiAlias;
        g.InterpolationMode = InterpolationMode.HighQualityBicubic;
        g.PixelOffsetMode = PixelOffsetMode.HighQuality;
        g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit;
        using (var br = new LinearGradientBrush(new Rectangle(0, 0, w, h), Top, Bottom, 90f))
            g.FillRectangle(br, 0, 0, w, h);
        // soft orange glow in a corner, like light from the case
        using (var path = new GraphicsPath())
        {
            path.AddEllipse(w - h * 0.9f, -h * 0.5f, h * 1.6f, h * 1.3f);
            using (var pg = new PathGradientBrush(path))
            {
                pg.CenterColor = Color.FromArgb(46, Accent);
                pg.SurroundColors = new[] { Color.FromArgb(0, Accent) };
                g.FillPath(pg, path);
            }
        }
        return b;
    }

    public static GraphicsPath Round(RectangleF r, float rad)
    {
        var p = new GraphicsPath();
        float d = rad * 2;
        p.AddArc(r.X, r.Y, d, d, 180, 90);
        p.AddArc(r.Right - d, r.Y, d, d, 270, 90);
        p.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90);
        p.AddArc(r.X, r.Bottom - d, d, d, 90, 90);
        p.CloseFigure();
        return p;
    }

    // A screenshot as an app window: rounded corners, thin border and a soft shadow
    public static void Window(Graphics g, string file, RectangleF dst, RectangleF? crop = null)
    {
        using (var img = Image.FromFile(file))
        {
            RectangleF src = crop ?? new RectangleF(0, 0, img.Width, img.Height);
            float rad = 14;
            for (int i = 12; i >= 1; i--)
            {
                var sr = new RectangleF(dst.X - i + 6, dst.Y - i + 14, dst.Width + i * 2, dst.Height + i * 2);
                using (var sp = Round(sr, rad + i))
                using (var sb = new SolidBrush(Color.FromArgb(9, 0, 0, 0)))
                    g.FillPath(sb, sp);
            }
            using (var clip = Round(dst, rad))
            {
                var state = g.Save();
                g.SetClip(clip);
                g.DrawImage(img, dst, src, GraphicsUnit.Pixel);
                g.Restore(state);
                using (var pen = new Pen(Color.FromArgb(90, 255, 255, 255), 1.5f))
                    g.DrawPath(pen, clip);
            }
        }
    }

    public static void Icon(Graphics g, string file, float x, float y, float size)
    {
        using (var img = Image.FromFile(file))
            g.DrawImage(img, x, y, size, size);
    }

    public static float Say(Graphics g, string text, float x, float y, float size, Color c, bool bold, float width = 2000)
    {
        using (var f = new Font(bold ? "Segoe UI Semibold" : "Segoe UI", size, GraphicsUnit.Pixel))
        using (var b = new SolidBrush(c))
        {
            var fmt = new StringFormat();
            var sz = g.MeasureString(text, f, (int)width, fmt);
            g.DrawString(text, f, b, new RectangleF(x, y, width, sz.Height + 4), fmt);
            return sz.Height;
        }
    }

    // A rounded pill with a coloured dot; returns its width
    public static float Pill(Graphics g, string text, float x, float y, Color c)
    {
        using (var f = new Font("Segoe UI Semibold", 19, GraphicsUnit.Pixel))
        {
            var sz = g.MeasureString(text, f);
            var r = new RectangleF(x, y, sz.Width + 46, 40);
            using (var p = Round(r, 20))
            using (var fill = new SolidBrush(Color.FromArgb(48, c)))
            using (var pen = new Pen(Color.FromArgb(200, c), 1.5f))
            {
                g.FillPath(fill, p);
                g.DrawPath(pen, p);
            }
            using (var dot = new SolidBrush(c)) g.FillEllipse(dot, x + 16, y + 14, 12, 12);
            using (var tb = new SolidBrush(Text)) g.DrawString(text, f, tb, x + 34, y + 8);
            return r.Width;
        }
    }

    public static void Dots(Graphics g, string[] colors, float x, float y, float d)
    {
        for (int i = 0; i < colors.Length; i++)
            using (var b = new SolidBrush(ColorTranslator.FromHtml(colors[i])))
            {
                g.FillEllipse(b, x + i * (d + 5), y, d, d);
                using (var pen = new Pen(Color.FromArgb(120, 0, 0, 0), 1)) g.DrawEllipse(pen, x + i * (d + 5), y, d, d);
            }
    }

    public static void Save(Bitmap b, Graphics g, string file)
    {
        g.Dispose();
        b.Save(file, ImageFormat.Png);
        b.Dispose();
    }
}
"@

$C = { param($h) [System.Drawing.ColorTranslator]::FromHtml($h) }
$dash  = Shot 'real_01_dashboard.png'
$lower = Shot 'real_02_lower.png'
$check = Shot 'real_04_tony_hindsight.png'

# ------------------------------------------------------------------ 1. banner
$g = $null
$b = [Art]::Canvas(1600, 800, [ref]$g)
[Art]::Icon($g, $icon, 90, 110, 150)
[Art]::Say($g, 'Llama Slate', 84, 280, 88, [Art]::Text, $true) | Out-Null
[Art]::Say($g, "Your local llama.cpp,`nat a glance.", 90, 400, 40, [Art]::Accent, $true, 640) | Out-Null
[Art]::Say($g, 'A control panel for Windows  ·  free and open source', 92, 516, 22, [Art]::Muted, $false) | Out-Null
$x = 90; $y = 586
foreach ($p in @(@('Live slots', '#FF8A1F'), @('Tokens/s graphs', '#4DABF7'), @('GPU & VRAM', '#2E9E5B'))) {
    $x += [Art]::Pill($g, $p[0], $x, $y, (& $C $p[1])) + 12
}
$x = 90; $y = 638
foreach ($p in @(@('One-click restart', '#BD93F9'), @('Settings check', '#19D3C5'))) {
    $x += [Art]::Pill($g, $p[0], $x, $y, (& $C $p[1])) + 12
}
# three windows, the dashboard in front
[Art]::Window($g, $check, (New-Object System.Drawing.RectangleF 1220, 60, 300, 586))
[Art]::Window($g, $lower, (New-Object System.Drawing.RectangleF 760, 150, 300, 586))
[Art]::Window($g, $dash,  (New-Object System.Drawing.RectangleF 960, 100, 330, 645))
[Art]::Save($b, $g, (Join-Path $Out 'banner.png'))

# ------------------------------------------------------------------ 2. screens
$g = $null
$b = [Art]::Canvas(1600, 1080, [ref]$g)
[Art]::Say($g, 'Everything llama.cpp is doing, in one corner', 80, 50, 52, [Art]::Text, $true) | Out-Null
$cap = @(
    @($dash,  'Model and slots',  'What is loaded, who is using each slot, live tokens/s and context.'),
    @($lower, 'GPU and controls', 'VRAM, load, power and temperature. Restart, stop or unload, with a confirm step.'),
    @($check, 'Settings check',   'Your clients checked against the preset: model, context, slot, reasoning.')
)
$x = 80
foreach ($c in $cap) {
    [Art]::Say($g, $c[1], $x, 150, 28, [Art]::Accent, $true, 440) | Out-Null
    [Art]::Say($g, $c[2], $x, 192, 19, [Art]::Muted, $false, 420) | Out-Null
    [Art]::Window($g, $c[0], (New-Object System.Drawing.RectangleF $x, 270, 400, 782))
    $x += 500
}
[Art]::Save($b, $g, (Join-Path $Out 'screens.png'))
Write-Output "Wrote banner.png and screens.png to $Out"
