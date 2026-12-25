// H3Coop-PC-Setup.exe: the PC kit (the same as the website's) in one file, with a window. It unpacks the kit and starts its
// setup.py; the work on the game is all there. Lines that begin with "@need" ask this window for a folder.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Text;
using System.Windows.Forms;

namespace H3Coop
{
    static class PcSetup
    {
        static string Home()
        {
            string local = Environment.GetEnvironmentVariable("LOCALAPPDATA");
            if (string.IsNullOrEmpty(local)) local = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
            return Path.Combine(local, "H3Coop");
        }

        public static void Unpack(Stream zip, string to)
        {
            string root = Path.GetFullPath(to + Path.DirectorySeparatorChar);
            using (ZipArchive z = new ZipArchive(zip, ZipArchiveMode.Read))
                foreach (ZipArchiveEntry e in z.Entries)
                {
                    string path = Path.GetFullPath(Path.Combine(root, e.FullName));
                    if (!path.StartsWith(root, StringComparison.OrdinalIgnoreCase)) throw new Exception("a wrong path in the kit");
                    if (e.Name.Length == 0) continue;
                    Directory.CreateDirectory(Path.GetDirectoryName(path));
                    using (Stream from = e.Open()) using (FileStream f = new FileStream(path, FileMode.Create, FileAccess.Write)) from.CopyTo(f);
                }
        }

        public static void Run(IUi ui)
        {
            ui.Say("Unpacking H3Coop...", Kind.Step);
            string home = Home(), kit = Path.Combine(home, "H3Coop");
            try { using (Stream s = Res.Open("kit.zip")) Unpack(s, home); }
            catch (Exception e) { if (!(e is IOException || e is UnauthorizedAccessException)) throw; throw new Stop("H3Coop couldn't be unpacked. Close other H3Coop windows and try again. Your game wasn't changed. (" + e.Message + ")"); }

            Dictionary<string, string> answers = new Dictionary<string, string>();
            for (int tries = 0; tries < 4; tries++)
            {
                string need;
                List<string> why;
                if (Setup(ui, kit, answers, out need, out why))
                {
                    ui.Say("Done. Start H3VR2 in Venture. In the main menu, press Co-op before you pick a save.", Kind.Ok);
                    return;
                }
                if (need == null) throw new Stop(why.Count > 0 ? string.Join("\n", why) : "The setup stopped without saying why. Try again.");
                string folder = ui.Folder("H3VR2 wasn't found. Pick the folder where Venture installs games. You find it in Venture's settings.");
                if (folder == null) throw new Stop("H3VR2 wasn't found. Install it from the Meta store in Venture, then try again.");
                answers["H3COOP_GAMES"] = folder;
            }
            throw new Stop("The game wasn't found in that folder. Install H3VR2 in Venture, then try again.");
        }

        static bool Setup(IUi ui, string kit, Dictionary<string, string> answers, out string need, out List<string> why)
        {
            string asked = null;
            List<string> tail = new List<string>();
            ProcessStartInfo p = new ProcessStartInfo(Path.Combine(kit, "python", "python.exe"), "-X utf8 -u \"" + Path.Combine(kit, "setup.py") + "\"");
            p.WorkingDirectory = kit;
            p.UseShellExecute = false;
            p.CreateNoWindow = true;
            p.RedirectStandardOutput = p.RedirectStandardError = p.RedirectStandardInput = true;
            p.StandardOutputEncoding = p.StandardErrorEncoding = Encoding.UTF8;
            p.EnvironmentVariables["H3COOP_WINDOW"] = "1";
            foreach (KeyValuePair<string, string> a in answers) p.EnvironmentVariables[a.Key] = a.Value;
            object gate = new object();
            using (Process r = new Process())
            {
                r.StartInfo = p;
                DataReceivedEventHandler line = delegate(object _, DataReceivedEventArgs e)
                {
                    string t = e.Data == null ? "" : e.Data.Trim();
                    if (t.Length == 0 || t.StartsWith("====")) return;
                    lock (gate)
                    {
                        if (t.StartsWith("@need ")) { asked = t.Substring(6); return; }
                        if (asked != null) return;
                        tail.Add(t);
                        if (tail.Count > 4) tail.RemoveAt(0);
                    }
                    if (t.StartsWith("Looking for") || t.StartsWith("Your game:")) ui.Say(t, Kind.Step);
                    else if (t.StartsWith("Patching")) ui.Say("Putting H3Coop into the game. This takes about half a minute...", Kind.Step);
                };
                r.OutputDataReceived += line;
                r.ErrorDataReceived += line;
                try { r.Start(); }
                catch (System.ComponentModel.Win32Exception e) { throw new Stop("Windows didn't let the setup start. An antivirus program may have stopped it: allow H3Coop there and try again. (" + e.Message + ")"); }
                r.StandardInput.Close();
                r.BeginOutputReadLine();
                r.BeginErrorReadLine();
                r.WaitForExit();
                need = asked;
                tail.RemoveAll(delegate(string t) { return t.StartsWith("Using Java") || t.StartsWith("Your game:") || t.StartsWith("Everybody who") || t.StartsWith("H3Coop setup") || t.StartsWith("Looking for") || t.StartsWith("Patching"); });
                why = tail;
                return r.ExitCode == 0;
            }
        }
    }

#if !TEST
    static class Program
    {
        [STAThread]
        static void Main()
        {
            Look.Start();
            Window w = new Window("H3Coop for PC", "For H3VR2 in Venture. Version " + Res.Text("version.txt"), "Quit H3VR2, then press Install.");
            w.Add("Install H3Coop", true, delegate { PcSetup.Run(w); });
            Application.Run(w);
        }
    }
#endif
}
