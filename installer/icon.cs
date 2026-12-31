// Draws the installers' icon (the logo: two horseshoes hooked into each other): icon.exe OUT.ico
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;

namespace H3Coop
{
    static class IconMaker
    {
        // One horseshoe in a square of 256 (x, y, x, y ...), and its nail holes. The other one is the same, turned half round.
        static readonly float[] Shoe = {
            150.3f, 149.9f, 149.5f, 148.3f, 145.9f, 141.7f, 140.7f, 132.7f, 136.0f, 125.4f, 130.1f, 117.5f, 124.6f, 111.2f, 117.9f, 104.8f, 112.0f, 100.2f,
            104.9f, 96.0f, 97.8f, 93.3f, 91.0f, 92.0f, 83.4f, 92.2f, 77.2f, 93.8f, 71.5f, 96.6f, 66.7f, 100.5f, 62.3f, 106.1f, 59.7f, 111.8f, 58.3f, 118.1f,
            58.2f, 124.8f, 59.9f, 132.7f, 62.8f, 139.7f, 66.5f, 145.8f, 71.9f, 152.7f, 78.5f, 159.3f, 84.8f, 164.7f, 92.8f, 170.5f, 100.1f, 175.2f, 109.1f,
            180.3f, 114.8f, 183.3f, 116.1f, 184.0f, 118.4f, 186.7f, 118.2f, 190.1f, 112.7f, 202.0f, 110.1f, 204.4f, 106.7f, 204.4f, 105.3f, 203.8f, 99.0f, 201.3f,
            88.7f, 196.8f, 79.6f, 192.2f, 69.5f, 186.3f, 60.9f, 180.2f, 51.7f, 172.3f, 43.3f, 163.3f, 36.9f, 154.2f, 31.3f, 142.6f, 27.6f, 128.6f, 27.2f, 115.3f,
            29.6f, 102.2f, 35.0f, 89.9f, 44.0f, 78.1f, 54.6f, 69.7f, 66.6f, 64.0f, 79.7f, 61.1f, 94.4f, 61.3f, 107.2f, 64.4f, 118.9f, 69.7f, 129.3f, 76.8f,
            137.4f, 84.2f, 145.4f, 93.3f, 151.6f, 101.8f, 157.7f, 111.9f, 162.4f, 121.0f, 167.0f, 131.4f, 170.0f, 138.7f, 170.6f, 140.4f, 170.7f, 143.9f, 168.3f,
            146.4f, 156.4f, 151.9f, 152.9f, 152.1f };
        static readonly float[][] Nails = {
            new float[] { 143.1f, 118.4f, 144.1f, 119.0f, 145.3f, 118.8f, 147.8f, 117.0f, 148.5f, 116.0f, 148.2f, 114.9f, 143.0f, 107.2f, 142.0f, 106.5f, 140.8f, 106.8f, 138.3f, 108.5f, 137.6f, 109.5f, 137.8f, 110.7f },
            new float[] { 130.5f, 101.7f, 131.7f, 102.2f, 132.7f, 101.7f, 134.9f, 99.5f, 135.4f, 98.4f, 134.9f, 97.3f, 128.3f, 90.7f, 127.2f, 90.3f, 126.1f, 90.7f, 123.9f, 92.9f, 123.5f, 94.0f, 123.9f, 95.1f },
            new float[] { 62.4f, 158.8f, 61.3f, 158.3f, 60.2f, 158.8f, 58.0f, 161.0f, 57.6f, 162.1f, 58.0f, 163.2f, 64.7f, 169.7f, 65.8f, 170.2f, 66.9f, 169.7f, 69.1f, 167.5f, 69.5f, 166.4f, 69.1f, 165.3f },
            new float[] { 116.4f, 89.1f, 117.6f, 89.3f, 118.6f, 88.6f, 120.1f, 85.9f, 120.3f, 84.7f, 119.6f, 83.8f, 111.6f, 79.0f, 110.4f, 78.9f, 109.4f, 79.6f, 107.8f, 82.3f, 107.7f, 83.4f, 108.4f, 84.4f },
            new float[] { 51.3f, 143.4f, 50.3f, 142.7f, 49.2f, 142.9f, 46.5f, 144.6f, 45.8f, 145.5f, 46.0f, 146.7f, 50.9f, 154.6f, 51.9f, 155.3f, 53.1f, 155.1f, 55.7f, 153.5f, 56.4f, 152.5f, 56.2f, 151.4f },
            new float[] { 152.7f, 135.8f, 153.6f, 136.6f, 154.8f, 136.5f, 157.5f, 135.1f, 158.3f, 134.2f, 158.2f, 133.0f, 153.9f, 124.7f, 153.0f, 123.9f, 151.9f, 124.0f, 149.1f, 125.4f, 148.3f, 126.3f, 148.4f, 127.5f },
            new float[] { 93.9f, 182.2f, 92.7f, 182.1f, 91.8f, 182.9f, 90.4f, 185.6f, 90.3f, 186.8f, 91.0f, 187.7f, 99.3f, 192.0f, 100.5f, 192.1f, 101.4f, 191.3f, 102.8f, 188.6f, 102.9f, 187.4f, 102.2f, 186.5f },
            new float[] { 77.1f, 171.7f, 75.9f, 171.4f, 74.9f, 172.1f, 73.1f, 174.7f, 72.9f, 175.8f, 73.6f, 176.8f, 81.3f, 182.1f, 82.4f, 182.3f, 83.4f, 181.7f, 85.2f, 179.1f, 85.4f, 177.9f, 84.8f, 176.9f } };

