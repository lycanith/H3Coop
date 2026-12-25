// Draws the installers' icon (one of the banner's hot dogs): icon.exe OUT.ico
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;

namespace H3Coop
{
    static class IconMaker
    {
        static void Main(string[] a)
        {
            int[] sizes = { 256, 64, 48, 32, 24, 16 };
            byte[][] pics = new byte[sizes.Length][];
            for (int i = 0; i < sizes.Length; i++)
                using (Bitmap b = new Bitmap(sizes[i], sizes[i], PixelFormat.Format32bppArgb)) using (Graphics g = Graphics.FromImage(b)) using (MemoryStream m = new MemoryStream())
                {
                    float s = sizes[i] / 256f;
                    g.SmoothingMode = SmoothingMode.AntiAlias;
                    using (GraphicsPath p = Look.Round(new RectangleF(4 * s, 4 * s, 248 * s, 248 * s), 104 * s)) using (SolidBrush f = new SolidBrush(Look.Top)) g.FillPath(f, p);
                    Look.Dog(g, 128 * s, 128 * s, 1.25f * s, 32);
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
