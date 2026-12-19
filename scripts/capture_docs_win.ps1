# Capture real live Windows Win32 + DWM HWND screenshots for upkit Docs v2.
# Runs on win-runner (Windows Desktop GUI Session 1).
$ErrorActionPreference = "Stop"

$RootDir = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
Set-Location $RootDir

$ShotDir = Join-Path $env:TEMP "upkit_docs_win"
$OutDir = Join-Path $RootDir "website\public\images\captures"
New-Item -ItemType Directory -Force -Path $ShotDir | Out-Null
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $RootDir "dist") | Out-Null

Write-Host "[docs-win] compiling examples/docs_capture_win.up..."
$ExePath = Join-Path $RootDir "dist\docs_capture_win.exe"
up build -O2 --no-cache -o $ExePath examples/docs_capture_win.up
if ($LASTEXITCODE -ne 0) { throw "up build failed" }

Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
using System.Drawing;
using System.Drawing.Imaging;

public static class WinCapHelper {
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT { public int Left, Top, Right, Bottom; }

    [DllImport("dwmapi.dll")]
    public static extern int DwmGetWindowAttribute(IntPtr hwnd, int dwAttribute, out RECT pvAttribute, int cbAttribute);

    [DllImport("user32.dll")]
    public static extern bool GetWindowRect(IntPtr hwnd, out RECT lpRect);

    [DllImport("user32.dll")]
    public static extern bool SetForegroundWindow(IntPtr hwnd);

    [DllImport("user32.dll")]
    public static extern bool PrintWindow(IntPtr hwnd, IntPtr hdcBlt, uint nFlags);

    public static bool CaptureHwnd(IntPtr hwnd, string outPath) {
        if (hwnd == IntPtr.Zero) return false;
        SetForegroundWindow(hwnd);
        System.Threading.Thread.Sleep(250);
        RECT rc;
        if (!GetWindowRect(hwnd, out rc)) return false;
        int w = rc.Right - rc.Left;
        int h = rc.Bottom - rc.Top;
        if (w < 200 || h < 150) return false;
        using (Bitmap bmp = new Bitmap(w, h, PixelFormat.Format32bppArgb)) {
            bool ok = false;
            using (Graphics g = Graphics.FromImage(bmp)) {
                IntPtr hdc = g.GetHdc();
                try {
                    ok = PrintWindow(hwnd, hdc, 2);
                    if (!ok) ok = PrintWindow(hwnd, hdc, 0);
                } finally {
                    g.ReleaseHdc(hdc);
                }
            }
            if (!ok) {
                using (Graphics g2 = Graphics.FromImage(bmp)) {
                    g2.CopyFromScreen(rc.Left, rc.Top, 0, 0, new Size(w, h), CopyPixelOperation.SourceCopy);
                }
            }
            bmp.Save(outPath, ImageFormat.Png);
        }
        return true;
    }
}
"@

$Scenes = @("sample_app", "sample_selected", "flexbox", "grid", "splits", "virtual", "widgets", "forms", "palette", "themes", "media", "a11y")
$Modes = @("dark", "light")

foreach ($mode in $Modes) {
    foreach ($scene in $Scenes) {
        $outPng = Join-Path $ShotDir "win_${scene}_${mode}.png"
        if (Test-Path $outPng) { Remove-Item $outPng -Force }
        $proc = Start-Process -FilePath $ExePath -ArgumentList @($scene, $mode, "5000") -PassThru
        $hwnd = [IntPtr]::Zero
        for ($i = 0; $i -lt 50; $i++) {
            Start-Sleep -Milliseconds 100
            $proc.Refresh()
            if ($proc.MainWindowHandle -ne [IntPtr]::Zero) {
                $hwnd = $proc.MainWindowHandle
                break
            }
        }
        if ($hwnd -eq [IntPtr]::Zero) {
            Write-Error "Failed to get HWND for $scene $mode"
        }
        Start-Sleep -Milliseconds 450
        $ok = [WinCapHelper]::CaptureHwnd($hwnd, $outPng)
        if (-not $ok) {
            Write-Error "CaptureHwnd failed for $scene $mode"
        }
        try { $proc.WaitForExit(6000) | Out-Null } catch {}
        if (-not $proc.HasExited) { $proc.Kill() }
        Write-Host "  captured win_${scene}_${mode}.png"
    }
}

Write-Host "[docs-win] cropping header close-ups and converting to WebP..."
python -c @"
import os
from PIL import Image

shot_dir = r'$ShotDir'
out_dir = r'$OutDir'

for mode in ('dark', 'light'):
    src_sample = os.path.join(shot_dir, f'win_sample_app_{mode}.png')
    if os.path.exists(src_sample):
        im = Image.open(src_sample).convert('RGBA')
        crop_h = max(110, int(im.height * 0.205))
        hdr = im.crop((0, 0, im.width, crop_h))
        hdr.save(os.path.join(shot_dir, f'win_icon_header_{mode}.png'), 'PNG')

for fn in sorted(os.listdir(shot_dir)):
    if not fn.endswith('.png'):
        continue
    im = Image.open(os.path.join(shot_dir, fn)).convert('RGBA')
    out_path = os.path.join(out_dir, fn[:-4] + '.webp')
    im.save(out_path, 'WEBP', quality=90, method=6)
    print(f'  wrote {out_path} ({im.width}x{im.height}, {os.path.getsize(out_path)} B)')
"@

Remove-Item -Force -ErrorAction SilentlyContinue $ExePath
Write-Host "[docs-win] DONE!"
