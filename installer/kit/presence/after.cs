// After an update of H3VR2 (part of H3Linked-Presence.exe). Venture puts every version of the game into a folder of its own, so the new one has no H3-Linked in it. This notices that, asks the website
// whether H3-Linked is ready for that version (mod/mod.json; nothing about the player goes with the question), and then offers to put it back in: one button, which runs the setup that put it in before.
//   - It never changes the game by itself, and never asks while a game or anything else fills the screen.
//   - Only a NEWER H3VR2 counts. Whoever reinstalled the same one to get rid of the mod hears nothing.
//   - "Not now": once more after the next start of Windows, then no more for that version.
// setup.py says where the mod went in (H3-Linked\game.txt).   --picture ask|notyet|works|done|failed FILE.png: draws the window (to look at it).
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Net;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Windows.Forms;

namespace H3Linked {
static class After {
    public const string Page = "https://h3linked.pages.dev";
    const string Pkg = "com.rustltd.h3vr2";
    static readonly string Test = Environment.GetEnvironmentVariable("H3LINKED_PIPE") ?? "";
    static string Env(string name) { return Test == "" ? null : Environment.GetEnvironmentVariable(name); } // (only the tests may change anything)
    static readonly string Home = Env("H3LINKED_AFTER") ?? Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "H3-Linked");
    static readonly string Site = Env("H3LINKED_SITE") ?? Page + "/mod/";
    static readonly string Answer = Env("H3LINKED_ANSWER"); // yes or no: presses it by itself
    [DllImport("shell32.dll")] static extern int SHQueryUserNotificationState(out int state);
    [DllImport("user32.dll")] static extern bool SetProcessDPIAware();

    static Dictionary<string, string> Read(string file) {
        var d = new Dictionary<string, string>();
        try { foreach (string l in File.ReadAllLines(Path.Combine(Home, file))) { int i = l.IndexOf('='); if (i > 0) d[l.Substring(0, i).TrimStart('\ufeff')] = l.Substring(i + 1).Trim(); } }
        catch (IOException) { } catch (UnauthorizedAccessException) { }
        return d;
    }
    static string Get(Dictionary<string, string> d, string k) { string v; return d.TryGetValue(k, out v) ? v : ""; }
    static int Num(string s) { int n; return int.TryParse(s, out n) ? n : 0; }
    static void Keep(int told, int no, int times) { // (what was said and answered: for which version of the game)
        try { File.WriteAllText(Path.Combine(Home, "asked.txt"), "told=" + told + "\r\nno=" + no + "\r\ntimes=" + times + "\r\n"); } catch (IOException) { } catch (UnauthorizedAccessException) { }
    }
    public static void Note(string s) { if (Test != "") try { File.AppendAllText(Path.Combine(Home, "test.log"), s + "\r\n"); } catch (IOException) { } }

