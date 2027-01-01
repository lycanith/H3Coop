// H3Linked-Quest-Setup.exe: what the website does with a Quest, without a browser. The steps and their order are
// src/headset.js's (why each is there is said there): the save is copied to this PC first, save and game data are moved
// aside on the headset and never deleted, and if anything stops halfway, "Put back" finishes it later.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Management;
using System.Net;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Windows.Forms;

namespace H3Coop
{
    struct Answer { public int Code; public string Out; }

    // Google's adb, which talks to the headset. It isn't in here: it's fetched from Google once.
    class Adb
    {
#if TEST
        public static string From = Environment.GetEnvironmentVariable("FLOW_ADB");   // (this PC, never Google)
#else
        public const string From = "https://dl.google.com/android/repository/platform-tools-latest-windows.zip";
#endif
        static readonly string[] files = { "adb.exe", "AdbWinApi.dll", "AdbWinUsbApi.dll" };
        readonly IUi ui;
        public string Exe, Serial, Model;
        bool started;

        public Adb(IUi ui) { this.ui = ui; }

        public static string Dir()
        {
            string local = Environment.GetEnvironmentVariable("LOCALAPPDATA");
            if (string.IsNullOrEmpty(local)) local = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
            return Path.Combine(local, "H3Coop", "platform-tools");
        }
        static bool Has(string dir) { foreach (string f in files) if (!File.Exists(Path.Combine(dir, f))) return false; return true; }

        public void Get()
        {
            if (Exe != null) return;
            foreach (string d in new[] { Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "platform-tools"), Dir() })
                if (Has(d)) { Exe = Path.Combine(d, "adb.exe"); return; }
            if (!ui.Ask("To talk to the headset, this needs adb, a small tool made by Google (8 MB). Download it from Google now?\n\nGoogle's terms: developer.android.com/studio/terms"))
                throw new Stop("Nothing was changed.");
            ui.Say("Getting adb from Google...", Kind.Step);
            string zip = Path.Combine(Path.GetTempPath(), "h3coop-adb-" + Guid.NewGuid().ToString("N") + ".zip");
            try
            {
                ServicePointManager.SecurityProtocol |= SecurityProtocolType.Tls12;
                using (WebClient w = new WebClient()) w.DownloadFile(From, zip);
                Unpack(zip, Dir());
            }
            catch (WebException e) { throw new Stop("adb couldn't be downloaded. Check your internet connection and try again. (" + e.Message + ")"); }
            finally { try { File.Delete(zip); } catch (IOException) { } }
            if (!Has(Dir())) throw new Stop("adb didn't arrive complete. Try again.");
            Exe = Path.Combine(Dir(), "adb.exe");
        }
        public static void Unpack(string zip, string to)
        {
            Directory.CreateDirectory(to);
            using (ZipArchive z = ZipFile.OpenRead(zip))
                foreach (string f in files)
                {
                    ZipArchiveEntry e = z.GetEntry("platform-tools/" + f);
                    if (e == null) continue;
                    string tmp = Path.Combine(to, f + ".new"), path = Path.Combine(to, f);
                    e.ExtractToFile(tmp, true);
                    if (File.Exists(path)) File.Delete(path);
                    File.Move(tmp, path);
                }
        }

        Answer Raw(string args, bool read)
        {
            ProcessStartInfo p = new ProcessStartInfo(Exe, args);
            p.UseShellExecute = false;
            p.CreateNoWindow = true;
            if (read) { p.RedirectStandardOutput = p.RedirectStandardError = true; p.StandardOutputEncoding = p.StandardErrorEncoding = Encoding.UTF8; }
            using (Process r = Process.Start(p))
            {
                string err = "", got = "";
                if (read)
                {
                    Thread t = new Thread(delegate() { err = r.StandardError.ReadToEnd(); });
                    t.Start();
                    got = r.StandardOutput.ReadToEnd();
                    t.Join();
                }
                r.WaitForExit();
                return new Answer { Code = r.ExitCode, Out = got + err };
            }
        }
        static bool ServerRuns()
        {
            try { using (System.Net.Sockets.TcpClient c = new System.Net.Sockets.TcpClient()) { IAsyncResult a = c.BeginConnect(IPAddress.Loopback, 5037, null, null); return a.AsyncWaitHandle.WaitOne(300) && c.Connected; } }
            catch (Exception) { return false; }
        }
        public void Quit() { if (started && Exe != null) try { Raw("kill-server", false); } catch (Exception) { } }

