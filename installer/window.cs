// The window both installers share, in the look of the banner. The work runs beside it (Work) and talks to it through IUi.
// C# 5 on purpose: Windows 10 and 11 bring the compiler for it (build.mjs), so nothing has to be installed to build these.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Reflection;
using System.Text;
using System.Threading;
using System.Windows.Forms;

[assembly: AssemblyCompany("H3-Linked")]
[assembly: AssemblyProduct("H3-Linked")]

namespace H3Coop
{
    // Stopped on purpose, with a sentence for the player
    class Stop : Exception { public Stop(string m) : base(m) { } }

    enum Kind { Step, Ok, Warn, Bad }

    interface IUi
    {
        void Say(string text, Kind kind);
        void Now(string text);            // only the line above the bar
        bool Ask(string question);
        string Folder(string question);   // null: none picked
    }

    static class Res
    {
        public static Stream Open(string name)
        {
            Stream s = Assembly.GetExecutingAssembly().GetManifestResourceStream(name);
            if (s == null) throw new Exception("this installer is missing a part (" + name + "): download it again");
            return s;
        }
        public static byte[] Bytes(string name)
        {
            using (Stream s = Open(name)) using (MemoryStream m = new MemoryStream()) { s.CopyTo(m); return m.ToArray(); }
        }
        public static string Text(string name) { return Encoding.UTF8.GetString(Bytes(name)).Trim(); }
    }

    static class Look
    {
        // The same on every Windows: some languages have other calendars, and an "i" of their own
        public static void Start()
        {
            System.Globalization.CultureInfo.DefaultThreadCurrentCulture = Thread.CurrentThread.CurrentCulture = System.Globalization.CultureInfo.InvariantCulture;
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
        }
        public static readonly Color Top = Color.FromArgb(0x17, 0x1c, 0x28), Bottom = Color.FromArgb(0x0c, 0x0f, 0x16);
        public static readonly Color Box = Color.FromArgb(0x1a, 0x20, 0x2d), Edge = Color.FromArgb(0x30, 0x38, 0x4a);
        public static readonly Color Text = Color.FromArgb(0xf5, 0xf6, 0xf8), Soft = Color.FromArgb(0xae, 0xb6, 0xc5);
        public static readonly Color Yellow = Color.FromArgb(0xf4, 0xc4, 0x30), Light = Color.FromArgb(0xff, 0xd4, 0x57);
        public static readonly Color Dark = Color.FromArgb(0x14, 0x17, 0x1f);
        public static readonly Color Good = Color.FromArgb(0x8f, 0xd6, 0xa4), Bad = Color.FromArgb(0xff, 0xa1, 0x97), Warn = Color.FromArgb(0xf0, 0xc9, 0x6f);