    static long Long(string file) { // (a folder's own list has old sizes while a file is being written: the file itself is asked)
        using (var f = new FileStream(file, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete)) return f.Length;
    }
    /// <summary>The newest version's folder beside the one the mod is in, and how big its files are: so a download that's still going is seen.</summary>
    static int Newest(string games, int than, out string size) {
        int best = 0;
        size = "";
        try {
            foreach (string d in Directory.GetDirectories(Path.Combine(games))) {
                int n = Num(Path.GetFileName(d));
                if (n <= than || n <= best || !File.Exists(Path.Combine(d, "plan.json")) || !File.Exists(Path.Combine(d, Pkg + ".apk"))) continue;
                best = n;
                size = "";
                foreach (string f in Directory.GetFiles(d)) size += Path.GetFileName(f) + Long(f) + ";";
            }
        } catch (IOException) { return 0; } catch (UnauthorizedAccessException) { return 0; } catch (ArgumentException) { return 0; } // (Venture has its hands on it: later)
        return best;
    }
    static bool Free() { // nothing fills the screen, and somebody is there
        int s;
        return Test != "" || SHQueryUserNotificationState(out s) != 0 || s == 5 || s == 6;
    }
    /// <summary>The versions H3-Linked is ready for, or null: no answer.</summary>
    static string Ready() {
        try {
            ServicePointManager.SecurityProtocol = (SecurityProtocolType)3072; // (TLS 1.2: this .NET doesn't by itself)
            var r = (HttpWebRequest)WebRequest.Create(Site + "mod.json");
            r.UserAgent = "H3-Linked";
            r.Timeout = r.ReadWriteTimeout = 15000;
            using (WebResponse a = r.GetResponse()) using (var s = new StreamReader(a.GetResponseStream(), Encoding.UTF8)) {
                var b = new char[20000];
                Match m = Regex.Match(new string(b, 0, s.ReadBlock(b, 0, b.Length)), "\"gameVersionCodes\"\\s*:\\s*\\[([\\d,\\s]*)\\]");
                return m.Success ? "," + Regex.Replace(m.Groups[1].Value, "\\s", "") + "," : null;
            }
        } catch (WebException) { return null; } catch (IOException) { return null; }
    }
    /// <summary>The setup that put the mod in. Everything it says goes to `line`.</summary>
    static int Setup(string kit, string args, Action<string> line) {
        var p = new ProcessStartInfo(Path.Combine(kit, "python", "python.exe"), "-X utf8 -u \"" + Path.Combine(kit, "setup.py") + "\"" + args) {
            WorkingDirectory = kit, UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true, RedirectStandardInput = true,
            StandardOutputEncoding = Encoding.UTF8, StandardErrorEncoding = Encoding.UTF8
        };
        p.EnvironmentVariables["H3COOP_WINDOW"] = "1";
        try {
            using (var r = new Process { StartInfo = p }) {
                DataReceivedEventHandler got = (o, e) => { if (e.Data != null && e.Data.Trim().Length > 0) lock (p) line(e.Data.Trim()); };
                r.OutputDataReceived += got;
                r.ErrorDataReceived += got;
                r.Start();
                r.StandardInput.Close();
                r.BeginOutputReadLine();
                r.BeginErrorReadLine();
                r.WaitForExit();
                return r.ExitCode;
            }
        } catch (System.ComponentModel.Win32Exception) { return -1; } catch (InvalidOperationException) { return -1; }
    }
    static bool There(string kit) { return kit.Length > 0 && File.Exists(Path.Combine(kit, "setup.py")) && File.Exists(Path.Combine(kit, "python", "python.exe")); }

    /// <summary>Puts the mod in. null: done. Else why not.</summary>
    static string Put(string kit) {
        if (!There(kit)) return "The setup isn't on this PC any more. Get the installer from the website, it does the same.";
        var said = new List<string>();
        int code = Setup(kit, "", s => { said.Add(s); Note("setup: " + s); });
        if (code == 0) return null;
        if (code == -1) return "Windows didn't let the setup start. Get the installer from the website, it does the same.";
        said.RemoveAll(s => Regex.IsMatch(s, "^(=|H3-Linked setup|Your game:|Everybody who|Using Java|Looking for|Patching|Getting|@)"));
        return said.Count > 0 ? said[said.Count - 1] : "The setup stopped without saying why. Try again.";
    }