        public struct Found { public string Serial, State, Model; }
        public static List<Found> Read(string list)
        {
            List<Found> r = new List<Found>();
            foreach (string l in list.Split('\n'))
            {
                Match m = Regex.Match(l.Trim(), @"^(\S+)\s+(device|unauthorized|offline|authorizing|connecting|recovery|sideload|no permissions)\b(.*)$");
                if (!m.Success) continue;
                Match k = Regex.Match(m.Groups[3].Value, @"\bmodel:(\S+)");
                r.Add(new Found { Serial = m.Groups[1].Value, State = m.Groups[2].Value, Model = k.Success ? k.Groups[1].Value.Replace('_', ' ') : "" });
            }
            return r;
        }

        // Waits until one headset is there and has said yes
        public int WaitSeconds = 180;

        // What Windows itself sees on USB while adb sees nothing: 0 no headset, 1 one that offers no adb, 2 one whose adb has no driver.
        // (Meta's number is 2833. The headset offers adb only with developer mode on.)
        public Func<int> Usb = delegate
        {
            int r = 0;
            try
            {
                using (ManagementObjectSearcher s = new ManagementObjectSearcher("SELECT Name, ConfigManagerErrorCode, CompatibleID FROM Win32_PnPEntity WHERE DeviceID LIKE 'USB%VID[_]2833%'"))
                    foreach (ManagementBaseObject d in s.Get())
                    {
                        string[] ids = d["CompatibleID"] as string[] ?? new string[0];
                        bool adb = Array.Exists(ids, delegate(string i) { return i.IndexOf("SubClass_42", StringComparison.OrdinalIgnoreCase) >= 0; }) || (d["Name"] as string ?? "").IndexOf("ADB", StringComparison.Ordinal) >= 0;
                        r = Math.Max(r, adb ? 2 : 1);
                    }
            }
            catch (Exception) { }   // (WMI can be broken: then it's the general hint)
            return r;
        };
        static string Why(int usb)
        {
            if (usb == 1) return "The headset is plugged in, but developer mode is off. Turn it on in the Meta Horizon app on your phone (Devices, Headset settings, Developer mode). Then restart the headset.";
            if (usb == 2) return "The headset is plugged in, but Windows has no driver for it. Get Meta's driver from developers.meta.com/horizon/downloads/package/oculus-adb-drivers, install it, and plug the headset in again.";
            return "Windows doesn't see a headset. Switch it on, and try another USB port or another cable: some cables only charge.";
        }
        public void Connect()
        {
            Get();
            if (!ServerRuns()) started = true;
            Raw("start-server", false);   // (also if another program's runs: it may be of another version. Not read: the server would keep the pipe open for good)
            string said = "";
            Stopwatch clock = Stopwatch.StartNew();
            while (true)
            {
                List<Found> all = Read(Raw("devices -l", true).Out);
                List<Found> ready = all.FindAll(delegate(Found f) { return f.State == "device"; });
                List<Found> quests = ready.FindAll(delegate(Found f) { return f.Model.IndexOf("Quest", StringComparison.OrdinalIgnoreCase) >= 0; });
                if (quests.Count > 1 || quests.Count == 0 && ready.Count > 1) throw new Stop("More than one device is plugged in. Unplug the others and try again.");
                if (quests.Count == 1 || ready.Count == 1)
                {
                    Found f = quests.Count == 1 ? quests[0] : ready[0];
                    if (!Regex.IsMatch(f.Serial, @"^[\w.:\-]+$")) throw new Stop("The headset's number can't be read. Unplug it, plug it in again and try once more.");
                    if (quests.Count == 0 && !ui.Ask("This device says it's \"" + f.Model + "\", not a Quest. Go on anyway?")) throw new Stop("Nothing was changed.");
                    Serial = f.Serial;
                    Model = f.Model;
                    ui.Say("Connected to " + (Model.Length > 0 ? Model : "the headset") + ".", Kind.Ok);
                    return;
                }
                string say = all.Exists(delegate(Found f) { return f.State == "unauthorized" || f.State == "authorizing"; }) ? "Put the headset on. Tick \"Always allow from this computer\" and press Allow."
                    : all.Count > 0 ? "The headset isn't answering yet. If this stays, unplug it and plug it in again."
                    : clock.Elapsed.TotalSeconds < 8 ? "Plug the headset into this PC with the cable."
                    : Why(Usb());
                if (say != said) ui.Say(said = say, Kind.Step);
                if (clock.Elapsed.TotalSeconds > WaitSeconds) throw new Stop("No headset answered. Nothing was changed. Check the cable and developer mode, then try again.");
                Thread.Sleep(1000);
            }
        }

