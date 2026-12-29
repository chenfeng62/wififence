using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;
using System.Runtime.InteropServices;

public static class MakeIcon {
    static double Clamp(double v, double lo, double hi) {
        return v < lo ? lo : (v > hi ? hi : v);
    }

    static double Smoothstep(double e0, double e1, double x) {
        double t = Clamp((x - e0) / (e1 - e0), 0.0, 1.0);
        return t * t * (3.0 - 2.0 * t);
    }

    static double RoundedRectSdf(double px, double py, double cx, double cy, double hw, double hh, double r) {
        double dx = Math.Abs(px - cx) - hw + r;
        double dy = Math.Abs(py - cy) - hh + r;
        double ox = Math.Max(dx, 0.0);
        double oy = Math.Max(dy, 0.0);
        return Math.Sqrt(ox * ox + oy * oy) + Math.Min(Math.Max(dx, dy), 0.0) - r;
    }

    static void SampleBilinear(byte[] src, int sw, int sh, int stride, double sx, double sy,
                               out double b, out double g, out double r) {
        sx = Clamp(sx, 0.0, sw - 1.001);
        sy = Clamp(sy, 0.0, sh - 1.001);
        int x0 = (int)sx;
        int y0 = (int)sy;
        int x1 = Math.Min(sw - 1, x0 + 1);
        int y1 = Math.Min(sh - 1, y0 + 1);
        double fx = sx - x0;
        double fy = sy - y0;

        int i00 = y0 * stride + x0 * 4;
        int i10 = y0 * stride + x1 * 4;
        int i01 = y1 * stride + x0 * 4;
        int i11 = y1 * stride + x1 * 4;

        double w00 = (1.0 - fx) * (1.0 - fy);
        double w10 = fx * (1.0 - fy);
        double w01 = (1.0 - fx) * fy;
        double w11 = fx * fy;

        b = src[i00]     * w00 + src[i10]     * w10 + src[i01]     * w01 + src[i11]     * w11;
        g = src[i00 + 1] * w00 + src[i10 + 1] * w10 + src[i01 + 1] * w01 + src[i11 + 1] * w11;
        r = src[i00 + 2] * w00 + src[i10 + 2] * w10 + src[i01 + 2] * w01 + src[i11 + 2] * w11;
    }