    public static void Start(Func<bool> gameRuns, WaitHandle quit) {
        var t = new Thread(() => {
            try { Watch(gameRuns, quit); } catch (Exception e) { Note("!! " + e); } // (Discord goes on whatever happens here)
        });
        t.SetApartmentState(ApartmentState.STA);
        t.IsBackground = true;
        t.Start();
    }
    static void Watch(Func<bool> gameRuns, WaitHandle quit) {
        int every = Test == "" ? 60000 : 300, hour = Test == "" ? 3600 : 1, refused = 0;
        string sizeWas = "";
        DateTime again = DateTime.MinValue;
        while (!quit.WaitOne(every)) {
            var at = Read("game.txt");
            int build = Num(Get(at, "build"));
            string size;
            int found = build > 0 ? Newest(Get(at, "games"), build, out size) : NoNewest(out size);
            if (found == 0 || size != sizeWas) { sizeWas = size; continue; } // (nothing new, or it's still coming)
            var asked = Read("asked.txt");
            int told = Num(Get(asked, "told")), no = Num(Get(asked, "no")), times = Num(Get(asked, "times"));
            if (found == refused || (no == found && times >= 2) || DateTime.UtcNow < again || gameRuns() || !Free()) continue;
            again = DateTime.UtcNow.AddSeconds(hour / 6.0);
            string kit = Get(at, "kit");
            if (There(kit)) { // the setup knows best: is that one whole, and without the mod?
                string look = "";
                Setup(kit, " --look", s => { if (s.StartsWith("@build ")) look = s; });
                if (look != "@build " + found + " 0") { Note("look: " + look); continue; }
            }
            string ready = Ready();
            if (ready == null) { Note("no answer"); continue; }
            if (!ready.Contains("," + found + ",")) {
                again = DateTime.UtcNow.AddSeconds(hour);
                Note("not ready for " + found);
                if (told != found) { Keep(found, no, times); Show(new Card("notyet", null)); }
                continue;
            }
            Note("asks for " + found);
            var c = new Card("ask", () => Put(kit));
            Show(c);
            if (c.Yes) { Note(c.Did ? "done" : "failed"); if (!c.Did) refused = found; }
            else { refused = found; Keep(told, found, no == found ? times + 1 : 1); Note("no"); }
        }
    }
    static int NoNewest(out string size) { size = ""; return 0; }
    static void Show(Card c) { using (c) { if (Answer != null) c.Press(Answer == "yes"); Application.Run(c); } }

    public static int Picture(string which, string file) {
        SetProcessDPIAware();
        using (var c = new Card(which == "ask" || which == "notyet" ? which : "ask", () => null)) {
            if (which == "works") c.Works(); else if (which == "done") c.Finished(null); else if (which == "failed") c.Finished("H3VR2 is running. Quit the game, then try again.");
            c.Opacity = 0;
            c.Show();
            Application.DoEvents();
            using (var b = new Bitmap(c.Width, c.Height)) { c.DrawToBitmap(b, new Rectangle(Point.Empty, c.Size)); b.Save(file); }
        }
        return 0;
    }
    public static void Sharp() { SetProcessDPIAware(); }
}

/// <summary>The small window at the bottom right. It doesn't take the keyboard away from anybody.</summary>
class Card : Form {
    static readonly Color Back = Color.FromArgb(0x17, 0x1c, 0x28), Edge = Color.FromArgb(0x30, 0x38, 0x4a), White = Color.FromArgb(0xf5, 0xf6, 0xf8), Soft = Color.FromArgb(0xae, 0xb6, 0xc5), Yellow = Color.FromArgb(0xf4, 0xc4, 0x30),
        Light = Color.FromArgb(0xff, 0xd4, 0x57), Dark = Color.FromArgb(0x14, 0x17, 0x1f);
    readonly float s;
    readonly Func<string> put;
    readonly Label title = new Label(), text = new Label();
    readonly Push main = new Push(true), other = new Push(false);
    readonly System.Windows.Forms.Timer tick = new System.Windows.Forms.Timer();
    float sweep;
    bool busy;
    public bool Yes, Did;
    string state;
    int S(float n) { return (int)Math.Round(n * s); }