        // The last line says how the command ended. Without it the headset never answered: that's no "no".
        public Answer Run(string cmd)
        {
            Answer a = Raw("-s " + Serial + " shell \"( " + cmd + " ) 2>&1; echo @@rc=$?\"", true);
            Match m = Regex.Match(a.Out, @"@@rc=(\d+)\s*$");
            if (!m.Success) throw new Stop("The headset stopped answering. Plug it in again and press the button once more. Nothing of yours was deleted. (" + a.Out.Trim() + ")");
            return new Answer { Code = int.Parse(m.Groups[1].Value), Out = a.Out.Substring(0, m.Index).Replace("\r", "") };
        }
        public void Pull(string path, string file)
        {
            Answer a = Raw("-s " + Serial + " pull \"" + path + "\" \"" + file + "\"", true);
            if (a.Code != 0 || !File.Exists(file)) throw new Stop("Copying from the headset didn't work. Check the cable and try again. (" + a.Out.Trim() + ")");
        }
        public void Push(string file, string path)
        {
            Answer a = Raw("-s " + Serial + " push \"" + file + "\" \"" + path + "\"", true);
            if (a.Code != 0) throw new Stop("Copying to the headset didn't work. Check the cable and try again. (" + a.Out.Trim() + ")");
        }
    }

    class Mod { public byte[] LibMain, LibH3Coop; public string Version; public List<int> Builds = new List<int>(); }

    class Quest
    {
        const string Obb = "/sdcard/Android/obb/" + Apk.Pkg, Data = "/sdcard/Android/data/" + Apk.Pkg;
        const string BackObb = "/sdcard/Android/obb/h3coop-backup-" + Apk.Pkg, BackData = "/sdcard/Android/data/h3coop-backup-" + Apk.Pkg;
        const string TmpApk = "/data/local/tmp/h3coop-game.apk", TmpSave = "/data/local/tmp/h3coop-save.tgz";
        const string TmpUid = "/data/local/tmp/h3coop-uid.txt";     // the game's number when its folders were moved aside
        const string Give = Obb + "/h3coop-save";                   // the save, for the game to take: files/..., id.txt
        const string OldSave = "/sdcard/Android/data/h3coop-old-" + Apk.Pkg;   // the save as it was, kept
        const string OldMark = Data + "/files/h3coop-patch.txt";    // written up to 25 Dec 2026: that headset's folders are shut to the game
        const string Log = Data + "/files/h3coop.log", Start = Data + "/files/h3coop-start.txt";
        const string Unchanged = "Nothing was changed.";
        readonly Adb dev; readonly IUi ui; readonly Mod mod; readonly Key key;
        public readonly string Keep;   // the folder on this PC for saves and logs

        public Quest(Adb dev, IUi ui, Mod mod, Key key, string keep) { this.dev = dev; this.ui = ui; this.mod = mod; this.key = key; Keep = keep; }

        public class State { public List<string> Apks = new List<string>(); public int Build; public long Size, Free; public bool Leftover, HasTmp, Ours, Shut; public bool Installed { get { return Apks.Count > 0; } } }

        static string Q(string s) { return "'" + s + "'"; }
        static string Mb(long n) { return Math.Round(n / 1048576.0) + " MB"; }
        bool Exists(string p) { return dev.Run("ls -d " + Q(p)).Code == 0; }
        bool Empty(string p) { Answer a = dev.Run("ls -A " + Q(p)); return a.Code == 0 && a.Out.Trim().Length == 0; }
        void Must(string cmd, string what) { Answer a = dev.Run(cmd); if (a.Code != 0) throw new Stop(what + " didn't work: " + (a.Out.Trim().Length > 0 ? a.Out.Trim() : "no answer")); }
        long SizeOf(string p) { long n; return long.TryParse(dev.Run("stat -c %s " + Q(p)).Out.Trim(), out n) ? n : -1; }

        bool IsDir(string p) { return dev.Run("[ -d " + Q(p) + " ]").Code == 0; }
        // How big it is; of a folder: every file in it, with its size
        string Whole(string p, bool folder)
        {
            if (!folder) return SizeOf(p).ToString();
            Answer a = dev.Run("cd " + Q(p) + " && find . -type f -exec stat -c '%s %n' {} + | sort");
            if (a.Code != 0) throw new Stop("Looking into a folder didn't work: " + a.Out.Trim());
            return a.Out.Trim();
        }

        public State Look()
        {
            State s = new State();
            foreach (string l in dev.Run("pm path " + Apk.Pkg).Out.Split('\n')) if (l.Trim().StartsWith("package:")) s.Apks.Add(l.Trim().Substring(8));
            if (s.Installed)
            {
                if (s.Apks[0].IndexOfAny("'\"`$\\".ToCharArray()) >= 0) throw new Stop("The game's folder has a name this can't handle. Nothing was changed.");
                Match m = Regex.Match(dev.Run("dumpsys package " + Apk.Pkg + " | grep -m1 versionCode=").Out, @"versionCode=(\d+)");
                if (m.Success) int.TryParse(m.Groups[1].Value, out s.Build);
                s.Size = Math.Max(0, SizeOf(s.Apks[0]));
                s.Ours = dev.Run(HasLoader(s.Apks[0])).Code == 0;
                s.Shut = s.Ours && Exists(OldMark);
            }
            string[] df = Regex.Split(dev.Run("df -k /data | tail -1").Out.Trim(), @"\s+");
            long free;
            if (df.Length > 3 && long.TryParse(df[3], out free)) s.Free = free * 1024;
            s.Leftover = Exists(BackObb) || Exists(BackData);
            s.HasTmp = Exists(TmpApk);
            return s;
        }

        // Is H3-Linked in this copy of the game? Older headsets' own grep finds nothing in a file like this, though it's there. So also the list of files at its end, as plain words
        static string HasLoader(string apk)
        {
            string f = Q(apk), end = "tail -c 1000000 " + f;
            return "grep -q libmain_orig.so " + f + " || " + end + " | tr -c 'a-zA-Z0-9_./-' '\\n' | grep -q libmain_orig || " + end + " | strings | grep -q libmain_orig";
        }

        // The game isn't there for "pm path". That only looks into the headset's main account, so: what is there instead, for a game that was put on by hand
        string Missing()
        {
            if (Regex.IsMatch(dev.Run("dumpsys package " + Apk.Pkg + " | grep -E '^ *User [0-9]+:.* installed=true'").Out, @"User \d+:"))
                return "H3VR2 is on this headset, but only in another account. H3-Linked needs it in the main one, the account the headset was set up with. Switch to that account, install H3VR2 there, start it once, then try again.";
            if (dev.Run("ls " + Q(Obb)).Out.Contains(".hdog")) return "H3VR2's data is on this headset, but the game itself isn't installed. Install the game too, start it once, then try again.";
            List<string> near = new List<string>();
            foreach (Match m in Regex.Matches(dev.Run("pm list packages | grep -iE 'h3vr|rustltd|footlong'").Out, @"^package:([\w.]+)", RegexOptions.Multiline)) if (m.Groups[1].Value != Apk.Pkg) near.Add(m.Groups[1].Value);
            if (near.Count > 0) return "This headset has " + string.Join(" and ", near) + ", which isn't the H3VR2 that H3-Linked goes into (" + Apk.Pkg + "). Install that one, start it once, then try again.";
            return "H3VR2 isn't on this headset. Install it first, start it once, then try again. If you do have it, send us a picture of this on our Discord.";
        }

        string NewFile(string name, string ext)
        {
            string dir = Keep;
            try { Directory.CreateDirectory(dir); string t = Path.Combine(dir, "h3coop-try.tmp"); File.WriteAllText(t, ""); File.Delete(t); }
            catch (Exception e)
            {
                if (!(e is IOException || e is UnauthorizedAccessException)) throw;
                dir = Path.Combine(Path.GetDirectoryName(Adb.Dir()), "saves");   // (Windows can keep programs out of Documents)
                Directory.CreateDirectory(dir);
            }
            string path = Path.Combine(dir, name + ext);
            for (int i = 2; File.Exists(path); i++) path = Path.Combine(dir, name + "-" + i + ext);   // never over an older copy
            return path;
        }
        // A copy of the save onto this PC. False: there was nothing to copy, or it didn't work.
        bool CopySave()
        {
            if (!Exists(Data) || Empty(Data)) { ui.Say("There's no save on the headset yet (the game hasn't been started).", Kind.Warn); return false; }
            ui.Say("Copying your save to this PC...", Kind.Step);
            bool ok = dev.Run("tar -czf " + Q(TmpSave) + " -C '/sdcard/Android/data' " + Q(Apk.Pkg)).Code == 0;
            string file = null;
            if (ok)
            {
                long size = SizeOf(TmpSave);
                file = NewFile("h3vr2-save-" + DateTime.Now.ToString("yyyy-MM-dd"), ".tgz");
                dev.Pull(TmpSave, file);
                ok = size > 0 && new FileInfo(file).Length == size;
                if (!ok) File.Delete(file);
            }
            dev.Run("rm -f " + Q(TmpSave));
            if (ok) ui.Say("A copy of your save is on this PC: " + file, Kind.Ok);
            return ok;
        }

        void PushApk(string file)
        {
            long size = new FileInfo(file).Length;
            ui.Say("Copying the game with H3-Linked onto the headset (" + Mb(size) + ")...", Kind.Step);
            dev.Push(file, TmpApk);
            if (SizeOf(TmpApk) != size) throw new Stop("The copy on the headset isn't complete. Check the cable and try again.");
        }
        bool Install(bool replace, out string msg)
        {
            dev.Run("logcat -G 16M");   // room for a whole start, for Get the log
            Answer a = dev.Run("pm install " + (replace ? "-r " : "") + Q(TmpApk));
            msg = a.Out.Trim();
            return a.Code == 0 && a.Out.Contains("Success");
        }
        bool Uninstall(out string msg) { Answer a = dev.Run("pm uninstall " + Apk.Pkg); msg = a.Out.Trim(); return a.Code == 0 && a.Out.Contains("Success"); }
        void Write(string text, string to)
        {
            string tmp = Path.GetTempFileName();
            try { File.WriteAllText(tmp, text); dev.Push(tmp, to); }
            finally { File.Delete(tmp); }
        }
        long Number(string cmd) { long n; Match m = Regex.Match(dev.Run(cmd).Out, @"^\s*(\d+)"); return m.Success && long.TryParse(m.Groups[1].Value, out n) ? n : 0; }
        long Files(string p) { return Number("find " + Q(p) + " -type f | wc -l"); }
        static string Stamp() { return DateTime.UtcNow.ToString("yyyyMMddHHmmss", System.Globalization.CultureInfo.InvariantCulture); }
        // Android's number for the installed game: another one means it was installed anew
        string Uid() { Match m = Regex.Match(dev.Run("pm list packages -U " + Apk.Pkg).Out, "package:" + Regex.Escape(Apk.Pkg) + @" .*?uid:(\d+)"); return m.Success ? m.Groups[1].Value : ""; }

        void Aside(bool repair)
        {
            ui.Say("Moving your save and the game data aside on the headset...", Kind.Step);
            Write(repair ? "none" : Uid(), TmpUid);
            if (Exists(Give))   // a save the game never took, or did take: then the game's own is the newer
            {
                if (!Exists(Data)) Must("mv " + Q(Give) + " " + Q(BackData), "Moving the save aside");
                else Must("rm -rf " + Q(Give), "Clearing the copy of the save");
            }
            if (Exists(Obb)) Must("mv " + Q(Obb) + " " + Q(BackObb), "Moving the game data aside");
            if (Exists(Data)) Must("mv " + Q(Data) + " " + Q(BackData), "Moving the save aside");
        }

        // The save into the folder the store's game made for itself. What it made there since is its own, and a headset lets nobody else write
        // over that ("Permission denied"): it's renamed, and the player's goes in its place. il2cpp is what the engine unpacks for itself, new
        // with every install: never put back. Answers with what couldn't be done.
        List<string> SaveInto(string files, string to)
        {
            List<string> left = new List<string>();
            Answer all = dev.Run("ls -A " + Q(files));
            if (all.Code != 0) throw new Stop("Reading your save didn't work. Nothing was lost. Press Put back again.");
            foreach (string l in all.Out.Split('\n'))
            {
                string name = l.Trim(), from = files + "/" + name, there = to + "/" + name, away = there + ".h3coop-" + Stamp();
                if (name.Length == 0 || name.StartsWith("il2cpp")) continue;
                bool folder = IsDir(from);
                string want = Whole(from, folder);
                Func<bool> put = delegate
                {
                    if (dev.Run("cp -r " + Q(from) + " " + Q(to + "/")).Code != 0) return false;
                    HashSet<string> got = new HashSet<string>();
                    foreach (string g in Whole(there, folder).Split('\n')) got.Add(g.Trim());
                    foreach (string w in want.Split('\n')) if (w.Trim().Length > 0 && !got.Contains(w.Trim())) return false;
                    return true;
                };
                bool good = put();
                if (!good && Exists(there) && dev.Run("mv " + Q(there) + " " + Q(away)).Code == 0)
                {
                    good = put();
                    if (!good) { dev.Run("rm -rf " + Q(there)); dev.Run("mv " + Q(away) + " " + Q(there)); }
                }
                if (good) dev.Run("chmod -R a+rwX " + Q(there));   // (the game has to open it)
                else left.Add(name);
            }
            return left;
        }

        // To Android a reinstalled game is a new one, and a folder that belonged to the old one is shut to it: a black screen with
        // three dots. So nothing is renamed back then, only copied, and the save goes beside the game data, where the game takes it
        // at its next start (source/src/headset_start.h). The game's save folder is never made here.
        // known: our copy was put in a moment ago
        void PutBack(bool known = false)
        {
            bool ours = known || Look().Ours;
            string uid = Uid();
            Answer was = dev.Run("cat " + Q(TmpUid));
            if (uid.Length > 0 && was.Code == 0 && was.Out.Trim() == uid)   // still the same installed game: its folders are its own
                foreach (string[] m in new[] { new[] { BackObb, Obb }, new[] { BackData, Data } })
                {
                    if (!Exists(m[0])) continue;
                    if (Exists(m[1])) { if (!Empty(m[1])) continue; Must("rmdir " + Q(m[1]), "Clearing an empty folder"); }
                    Must("mv " + Q(m[0]) + " " + Q(m[1]), "Putting things back");
                }
            if (Exists(BackObb))
            {
                ui.Say("Putting the game data back (a minute or two)...", Kind.Step);
                Must("mkdir -p " + Q(Obb), "Making the game data folder");
                bool kept = false;
                Answer all = dev.Run("ls -A " + Q(BackObb));
                if (all.Code != 0) throw new Stop("Reading the game data didn't work. Nothing was lost. Press Put back again.");
                foreach (string l in all.Out.Split('\n'))
                {
                    string name = l.Trim();
                    if (name.Length == 0) continue;
                    string from = BackObb + "/" + name, to = Obb + "/" + name, part = Obb + "/h3coop-part.tmp";
                    if (name == "h3coop-part.tmp") continue;   // half a copy of ours, from a try before
                    // (some headsets have folders in there too, and cp skips those)
                    bool folder = IsDir(from);
                    string size = Whole(from, folder);
                    if (Exists(to)) { kept |= IsDir(to) != folder || Whole(to, folder) != size; continue; }   // copied before, or the store brought it again
                    Must("rm -rf " + Q(part), "Clearing half a copy");
                    Must("cp " + (folder ? "-r " : "") + Q(from) + " " + Q(part), "Putting the game data back");
                    if (Whole(part, folder) != size) throw new Stop("The game data wasn't copied whole. Nothing was lost. Press Put back again.");
                    Must("mv " + Q(part) + " " + Q(to), "Putting the game data back");
                }
                dev.Run("rm -rf " + Q(Obb + "/h3coop-part.tmp"));
                if (kept) ui.Say("The game data is there again (from the store), so that copy is used. The old one stays in " + BackObb + ". You can delete it.", Kind.Warn);
                else Must("rm -rf " + Q(BackObb), "Clearing the old game data");
            }
            if (Exists(BackData))
            {
                string files = BackData + "/files";
                long n = Exists(files) ? Files(files) : 0;
                if (n > 0 && ours)
                {
                    Must("rm -rf " + Q(Give), "Clearing an older copy of the save");
                    Must("mkdir -p " + Q(Give), "Making room for the save");
                    Must("cp -r " + Q(files) + " " + Q(Give + "/files"), "Putting your save back");
                    if (Files(Give + "/files") != n) throw new Stop("The save wasn't copied whole. Nothing was lost. Press Put back again.");
                    dev.Run("rm -f " + Q(Give + "/files/h3coop-patch.txt"));
                    Write(Stamp(), Give + "/id.txt");   // last: without it the game takes nothing
                }
                else if (n > 0)
                {
                    if (!Exists(Data + "/files")) throw new Stop("Start H3VR2 once in the headset, close it, then press Put back again. The game has to make its save folder itself.");
                    string keep = "/sdcard/Android/data/h3coop-new-" + Apk.Pkg + "-" + Stamp();
                    Must("cp -r " + Q(Data) + " " + Q(keep), "Keeping the new save");
                    List<string> left = SaveInto(files, Data + "/files");
                    if (left.Contains("SaveData")) throw new Stop("The headset didn't let your save into the game's folder. Nothing was lost: it's still moved aside on the headset. Please send us a picture of this.");
                    if (left.Count > 0) ui.Say("These couldn't be put back, your save could: " + string.Join(", ", left.ToArray()) + ". They stay in the old save folder on the headset.", Kind.Warn);
                    ui.Say("The game had made a new save meanwhile. It's kept in " + keep, Kind.Warn);
                }
                Must("mv " + Q(BackData) + " " + Q(OldSave + "-" + Stamp()), "Keeping the old save");
            }
            dev.Run("rm -f " + Q(TmpUid));
            ui.Say("Your save and the game data are back in place.", Kind.Ok);
        }

        void Finish()
        {
            if (!Look().Installed) throw new Stop("The game isn't installed after all. Install H3VR2 from the store, then try again.");
            ui.Say("Done. You can unplug the headset.", Kind.Ok);
        }

        public void Setup()
        {
            State s = Look();
            if (s.Leftover) throw new Stop("An earlier try stopped halfway. Your save is safe on the headset. Press Put back first.");
            if (!s.Installed) throw new Stop(Missing());
            if (s.Apks.Count > 1) throw new Stop("The game is on this headset in several pieces, which this can't handle yet. Please tell us. Nothing was changed.");
            if (!mod.Builds.Contains(s.Build) && !ui.Ask("This headset has game version " + s.Build + ", but H3-Linked " + mod.Version + " was made for " + string.Join(" or ", mod.Builds) + ". Everybody needs the same version, or you can't play together.\n\nGo on anyway?"))
                throw new Stop(Unchanged);
            // the new copy twice (sent, installed), and the game data twice for as long as it's copied
            long need = s.Size * 2 + (s.Ours && !s.Shut || !Exists(Obb) ? 0 : Number("du -sk " + Q(Obb)) * 1024) + 300L * 1048576;
            if (s.Free < need) throw new Stop("The headset needs " + Mb(need) + " free and has " + Mb(s.Free) + ". Make room, then try again. Nothing was changed.");

            string dir = Path.Combine(Path.GetTempPath(), "h3coop-" + Guid.NewGuid().ToString("N"));
            Directory.CreateDirectory(dir);
            try
            {
                ui.Say("Copying the game from the headset (" + Mb(s.Size) + ")...", Kind.Step);
                string store = Path.Combine(dir, "game.apk"), ours = Path.Combine(dir, "h3coop.apk");
                dev.Pull(s.Apks[0], store);
                if (new FileInfo(store).Length != s.Size) throw new Stop("The game didn't arrive complete. Check the cable and try again. Nothing was changed.");
                byte[] apk = File.ReadAllBytes(store);
                Zip zip = null;
                try { zip = Zip.Read(apk); } catch (Exception) { }
                if (zip == null || !Apk.IsGame(zip)) throw new Stop("That doesn't look like H3VR2 for Quest. Nothing was changed.");
                bool update = Apk.Same(Apk.Signer(zip, false), key.Cert);
                string before = Apk.Version(zip);

                ui.Say("Putting H3-Linked into the copy...", Kind.Step);
                using (FileStream f = File.Create(ours)) foreach (Part p in Apk.Patch(apk, mod.LibMain, mod.LibH3Coop, mod.Version, key)) f.Write(p.B, p.At, p.Len);
                apk = null; zip = null;
                bool right = false;
                try { right = Apk.Same(Apk.Signer(Zip.Read(File.ReadAllBytes(ours)), true), key.Cert); } catch (Exception) { }
                if (!right) throw new Stop("The new copy didn't check out. Nothing was changed.");
                string msg;

                if (update)
                {
                    // The same key: Android replaces it, save and game data stay where they are
                    if (!ui.Ask("H3-Linked " + (before ?? "(an older version)") + " is on the headset. Put " + mod.Version + " in? Your save stays as it is.")) throw new Stop(Unchanged);
                    dev.Run("am force-stop " + Apk.Pkg);
                    CopySave();
                    PushApk(ours);
                    bool ok = Install(true, out msg);
                    dev.Run("rm -f " + Q(TmpApk));
                    if (!ok) throw new Stop("The headset refused the update. Your game and save are as they were. (" + msg + ")");
                    if (s.Shut)   // put there before 25 Dec 2026: the game can't open its folders
                    {
                        ui.Say("The game couldn't open its own folders after the last install. Repairing that...", Kind.Step);
                        Aside(true);
                        PutBack();
                    }
                    Finish();
                    return;
                }

                if (!ui.Ask("Put H3-Linked into the game on this headset now?\n\nA copy of your save goes to this PC first. Then the game is replaced by the one with H3-Linked in it. It takes a few minutes.\n\nDon't unplug the headset until it says Done."))
                    throw new Stop(Unchanged);
                dev.Run("am force-stop " + Apk.Pkg);
                if (!CopySave() && Exists(Data) && !ui.Ask("The copy of your save for this PC didn't work. The save on the headset is only moved aside and back. Go on?")) throw new Stop(Unchanged);
                PushApk(ours);
                Aside(false);
                ui.Say("Taking out the store's copy...", Kind.Step);
                if (!Uninstall(out msg))
                {
                    PutBack();
                    dev.Run("rm -f " + Q(TmpApk));
                    throw new Stop("The headset didn't let go of the store's copy. Everything is as it was. (" + msg + ")");
                }
                ui.Say("Installing the game with H3-Linked...", Kind.Step);
                if (!Install(false, out msg))
                    throw new Stop("The headset refused the game with H3-Linked. Your save and game data are safe on the headset, moved aside. Press Put back to try again. If that fails too, install H3VR2 from the store, then press Put back. (" + msg + ")");
                dev.Run("rm -f " + Q(TmpApk));
                PutBack(true);
                Finish();
            }
            finally { try { Directory.Delete(dir, true); } catch (IOException) { } catch (UnauthorizedAccessException) { } }
        }

        public void Recover()
        {
            State s = Look();
            bool known = false;
            if (!s.Leftover) { ui.Say("There's nothing to put back.", Kind.Ok); return; }
            if (!s.Installed)
            {
                if (!s.HasTmp) throw new Stop("H3VR2 isn't installed. Install it from the store in the headset, start it once, close it, then press Put back.");
                ui.Say("Installing the game with H3-Linked that's still on the headset...", Kind.Step);
                string msg;
                if (!Install(false, out msg)) throw new Stop("The headset refused it again. Install H3VR2 from the store, then press Put back. Your save is safe. (" + msg + ")");
                known = true;
            }
            dev.Run("rm -f " + Q(TmpApk));
            PutBack(known);
            if (!known && !Look().Ours) ui.Say("H3-Linked isn't in the game yet. To put it in, press Install or update H3-Linked now.", Kind.Ok);
        }

        public void Remove()
        {
            State s = Look();
            if (s.Leftover) throw new Stop("Press Put back first.");
            if (!s.Installed) throw new Stop("H3VR2 isn't installed.");
            if (!ui.Ask("Take H3-Linked out and go back to the store's game?\n\nYour save is moved aside on the headset. Afterwards, install H3VR2 from the store in the headset, start it once, close it, then press Put back here.")) throw new Stop(Unchanged);
            dev.Run("am force-stop " + Apk.Pkg);
            if (!CopySave() && Exists(Data) && !ui.Ask("The copy of your save for this PC didn't work. The save on the headset is only moved aside. Go on?")) throw new Stop(Unchanged);
            Aside(false);
            string msg;
            if (!Uninstall(out msg)) { PutBack(); throw new Stop("The headset didn't let go of the game. Everything is as it was. (" + msg + ")"); }
            ui.Say("H3-Linked is out. Now install H3VR2 from the store in the headset, start it once, close it, and press Put back here.", Kind.Ok);
        }

        public void Save() { if (!CopySave()) throw new Stop("No copy of the save was made."); }
        public void GetLog()
        {
            // the mod's log, what the loader wrote before the game started, and Android's own lines about both
            string day = DateTime.Now.ToString("yyyy-MM-dd");
            List<string> got = new List<string>();
            foreach (string[] f in new[] { new[] { Log, "h3coop-headset-", ".log" }, new[] { Start, "h3coop-start-", ".txt" } })
                if (Exists(f[0])) { string file = NewFile(f[1] + day, f[2]); dev.Pull(f[0], file); got.Add(file); }
            string sys = dev.Run("logcat -d -v time H3Coop:V linker:E Unity:V AndroidRuntime:E ActivityManager:E libc:F DEBUG:F *:S | tail -n 6000").Out;
            if (Regex.IsMatch(sys, "H3Coop|FATAL|DEBUG")) { string file = NewFile("h3coop-android-" + day, ".log"); File.WriteAllText(file, sys); got.Add(file); }
            if (got.Count == 0) throw new Stop("There's no H3-Linked log on the headset yet. Start the game once, then press this again.");
            ui.Say("The log is on this PC: " + string.Join(", ", got.ToArray()), Kind.Ok);
        }
    }