        public static GraphicsPath Round(RectangleF r, float d)
        {
            GraphicsPath p = new GraphicsPath();
            d = Math.Min(d, Math.Min(r.Width, r.Height));
            p.AddArc(r.X, r.Y, d, d, 180, 90);
            p.AddArc(r.Right - d, r.Y, d, d, 270, 90);
            p.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90);
            p.AddArc(r.X, r.Bottom - d, d, d, 90, 90);
            p.CloseFigure();
            return p;
        }
        static void Fill(Graphics g, string color, float x, float y, float w, float h, float r)
        {
            using (SolidBrush b = new SolidBrush(ColorTranslator.FromHtml(color))) using (GraphicsPath p = Round(new RectangleF(x, y, w, h), r * 2)) g.FillPath(b, p);
        }
        // One of the banner's hot dogs, its middle at x, y
        public static void Dog(Graphics g, float x, float y, float size, float turn)
        {
            GraphicsState was = g.Save();
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.TranslateTransform(x, y);
            g.RotateTransform(turn);
            g.ScaleTransform(size, size);
            Fill(g, "#d99a4e", -33, -66, 66, 134, 31);
            Fill(g, "#eab66d", -33, -66, 17, 134, 8.5f);
            Fill(g, "#b5482f", -20, -82, 40, 166, 20);
            Fill(g, "#d2694b", -15, -74, 7, 146, 3.5f);
            PointF[] line = new PointF[29];
            for (int i = 0; i < line.Length; i++) line[i] = new PointF((float)(9 * Math.Sin(i / 28.0 * Math.PI * 5)), -58 + 116 * i / 28f);
            using (Pen p = new Pen(Yellow, 7)) { p.StartCap = p.EndCap = LineCap.Round; p.LineJoin = LineJoin.Round; g.DrawCurve(p, line); }
            g.Restore(was);
        }
    }

    class FlatBtn : Button
    {
        public bool Main;
        bool over;
        public FlatBtn() { SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.SupportsTransparentBackColor, true); BackColor = Color.Transparent; Cursor = Cursors.Hand; }
        protected override void OnMouseEnter(EventArgs e) { over = true; Invalidate(); base.OnMouseEnter(e); }
        protected override void OnMouseLeave(EventArgs e) { over = false; Invalidate(); base.OnMouseLeave(e); }
        protected override void OnEnabledChanged(EventArgs e) { Invalidate(); base.OnEnabledChanged(e); }
        protected override void OnPaint(PaintEventArgs e)
        {
            InvokePaintBackground(this, e);
            Graphics g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            float d = Height * .3f;
            Color fill = !Enabled ? Look.Edge : Main ? (over ? Look.Light : Look.Yellow) : over ? Look.Edge : Look.Box;
            using (GraphicsPath p = Look.Round(new RectangleF(1, 1, Width - 3, Height - 3), d))
            {
                using (SolidBrush b = new SolidBrush(fill)) g.FillPath(b, p);
                Color rim = Focused && ShowFocusCues ? Look.Text : Main ? fill : Look.Edge;
                using (Pen n = new Pen(rim, Math.Max(1f, Height / 30f))) g.DrawPath(n, p);
            }
            TextRenderer.DrawText(g, Text, Font, ClientRectangle, !Enabled ? Look.Soft : Main ? Look.Dark : Look.Text, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis);
        }
    }

    class Window : Form, IUi
    {
        readonly float s;
        readonly string kindLine, note;
        readonly Label now;
        readonly RichTextBox log;
        readonly List<Button> buttons = new List<Button>();
        readonly System.Windows.Forms.Timer tick = new System.Windows.Forms.Timer();
        Rectangle bar;
        float sweep;
        volatile bool busy;
        Kind last = Kind.Step;
        public Action Closing2;

        int S(float n) { return (int)Math.Round(n * s); }

        public Window(string title, string kindLine, string note)
        {
            this.kindLine = kindLine;
            this.note = note;
            using (Graphics g = CreateGraphics()) s = g.DpiX / 96f;
            Text = title;
            AutoScaleMode = AutoScaleMode.None;
            FormBorderStyle = FormBorderStyle.FixedSingle;
            MaximizeBox = false;
            StartPosition = FormStartPosition.CenterScreen;
            ClientSize = new Size(S(640), S(520));
            BackColor = Look.Bottom;
            ForeColor = Look.Text;
            Font = new Font("Segoe UI", 10f);
            DoubleBuffered = true;
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }

            now = new Label();
            now.BackColor = Color.Transparent;
            now.Font = new Font("Segoe UI Semibold", 11.5f);
            now.SetBounds(S(32), S(222), S(576), S(26));
            now.AutoEllipsis = true;
            now.UseMnemonic = false;
            Controls.Add(now);
            bar = new Rectangle(S(32), S(254), S(576), S(8));

            log = new RichTextBox();
            log.ReadOnly = true;
            log.BorderStyle = BorderStyle.None;
            log.BackColor = Look.Box;
            log.ForeColor = Look.Soft;
            log.Font = new Font("Segoe UI", 9.5f);
            log.DetectUrls = false;
            log.TabStop = false;
            log.ScrollBars = RichTextBoxScrollBars.Vertical;
            log.SetBounds(S(44), S(288), S(552), S(170));
            Controls.Add(log);

            tick.Interval = 30;
            tick.Tick += delegate { sweep = (sweep + .012f) % 1.4f; Invalidate(Rectangle.Inflate(bar, 2, 2)); };
        }

        // big: the yellow one. The small ones stand in a row at the bottom.
        public Button Add(string text, bool big, Action work)
        {
            FlatBtn b = new FlatBtn();
            b.Text = text;
            b.Main = big;
            b.Font = new Font("Segoe UI Semibold", big ? 13f : 9f);
            int small = 0;
            foreach (Button o in buttons) if (!((FlatBtn)o).Main) small++;
            if (big) b.SetBounds(S(32), S(160), S(576), S(50));
            else b.SetBounds(S(32) + small * S(146), S(474), S(138), S(32));
            b.Click += delegate { Start(work); };
            buttons.Add(b);
            Controls.Add(b);
            return b;
        }

        public void Start(Action work)
        {
            if (busy) return;
            SetBusy(true);
            log.Clear();
            Thread t = new Thread(delegate()
            {
                try { work(); }
                catch (Stop e) { Say(e.Message, e.Message == "Nothing was changed." ? Kind.Step : Kind.Bad); }
                catch (Exception e) { Say("Something went wrong: " + e.Message, Kind.Bad); }
                Post(delegate { SetBusy(false); });
            });
            t.IsBackground = true;
            t.Start();
        }
        void SetBusy(bool b)
        {
            busy = b;
            tick.Enabled = b;
            foreach (Button x in buttons) x.Enabled = !b;
            Invalidate();
        }
        void Post(Action a) { try { if (IsHandleCreated && !IsDisposed) Invoke(a); } catch (ObjectDisposedException) { } catch (InvalidOperationException) { } }

        public void Say(string text, Kind kind)
        {
            Post(delegate
            {
                last = kind;
                now.ForeColor = kind == Kind.Ok ? Look.Good : kind == Kind.Bad ? Look.Bad : kind == Kind.Warn ? Look.Warn : Look.Text;
                now.Text = kind == Kind.Bad ? "That didn't work. Here's why:" : text;
                log.SelectionStart = log.TextLength;
                log.SelectionColor = kind == Kind.Ok ? Look.Good : kind == Kind.Bad ? Look.Bad : kind == Kind.Warn ? Look.Warn : Look.Soft;
                log.AppendText((log.TextLength > 0 ? "\n" : "") + text);
                log.ScrollToCaret();
                Invalidate(Rectangle.Inflate(bar, 2, 2));
            });
        }
        public void Now(string text) { Post(delegate { now.ForeColor = Look.Text; now.Text = text; }); }
        public bool Ask(string question)
        {
            bool yes = false;
            Post(delegate { yes = MessageBox.Show(this, question, Text, MessageBoxButtons.OKCancel, MessageBoxIcon.Question) == DialogResult.OK; });
            return yes;
        }
        public string Folder(string question)
        {
            string got = null;
            Post(delegate
            {
                using (FolderBrowserDialog d = new FolderBrowserDialog())
                {
                    d.Description = question;
                    d.ShowNewFolderButton = false;
                    if (d.ShowDialog(this) == DialogResult.OK) got = d.SelectedPath;
                }
            });
            return got;
        }

        protected override void OnFormClosing(FormClosingEventArgs e)
        {
            if (busy && e.CloseReason == CloseReason.UserClosing &&
                MessageBox.Show(this, "It isn't finished yet. Close anyway?", Text, MessageBoxButtons.YesNo, MessageBoxIcon.Warning, MessageBoxDefaultButton.Button2) != DialogResult.Yes) e.Cancel = true;
            base.OnFormClosing(e);
            if (!e.Cancel && Closing2 != null) Closing2();
        }

        protected override void OnPaintBackground(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            using (LinearGradientBrush b = new LinearGradientBrush(ClientRectangle, Look.Top, Look.Bottom, 60f)) g.FillRectangle(b, ClientRectangle);
            using (Pen p = new Pen(Color.FromArgb(9, 255, 255, 255)))
            {
                for (int x = S(40); x < ClientSize.Width; x += S(40)) g.DrawLine(p, x, 0, x, ClientSize.Height);
                for (int y = S(40); y < ClientSize.Height; y += S(40)) g.DrawLine(p, 0, y, ClientSize.Width, y);
            }
            g.SmoothingMode = SmoothingMode.AntiAlias;
            using (SolidBrush b = new SolidBrush(Look.Yellow)) using (GraphicsPath p = Look.Round(new RectangleF(S(32), S(34), S(5), S(84)), S(5))) g.FillPath(b, p);
            using (Font f = new Font("Segoe UI", 38f, FontStyle.Bold))
            {
                TextFormatFlags tf = TextFormatFlags.NoPadding | TextFormatFlags.NoPrefix;
                int w = TextRenderer.MeasureText(g, "H3-", f, Size.Empty, tf).Width;
                TextRenderer.DrawText(g, "H3-", f, new Point(S(50), S(20)), Look.Text, tf);
                TextRenderer.DrawText(g, "Linked", f, new Point(S(50) + w, S(20)), Look.Yellow, tf);
            }
            TextRenderer.DrawText(g, kindLine, Font, new Point(S(52), S(88)), Look.Soft, TextFormatFlags.NoPadding);
            TextRenderer.DrawText(g, note, new Font("Segoe UI", 9f), new Rectangle(S(32), S(130), S(576), S(24)), Look.Soft, TextFormatFlags.NoPadding | TextFormatFlags.EndEllipsis);
            for (int i = 0; i < 4; i++) Look.Dog(g, S(394 + i * 62), S(74), .5f * s, new float[] { -5, 3, -3, 5 }[i]);
            // the bar: runs while something is going on, full when it's done
            using (SolidBrush b = new SolidBrush(Look.Edge)) using (GraphicsPath p = Look.Round(bar, bar.Height)) g.FillPath(b, p);
            RectangleF full = bar;
            if (busy) { float x = bar.X + bar.Width * (sweep - .4f); full = RectangleF.Intersect(bar, new RectangleF(x, bar.Y, bar.Width * .4f, bar.Height)); }
            else if (last != Kind.Ok) full = RectangleF.Empty;
            if (full.Width > 1) using (SolidBrush b = new SolidBrush(busy ? Look.Yellow : Look.Good)) using (GraphicsPath p = Look.Round(full, bar.Height)) g.FillPath(b, p);
            using (SolidBrush b = new SolidBrush(Look.Box)) using (Pen n = new Pen(Look.Edge)) using (GraphicsPath p = Look.Round(new RectangleF(S(32), S(276), S(576), S(188)), S(12))) { g.FillPath(b, p); g.DrawPath(n, p); }
        }
    }
}