    class Push : Button {
        readonly bool big;
        bool over;
        public Push(bool big) { this.big = big; SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer, true); Cursor = Cursors.Hand; }
        protected override void OnMouseEnter(EventArgs e) { over = true; Invalidate(); base.OnMouseEnter(e); }
        protected override void OnMouseLeave(EventArgs e) { over = false; Invalidate(); base.OnMouseLeave(e); }
        protected override void OnPaint(PaintEventArgs e) {
            e.Graphics.Clear(big ? (over ? Light : Yellow) : over ? Edge : Back);
            if (!big || (Focused && ShowFocusCues)) using (var p = new Pen(big ? White : Edge, 2)) e.Graphics.DrawRectangle(p, 1, 1, Width - 2, Height - 2);
            TextRenderer.DrawText(e.Graphics, Text, Font, ClientRectangle, big ? Dark : White, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPrefix);
        }
    }

    public Card(string state, Func<string> put) {
        this.put = put;
        using (Graphics g = CreateGraphics()) s = g.DpiX / 96f;
        Text = "H3-Linked";
        AutoScaleMode = AutoScaleMode.None;
        FormBorderStyle = FormBorderStyle.None;
        StartPosition = FormStartPosition.Manual;
        TopMost = true;
        BackColor = Back;
        DoubleBuffered = true;
        ClientSize = new Size(S(400), S(188));
        Rectangle w = Screen.PrimaryScreen.WorkingArea;
        Location = new Point(w.Right - Width - S(16), w.Bottom - Height - S(16));
        title.SetBounds(S(22), S(20), S(356), S(28));
        title.Font = new Font("Segoe UI Semibold", 13f);
        title.ForeColor = White;
        text.SetBounds(S(22), S(52), S(356), S(64));
        text.Font = new Font("Segoe UI", 10f);
        text.ForeColor = Soft;
        foreach (Label l in new[] { title, text }) { l.BackColor = Color.Transparent; l.UseMnemonic = false; Controls.Add(l); }
        foreach (Push b in new[] { main, other }) { b.Font = new Font("Segoe UI Semibold", 10f); b.Height = S(42); b.Top = S(126); Controls.Add(b); }
        main.Click += (o, e) => { if (this.state == "ask" || this.state == "failed") Go(); else Close(); };
        other.Click += (o, e) => { if (this.state == "failed") { try { Process.Start(After.Page); } catch (System.ComponentModel.Win32Exception) { } } Close(); };
        tick.Interval = 30;
        tick.Tick += (o, e) => { sweep = (sweep + .012f) % 1.4f; Invalidate(new Rectangle(0, Height - S(6), Width, S(6))); };
        if (state == "ask") Say("ask", "H3VR2 was updated", "The update took H3-Linked out of the game. Put it back in? Takes about half a minute.", "Put it back in", "Not now");
        else Say("notyet", "H3VR2 was updated", "H3-Linked isn't ready for the new version yet. You'll get a message here as soon as it is.", "OK", null);
    }
    void Say(string to, string head, string body, string yes, string no) {
        state = to;
        title.Text = head;
        text.Text = body;
        main.Text = yes ?? "";
        other.Text = no ?? "";
        main.Visible = yes != null;
        other.Visible = no != null;
        main.SetBounds(S(22), S(126), no == null ? S(356) : S(212), S(42));
        other.SetBounds(S(244), S(126), S(134), S(42));
        After.Note("card: " + to + (to == "failed" ? " (" + body + ")" : ""));
        Invalidate();
    }
    public void Works() { busy = true; tick.Start(); Say("works", "Putting H3-Linked back in...", "Don't start H3VR2 yet. This takes about half a minute.", null, null); }
    public void Finished(string why) {
        busy = false;
        tick.Stop();
        Did = why == null;
        if (Did) Say("done", "H3-Linked is back in", "You can start H3VR2 now. Your friends need the new H3VR2 too.", "Close", null);
        else Say("failed", "That didn't work", why, "Try again", "Website");
    }
    void Go() {
        Yes = true;
        Works();
        ThreadPool.QueueUserWorkItem(o => {
            string why;
            try { why = put(); } catch (Exception e) { why = e.Message; }
            try { BeginInvoke((Action)(() => { Finished(why); if (press != null) Close(); })); } catch (InvalidOperationException) { }
        });
    }
    bool? press;
    public void Press(bool yes) { press = yes; Shown += (o, e) => { if (state != "ask" || !yes) Close(); else Go(); }; }

    protected override bool ShowWithoutActivation { get { return true; } }
    protected override CreateParams CreateParams { get { CreateParams p = base.CreateParams; p.ClassStyle |= 0x20000; return p; } } // (a shadow)
    protected override void OnFormClosing(FormClosingEventArgs e) { if (busy && e.CloseReason == CloseReason.UserClosing) e.Cancel = true; base.OnFormClosing(e); }
    protected override void OnPaint(PaintEventArgs e) {
        Graphics g = e.Graphics;
        using (var p = new Pen(Edge, 2)) g.DrawRectangle(p, 1, 1, Width - 2, Height - 2);
        using (var b = new SolidBrush(Yellow)) {
            g.FillRectangle(b, 0, 0, S(5), Height);
            if (busy) g.FillRectangle(b, Width * (sweep - .4f), Height - S(5), Width * .4f, S(5));
        }
    }
}
}