#if !TEST
    static class Program
    {
        [STAThread]
        static void Main()
        {
            Look.Start();
            Mod mod = new Mod { LibMain = Res.Bytes("libmain.so"), LibH3Coop = Res.Bytes("libh3coop.so"), Version = Res.Text("version.txt") };
            foreach (string b in Res.Text("builds.txt").Split(' ')) mod.Builds.Add(int.Parse(b));
            Key key = new Key(Res.Bytes("key.pk8"), Res.Bytes("key.cert"), Res.Bytes("key.spki"));
            Window w = new Window("H3-Linked for Quest", "For H3VR2 on Quest 3 and 3S. Version " + mod.Version, "Turn on developer mode, plug the headset into this PC, then press Install.");
            Adb adb = new Adb(w);
            Quest q = new Quest(adb, w, mod, key, Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments), "H3Coop"));
            w.Add("Install or update H3-Linked", true, delegate { adb.Connect(); q.Setup(); });
            w.Add("Put back", false, delegate { adb.Connect(); q.Recover(); });
            w.Add("Copy my save", false, delegate { adb.Connect(); q.Save(); });
            w.Add("Get the log", false, delegate { adb.Connect(); q.GetLog(); });
            w.Add("Remove H3-Linked", false, delegate { adb.Connect(); q.Remove(); });
            w.Closing2 = adb.Quit;
            Application.Run(w);
        }
    }
#endif
}