    static Bitmap BuildMaster1024(string srcPath) {
        const int DST = 1024;
        const double dstCx = 512.0, dstCy = 512.0, dstH = 492.0, dstR = 186.0;
        // Measured exact inset squircle bounds in 2000x2000 source image (excludes drop shadow)
        const double srcCx = 1000.0, srcCy = 1000.0, srcHw = 679.0, srcHh = 687.0;

        byte[] srcBuf;
        int sw, sh, sStride;
        using (var raw = new Bitmap(srcPath))
        using (var srcBmp = new Bitmap(raw.Width, raw.Height, PixelFormat.Format32bppArgb)) {
            using (var g = Graphics.FromImage(srcBmp)) {
                g.DrawImage(raw, 0, 0, raw.Width, raw.Height);
            }
            sw = srcBmp.Width;
            sh = srcBmp.Height;
            var sd = srcBmp.LockBits(new Rectangle(0, 0, sw, sh), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            sStride = Math.Abs(sd.Stride);
            srcBuf = new byte[sStride * sh];
            Marshal.Copy(sd.Scan0, srcBuf, 0, srcBuf.Length);
            srcBmp.UnlockBits(sd);
        }

        var dst = new Bitmap(DST, DST, PixelFormat.Format32bppArgb);
        var dd = dst.LockBits(new Rectangle(0, 0, DST, DST), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
        int dStride = Math.Abs(dd.Stride);
        byte[] dstBuf = new byte[dStride * DST];

        for (int y = 0; y < DST; y++) {
            for (int x = 0; x < DST; x++) {
                // 4x4 supersampled anti-aliased squircle mask
                double alphaAcc = 0.0;
                for (int sy = 0; sy < 4; sy++) {
                    double py = y + (sy + 0.5) * 0.25;
                    for (int sx = 0; sx < 4; sx++) {
                        double px = x + (sx + 0.5) * 0.25;
                        double sdVal = RoundedRectSdf(px, py, dstCx, dstCy, dstH, dstH, dstR);
                        alphaAcc += 1.0 - Smoothstep(-0.8, 0.8, sdVal);
                    }
                }
                double a = alphaAcc / 16.0;
                int idx = y * dStride + x * 4;
                if (a <= 0.002) {
                    dstBuf[idx] = 0;
                    dstBuf[idx + 1] = 0;
                    dstBuf[idx + 2] = 0;
                    dstBuf[idx + 3] = 0;
                    continue;
                }

                double cx = x + 0.5;
                double cy = y + 0.5;
                double nx = (cx - dstCx) / dstH;
                double ny = (cy - dstCy) / dstH;
                double srcX = srcCx + nx * srcHw;
                double srcY = srcCy + ny * srcHh;

                double b, g, r;
                SampleBilinear(srcBuf, sw, sh, sStride, srcX, srcY, out b, out g, out r);

                // Subtle 1.5px inner border slate blend so light edges stay crisp on white backgrounds
                double sdCenter = RoundedRectSdf(cx, cy, dstCx, dstCy, dstH, dstH, dstR);
                if (sdCenter >= -2.0 && sdCenter <= 0.0) {
                    double blend = 0.25 * (1.0 - Smoothstep(-2.0, -0.2, -sdCenter));
                    // Stronger right at the outer edge (-0.2 .. 0.0)
                    blend = 0.25 * Smoothstep(-2.0, -0.3, sdCenter);
                    r = r * (1.0 - blend) + 178.0 * blend;
                    g = g * (1.0 - blend) + 194.0 * blend;
                    b = b * (1.0 - blend) + 206.0 * blend;
                }

                dstBuf[idx]     = (byte)Math.Round(Clamp(b, 0.0, 255.0));
                dstBuf[idx + 1] = (byte)Math.Round(Clamp(g, 0.0, 255.0));
                dstBuf[idx + 2] = (byte)Math.Round(Clamp(r, 0.0, 255.0));
                dstBuf[idx + 3] = (byte)Math.Round(Clamp(a * 255.0, 0.0, 255.0));
            }
        }

        Marshal.Copy(dstBuf, 0, dd.Scan0, dstBuf.Length);
        dst.UnlockBits(dd);
        return dst;
    }

    static Bitmap ResizeStep(Bitmap src, int w, int h) {
        var dst = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        using (var g = Graphics.FromImage(dst))
        using (var ia = new ImageAttributes()) {
            ia.SetWrapMode(WrapMode.TileFlipXY);
            g.Clear(Color.Transparent);
            g.CompositingMode = CompositingMode.SourceCopy;
            g.CompositingQuality = CompositingQuality.HighQuality;
            g.InterpolationMode = InterpolationMode.HighQualityBicubic;
            g.SmoothingMode = SmoothingMode.HighQuality;
            g.PixelOffsetMode = PixelOffsetMode.HighQuality;
            g.DrawImage(src, new Rectangle(0, 0, w, h), 0, 0, src.Width, src.Height, GraphicsUnit.Pixel, ia);
        }
        return dst;
    }

    static byte[] EncodeDibFrame(Bitmap bmp) {
        int s = bmp.Width;
        var bd = bmp.LockBits(new Rectangle(0, 0, s, s), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
        int stride = Math.Abs(bd.Stride);
        byte[] topDown = new byte[stride * s];
        Marshal.Copy(bd.Scan0, topDown, 0, topDown.Length);
        bmp.UnlockBits(bd);

        byte[] bgra = new byte[s * s * 4];
        int rowBytes = ((s + 31) / 32) * 4;
        byte[] andMask = new byte[s * rowBytes];

        for (int y = 0; y < s; y++) {
            int srcY = s - 1 - y; // bottom-up DIB
            for (int x = 0; x < s; x++) {
                int si = srcY * stride + x * 4;
                int di = (y * s + x) * 4;
                byte bb = topDown[si];
                byte gg = topDown[si + 1];
                byte rr = topDown[si + 2];
                byte aa = topDown[si + 3];
                bgra[di] = bb;
                bgra[di + 1] = gg;
                bgra[di + 2] = rr;
                bgra[di + 3] = aa;
                if (aa < 16) {
                    andMask[y * rowBytes + (x / 8)] |= (byte)(0x80 >> (x % 8));
                }
            }
        }

        using (var ms = new MemoryStream())
        using (var bw = new BinaryWriter(ms)) {
            bw.Write((uint)40);
            bw.Write(s);
            bw.Write(s * 2);
            bw.Write((ushort)1);
            bw.Write((ushort)32);
            bw.Write((uint)0);
            bw.Write((uint)(bgra.Length + andMask.Length));
            bw.Write((uint)0);
            bw.Write((uint)0);
            bw.Write((uint)0);
            bw.Write((uint)0);
            bw.Write(bgra);
            bw.Write(andMask);
            return ms.ToArray();
        }
    }

    static byte[] EncodePngFrame(Bitmap bmp) {
        using (var ms = new MemoryStream()) {
            bmp.Save(ms, ImageFormat.Png);
            return ms.ToArray();
        }
    }

    static void WritePreview(string path, Bitmap b256, Bitmap b64, Bitmap b32, Bitmap b16) {
        const int W = 460, H = 300;
        using (var canvas = new Bitmap(W, H, PixelFormat.Format32bppArgb))
        using (var g = Graphics.FromImage(canvas)) {
            g.InterpolationMode = InterpolationMode.NearestNeighbor;
            g.PixelOffsetMode = PixelOffsetMode.Half;
            int cell = 12;
            for (int y = 0; y < H; y += cell) {
                for (int x = 0; x < W; x += cell) {
                    bool darkHalf = (x >= W / 2);
                    bool odd = (((x / cell) + (y / cell)) & 1) == 1;
                    Color c;
                    if (!darkHalf) c = odd ? Color.FromArgb(240, 240, 240) : Color.FromArgb(255, 255, 255);
                    else           c = odd ? Color.FromArgb(30, 34, 42)    : Color.FromArgb(44, 49, 58);
                    using (var br = new SolidBrush(c)) g.FillRectangle(br, x, y, cell, cell);
                }
            }
            // Centered 256x256 spanning both light/dark halves to clearly show transparent corners
            g.CompositingMode = CompositingMode.SourceOver;
            g.InterpolationMode = InterpolationMode.HighQualityBicubic;
            g.DrawImage(b256, (W - 200) / 2, 16, 200, 200);

            // Bottom row: 64, 32, 16 on both light & dark halves
            g.InterpolationMode = InterpolationMode.NearestNeighbor;
            g.DrawImage(b64, 24,  228, 64, 64);
            g.DrawImage(b32, 108, 244, 32, 32);
            g.DrawImage(b16, 160, 252, 16, 16);

            g.DrawImage(b64, 254, 228, 64, 64);
            g.DrawImage(b32, 338, 244, 32, 32);
            g.DrawImage(b16, 390, 252, 16, 16);

            canvas.Save(path, ImageFormat.Png);
        }
    }

    public static void Main(string[] args) {
        string srcPath = args.Length > 0 ? args[0] : @"c:\Code\1\temp\icon_source.jpg";
        string icoPath = args.Length > 1 ? args[1] : @"c:\Code\1\temp\app.ico";
        string prevPath = args.Length > 2 ? args[2] : @"c:\Code\1\temp\icon_preview.png";

        using (var b1024 = BuildMaster1024(srcPath))
        using (var b512  = ResizeStep(b1024, 512, 512))
        using (var b256  = ResizeStep(b512,  256, 256))
        using (var b128  = ResizeStep(b256,  128, 128))
        using (var b64   = ResizeStep(b128,  64,  64))
        using (var b48   = ResizeStep(b128,  48,  48))
        using (var b32   = ResizeStep(b64,   32,  32))
        using (var b24   = ResizeStep(b48,   24,  24))
        using (var b16   = ResizeStep(b32,   16,  16)) {
            int[] sizes = new int[] { 16, 24, 32, 48, 64, 256 };
            byte[][] frames = new byte[][] {
                EncodeDibFrame(b16),
                EncodeDibFrame(b24),
                EncodeDibFrame(b32),
                EncodeDibFrame(b48),
                EncodeDibFrame(b64),
                EncodePngFrame(b256)
            };

            using (var fs = File.Create(icoPath))
            using (var bw = new BinaryWriter(fs)) {
                bw.Write((ushort)0);
                bw.Write((ushort)1);
                bw.Write((ushort)sizes.Length);
                uint offset = (uint)(6 + 16 * sizes.Length);
                for (int i = 0; i < sizes.Length; i++) {
                    byte dim = sizes[i] >= 256 ? (byte)0 : (byte)sizes[i];
                    bw.Write(dim);
                    bw.Write(dim);
                    bw.Write((byte)0);
                    bw.Write((byte)0);
                    bw.Write((ushort)1);
                    bw.Write((ushort)32);
                    bw.Write((uint)frames[i].Length);
                    bw.Write(offset);
                    offset += (uint)frames[i].Length;
                }
                for (int i = 0; i < frames.Length; i++) {
                    bw.Write(frames[i]);
                }
            }

            WritePreview(prevPath, b256, b64, b32, b16);
            Console.WriteLine("Generated " + icoPath + " (" + new FileInfo(icoPath).Length + " bytes)");
            for (int i = 0; i < sizes.Length; i++) {
                Console.WriteLine("  Frame " + sizes[i] + "x" + sizes[i] + ": " + frames[i].Length + " bytes");
            }
            Console.WriteLine("Generated preview " + prevPath);
        }
    }
}