        static PointF[] Points(float[] of, float scale, bool turned)
        {
            PointF[] p = new PointF[of.Length / 2];
            for (int i = 0; i < p.Length; i++)
            {
                float x = (of[2 * i] - 128) * scale, y = (of[2 * i + 1] - 128) * scale;
                p[i] = turned ? new PointF(128 - x, 128 - y) : new PointF(128 + x, 128 + y);
            }
            return p;
        }
        static void Draw(Graphics g, Color color, bool turned, bool small)
        {
            float scale = small ? 1.09f : 1f; // (small: a little bigger, and without the nail holes)
            using (GraphicsPath p = new GraphicsPath(FillMode.Alternate)) using (SolidBrush b = new SolidBrush(color))
            {
                p.AddPolygon(Points(Shoe, scale, turned));
                if (!small) foreach (float[] n in Nails) p.AddPolygon(Points(n, scale, turned));
                g.FillPath(b, p);
            }
        }
        static void Main(string[] a)
        {
            int[] sizes = { 256, 64, 48, 32, 24, 16 };
            byte[][] pics = new byte[sizes.Length][];
            for (int i = 0; i < sizes.Length; i++)
                using (Bitmap b = new Bitmap(sizes[i], sizes[i], PixelFormat.Format32bppArgb)) using (Graphics g = Graphics.FromImage(b)) using (MemoryStream m = new MemoryStream())
                {
                    bool small = sizes[i] <= 64;
                    g.SmoothingMode = SmoothingMode.AntiAlias;
                    g.PixelOffsetMode = PixelOffsetMode.HighQuality;
                    g.ScaleTransform(sizes[i] / 256f, sizes[i] / 256f);
                    using (GraphicsPath p = Look.Round(new RectangleF(0, 0, 256, 256), 112)) using (SolidBrush f = new SolidBrush(Look.Top)) g.FillPath(f, p);
                    Draw(g, Look.Yellow, false, small);
                    Draw(g, Look.Text, true, small);
                    b.Save(m, ImageFormat.Png);
                    pics[i] = m.ToArray();
                }
            using (BinaryWriter w = new BinaryWriter(File.Create(a[0])))
            {
                w.Write((short)0); w.Write((short)1); w.Write((short)sizes.Length);
                int at = 6 + 16 * sizes.Length;
                for (int i = 0; i < sizes.Length; i++)
                {
                    byte n = (byte)(sizes[i] == 256 ? 0 : sizes[i]);
                    w.Write(n); w.Write(n); w.Write((short)0); w.Write((short)1); w.Write((short)32); w.Write(pics[i].Length); w.Write(at);
                    at += pics[i].Length;
                }
                foreach (byte[] p in pics) w.Write(p);
            }
        }
    }
}
