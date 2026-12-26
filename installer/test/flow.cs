// Both installers against pretend devices: the Quest one through a pretend adb.exe (fakeadb.cs) on a folder that behaves
// as Android does (uninstalling deletes the game's save and data), the PC one on a pretend Venture folder.
// flow.exe quest WORK BASH | real WORK BASH STORE.apk OUT.apk | pc
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Runtime.Serialization;
using System.Security.Cryptography;
using System.Text;

namespace H3Coop
{
    class Script : IUi
    {
        public Queue<bool> Yes = new Queue<bool>();
        public List<string> Said = new List<string>(), Asked = new List<string>();
        public Queue<string> Folders = new Queue<string>();
        public Script(params bool[] yes) { foreach (bool b in yes) Yes.Enqueue(b); }
        public void Say(string t, Kind k) { Said.Add(k + ": " + t); }
        public void Now(string t) { }
        public bool Ask(string q) { Asked.Add(q); return Yes.Count == 0 || Yes.Dequeue(); }
        public string Folder(string q) { Asked.Add(q); return Folders.Count > 0 ? Folders.Dequeue() : null; }
        public bool Has(string w) { return Said.Exists(delegate(string s) { return s.Contains(w); }); }
    }

    static class Flow
    {
        static int checks, fails;
        static void Ok(bool ok, string what) { checks++; if (!ok) fails++; Console.WriteLine((ok ? "ok    " : "FAIL  ") + what); }

        static string root, keep, bash;
        static Key ours;
        const string App = "data/app/~~abc==/com.rustltd.h3vr2-1", ObbF = "sdcard/Android/obb/com.rustltd.h3vr2/footlong.base.hdog", SaveF = "sdcard/Android/data/com.rustltd.h3vr2/files/SaveData/Profile1/PlayStats.json.gz";
        static string P(string p) { return Path.Combine(root, p.Replace('/', '\\')); }
        static void Put(string p, byte[] b) { Directory.CreateDirectory(Path.GetDirectoryName(P(p))); File.WriteAllBytes(P(p), b); }
        static void Put(string p, string t) { Put(p, Encoding.UTF8.GetBytes(t.Replace("\r", ""))); }
        static string Back(string p) { return p.Replace("/com.rustltd", "/h3coop-backup-com.rustltd"); }
        static bool Is(string p, string t) { return File.Exists(P(p)) && File.ReadAllText(P(p)) == t; }
        static bool SaveAt(bool back) { return Is(back ? Back(SaveF) : SaveF, "the save"); }
        static bool ObbAt(bool back) { return Is(back ? Back(ObbF) : ObbF, "game data"); }
        static bool TmpGone() { return !File.Exists(P("data/local/tmp/h3coop-game.apk")) && !File.Exists(P("data/local/tmp/h3coop-save.tgz")) && !File.Exists(P("data/local/tmp/h3coop-uid.txt")); }
        static bool Installed() { return File.Exists(P(App + "/base.apk")); }
        const string GiveF = "sdcard/Android/obb/com.rustltd.h3vr2/h3coop-save/";
        // The save lies where the game takes it from at its next start, and nobody made its own folder (that's a black screen)
        static bool Given() { return Is(GiveF + "files/SaveData/Profile1/PlayStats.json.gz", "the save") && File.Exists(P(GiveF + "id.txt")) && !Directory.Exists(P("sdcard/Android/data/com.rustltd.h3vr2")); }
        static bool Mine() { if (!Installed()) return false; try { return Apk.Same(Apk.Signer(Zip.Read(File.ReadAllBytes(P(App + "/base.apk"))), true), ours.Cert); } catch (Exception) { return false; } }
        static string ShellLog() { return File.Exists(P("state/log")) ? File.ReadAllText(P("state/log")) : ""; }
        static string Snapshot()
        {
            StringBuilder s = new StringBuilder();
            foreach (string top in new[] { "data", "sdcard" })
                foreach (string f in Directory.GetFileSystemEntries(P(top), "*", SearchOption.AllDirectories)) s.Append(f).Append(File.Exists(f) ? new FileInfo(f).Length : 0).Append('\n');
            return s.ToString();
        }

        const string Pm = @"#!/bin/bash
A=""$ROOT/data/app/~~abc==/com.rustltd.h3vr2-1""; S=""$ROOT/state""
case $1 in
list) [ -f ""$A/base.apk"" ] && echo ""package:com.rustltd.h3vr2 uid:$(cat ""$S/uid"")""; exit 0;;
path) [ -f ""$A/base.apk"" ] || exit 1; echo 'package:/data/app/~~abc==/com.rustltd.h3vr2-1/base.apk'; [ -f ""$S/split"" ] && echo 'package:/data/app/~~abc==/com.rustltd.h3vr2-1/split_config.arm64_v8a.apk'; exit 0;;
uninstall) [ -f ""$S/refuse"" ] && { echo 'Failure [DELETE_FAILED_DEVICE_POLICY_MANAGER]'; exit 1; }
  [ -f ""$A/base.apk"" ] || { echo 'Failure [DELETE_FAILED_INTERNAL_ERROR]'; exit 1; }
  rm -rf ""$A"" ""$ROOT/sdcard/Android/obb/com.rustltd.h3vr2"" ""$ROOT/sdcard/Android/data/com.rustltd.h3vr2""; echo Success;;
install) shift; r=0; [ ""$1"" = -r ] && { r=1; shift; }
  [ -f ""$S/fail"" ] && { rm ""$S/fail""; echo 'Failure [INSTALL_FAILED_INSUFFICIENT_STORAGE]'; exit 1; }
  [ -f ""$1"" ] || { echo 'Failure [no such file]'; exit 1; }
  if [ -f ""$A/base.apk"" ]; then [ $r = 1 ] || { echo 'Failure [INSTALL_FAILED_ALREADY_EXISTS]'; exit 1; }
    grep -aqF 'H3Coop headset' ""$A/base.apk"" || { echo 'Failure [INSTALL_FAILED_UPDATE_INCOMPATIBLE]'; exit 1; }; fi
  [ -f ""$A/base.apk"" ] || echo $(($(cat ""$S/uid"") + 1)) > ""$S/uid""
  mkdir -p ""$A""; cp ""$1"" ""$A/base.apk""; echo Success;;
esac
";
        static void Device(byte[] apk, string build, bool save)
        {
            if (Directory.Exists(root)) Directory.Delete(root, true);
            foreach (string d in new[] { "bin", "state", "data/local/tmp", "sdcard/Android/obb", "sdcard/Android/data" }) Directory.CreateDirectory(P(d));
            Put("bin/pm", Pm);
            Put("bin/dumpsys", "#!/bin/bash\necho \"    versionCode=$(cat \"$ROOT/state/build\") minSdk=29 targetSdk=32\"\n");
            Put("bin/df", "#!/bin/bash\necho 'Filesystem 1K-blocks Used Available Use% Mounted on'\necho \"/dev/block/dm-5 100000000 50000000 $(cat \"$ROOT/state/free\") 50% /data\"\n");
            Put("bin/tar", "#!/bin/bash\nexec /usr/bin/tar --force-local \"$@\"\n");
            Put("bin/am", "#!/bin/bash\n");
            Put("bin/logcat", "#!/bin/bash\necho 'I/H3Coop: start'\n");
            Put("state/uid", "10100");
            Put("state/build", build);
            Put("state/free", "8000000");
            if (apk != null) { Put(App + "/base.apk", apk); Put(ObbF, "game data"); }
            if (save) Put(SaveF, "the save");
        }

        static byte[] Flat(List<Part> parts) { using (MemoryStream m = new MemoryStream()) { foreach (Part p in parts) m.Write(p.B, p.At, p.Len); return m.ToArray(); } }
        static byte[] Noise(int n, int seed) { byte[] b = new byte[n]; new Random(seed).NextBytes(b); return b; }
        const string Manifest = "AwAIAIABAAABABwAyAAAAAUAAAAAAAAAAAAAADAAAAAAAAAAAAAAABoAAAAmAAAAOgAAAFwAAAALAHYAZQByAHMAaQBvAG4AQwBvAGQAZQAAAAQAbgBhAG0AZQAAAAgAbQBhAG4AaQBmAGUAcwB0AAAADwB1AHMAZQBzAC0AcABlAHIAbQBpAHMAcwBpAG8AbgAAABsAYQBuAGQAcgBvAGkAZAAuAHAAZQByAG0AaQBzAHMAaQBvAG4ALgBJAE4AVABFAFIATgBFAFQAAAAAAIABCAAQAAAAGwIBAQMAAQECARAAOAAAAAEAAAD//////////wIAAAAUABQAAQAAAAAAAAD/////AAAAAP////8IAAAQlw8DAAIBEAA4AAAAAQAAAP//////////AwAAABQAFAABAAAAAAAAAP////8BAAAABAAAAAgAAAMEAAAAAwEQABgAAAABAAAA//////////8DAAAAAwEQABgAAAABAAAA//////////8CAAAA";   // (what test/fake.mjs makes)
        static byte[] Store()   // a small pretend game, unsigned
        {
            List<Entry> e = new List<Entry>();
            e.Add(Zip.New("AndroidManifest.xml", Convert.FromBase64String(Manifest), 8, null));
            e.Add(Zip.New("assets/bin/Data/data.unity3d", Noise(333333, 2), 0, null));
            e.Add(Zip.New(Apk.Lib + "libil2cpp.so", Noise(222222, 3), 0, null));
            e.Add(Zip.New(Apk.Lib + "libmain.so", Noise(5001, 4), 0, null));
            e.Add(Zip.New("META-INF/CERT.RSA", Noise(900, 5), 8, null));
            e.Add(Zip.New("META-INF/services/kept", Noise(9, 6), 8, null));
            int at, len;
            List<Part> parts = Zip.Write(e, out at, out len);
            parts.Add(new Part(Zip.End(e.Count, len, (uint)at)));
            return Flat(parts);
        }
        static Mod Made(string version)
        {
            Mod m = new Mod { LibMain = Res.Bytes("libmain.so"), LibH3Coop = Res.Bytes("libh3coop.so"), Version = version };
            foreach (string b in Res.Text("builds.txt").Split(' ')) m.Builds.Add(int.Parse(b));
            return m;
        }
        static Quest On(Script ui, string version) { Adb a = new Adb(ui); a.WaitSeconds = Usb < 0 ? 3 : 10; if (Usb >= 0) a.Usb = delegate { return Usb; }; a.Connect(); return new Quest(a, ui, Made(version), ours, keep); }
        static int Usb = -1;
        static string Stops(Action a) { try { a(); return ""; } catch (Stop e) { return e.Message; } }
        static void StoreAgain(byte[] store) { Put("state/uid", "10200"); Put(App + "/base.apk", store); }
        // The game starts: takes the save (headset_start.h; it has a test of its own)
        static void Started()
        {
            foreach (string f in Directory.GetFiles(P(GiveF + "files"), "*", SearchOption.AllDirectories))
                Put("sdcard/Android/data/com.rustltd.h3vr2/files" + f.Substring(P(GiveF + "files").Length).Replace('\\', '/'), File.ReadAllBytes(f));
        }
        static int Kept() { return Directory.Exists(keep) ? Directory.GetFiles(keep, "*.tgz").Length : 0; }

        static void QuestTests()
        {
            byte[] store = Store();
            string b = Res.Text("builds.txt").Split(' ')[0];

            Console.WriteLine("# the store's copy");
            Device(store, b, true);
            Script ui = new Script();
            On(ui, "0.58.2").Setup();
            Ok(Mine() && ui.Has("Ok: Done."), "the game is the H3Coop copy, with our signature");
            Ok(Given() && ObbAt(false), "the save lies ready for the game, the game data is back, and nobody made the game's save folder");
            Ok(TmpGone() && !Directory.Exists(P("sdcard/Android/data/h3coop-backup-com.rustltd.h3vr2")), "nothing left behind");
            Ok(Kept() == 1 && ui.Asked.Count == 1, "a copy of the save is on this PC; asked once");
            string l = ShellLog();
            Ok(l.IndexOf("stat -c %s '/data/local/tmp/h3coop-game.apk'") >= 0 && l.IndexOf("stat -c %s '/data/local/tmp/h3coop-game.apk'") < l.IndexOf("pm uninstall"), "the new copy was whole on the headset before the old one went");
            Zip was = Zip.Read(store), now = Zip.Read(File.ReadAllBytes(P(App + "/base.apk")));
            Ok(Apk.Same(was.Find(Apk.Lib + "libmain.so").Content(), now.Find(Apk.Lib + "libmain_orig.so").Content()) && Apk.Same(was.Find("assets/bin/Data/data.unity3d").Content(), now.Find("assets/bin/Data/data.unity3d").Content()), "the game's own files are unchanged");
            Ok(Apk.Same(now.Find(Apk.Lib + "libmain.so").Content(), Res.Bytes("libmain.so")) && now.Find("META-INF/CERT.RSA") == null && now.Find("META-INF/services/kept") != null && Apk.Version(now) == "0.58.2", "the mod is in, the old signature's files are out");
            Ok(now.Entries.TrueForAll(delegate(Entry e) { return e.Method != 0 || e.Data.At % (e.Name.EndsWith(".so") ? 16384 : 4) == 0; }), "libraries lie at 16 KB, the rest at 4 bytes");
            foreach (Entry e in now.Entries) if (Zip.Crc32(e.Content()) != e.Crc) Ok(false, "checksum of " + e.Name);

            Console.WriteLine("# an update on top");
            File.Delete(P("state/log"));
            Started();
            ui = new Script();
            On(ui, "0.56.0").Setup();
            l = ShellLog();
            Ok(Mine() && Apk.Version(Zip.Read(File.ReadAllBytes(P(App + "/base.apk")))) == "0.56.0", "updated");
            Ok(!l.Contains("mv '") && !l.Contains("pm uninstall") && l.Contains("pm install -r"), "nothing moved, nothing uninstalled");
            Ok(SaveAt(false) && ObbAt(false) && TmpGone() && Kept() == 2, "save and data untouched, another copy of the save, the first one kept");
            Ok(Zip.Read(File.ReadAllBytes(P(App + "/base.apk"))).Entries.FindAll(delegate(Entry e) { return e.Name.Contains("h3coop") || e.Name.Contains("libmain"); }).Count == 4, "the mod is in it once");

            Console.WriteLine("# out again, the store's copy, put back");
            On(new Script(), "0.56.0").Remove();
            Ok(!Installed() && SaveAt(true) && ObbAt(true), "removed; save and data aside, not deleted");
            Ok(Stops(delegate { On(new Script(), "0.56.0").Recover(); }).Contains("Install it from the store"), "put back too early: says to install the game first");
            Ok(Stops(delegate { On(new Script(), "0.56.0").Remove(); }).Contains("Put back first") && SaveAt(true), "remove twice: stops");
            StoreAgain(store);
            Put(ObbF, "newer game data");
            Ok(Stops(delegate { On(new Script(), "0.56.0").Recover(); }).Contains("Start H3VR2 once") && SaveAt(true), "not started yet: says so, the save stays aside");
            Put("sdcard/Android/data/com.rustltd.h3vr2/files/new.txt", "");
            ui = new Script();
            On(ui, "0.56.0").Recover();
            Ok(SaveAt(false) && !Mine() && ObbAt(true) && ui.Has("Warn: The game data is there again"), "the save is back with the store's copy; the older data is kept, and that's said");

            Console.WriteLine("# the install fails after the uninstall");
            Device(store, b, true);
            Put("state/fail", "");
            string m = Stops(delegate { On(new Script(), "0.58.2").Setup(); });
            Ok(m.Contains("safe on the headset") && !Installed() && SaveAt(true) && ObbAt(true), "stops, and says where save and data are");
            Ok(Stops(delegate { On(new Script(), "0.58.2").Setup(); }).Contains("Put back first") && SaveAt(true), "install again: Put back comes first");
            On(new Script(), "0.58.2").Recover();
            Ok(Mine() && Given() && ObbAt(false) && TmpGone(), "Put back finishes it");

            Console.WriteLine("# the cable comes out");
            foreach (string at in new[] { "pm uninstall", "mv '/sdcard/Android/obb", "mv '/sdcard/Android/data", "pm install" })
            {
                Device(store, b, true);
                Put("state/gone-after", at);
                m = Stops(delegate { On(new Script(), "0.58.2").Setup(); });
                bool half = m.Contains("stopped answering") && (SaveAt(true) || SaveAt(false)) && (ObbAt(true) || ObbAt(false));
                On(new Script(), "0.58.2").Recover();
                Ok(half && Installed() && (at == "pm uninstall" || at == "pm install" ? Given() : SaveAt(false)) && ObbAt(false), "after \"" + at + "\": nothing lost, Put back finishes it");
            }
            Device(store, b, true);
            Put("state/cut-pull", "");
            string before = Snapshot();
            Ok(Stops(delegate { On(new Script(), "0.58.2").Setup(); }).Contains("didn't arrive complete") && Snapshot() == before, "the game arrives cut off: nothing changed");
            Put("state/cut-push", "");
            Ok(Stops(delegate { On(new Script(), "0.58.2").Setup(); }).Contains("isn't complete") && Installed() && !Mine() && SaveAt(false) && ObbAt(false), "the new copy arrives cut off: the game stays as it was");
            On(new Script(), "0.58.2").Setup();
            Ok(Mine() && Given() && ObbAt(false) && TmpGone(), "...and the next try works");

            Console.WriteLine("# a new save in between");
            Device(store, b, true);
            Put("state/fail", "");
            Stops(delegate { On(new Script(), "0.58.2").Setup(); });
            StoreAgain(store);
            Put("sdcard/Android/data/com.rustltd.h3vr2/files/SaveData/Profile1/new.gz", "new");
            On(new Script(), "0.58.2").Recover();
            string[] news = Directory.GetDirectories(P("sdcard/Android/data"), "h3coop-new-*");
            Ok(SaveAt(false) && news.Length == 1 && File.Exists(Path.Combine(news[0], "files\\SaveData\\Profile1\\new.gz")), "the real save is back, the new one is kept aside");

            Console.WriteLine("# stops before changing anything");
            Action<string, Action, bool[], string> no = delegate(string what, Action prepare, bool[] yes, string want)
            {
                Device(store, b, true);
                prepare();
                string s = Snapshot(), said = Stops(delegate { On(new Script(yes), "0.58.2").Setup(); });
                Ok(said.Contains(want) && Snapshot() == s, what);
            };
            no("not enough room", delegate { Put("state/free", "100000"); }, new bool[0], "Make room");
            no("another game version, not wanted", delegate { Put("state/build", "200700"); }, new[] { false }, "Nothing was changed");
            no("the game in several pieces", delegate { Put("state/split", ""); }, new bool[0], "several pieces");
            no("the player says no", delegate { }, new[] { false }, "Nothing was changed");
            no("no game", delegate { Directory.Delete(P(App), true); }, new bool[0], "isn't on this headset");
            no("something else than the game", delegate { Put(App + "/base.apk", Noise(5000, 9)); }, new bool[0], "doesn't look like H3VR2");

            Console.WriteLine("# the rest");
            Device(store, "200700", true);
            ui = new Script(true, true);
            On(ui, "0.58.2").Setup();
            Ok(Mine() && ui.Asked.Count == 2 && ui.Asked[0].Contains("200700"), "another game version, wanted anyway");
            Device(store, b, true);
            Put("state/refuse", "");
            Ok(Stops(delegate { On(new Script(), "0.58.2").Setup(); }).Contains("Everything is as it was") && Installed() && !Mine() && SaveAt(false) && ObbAt(false) && TmpGone(), "the uninstall is refused: all put back");
            Device(store, b, false);
            ui = new Script();
            On(ui, "0.58.2").Setup();
            Ok(Mine() && ObbAt(false) && ui.Has("Warn: There's no save"), "never started: works, and says there's no save yet");
            Device(Flat(Apk.Patch(store, Res.Bytes("libmain.so"), Res.Bytes("libh3coop.so"), "0.40.0", Other())), b, true);
            On(new Script(), "0.58.2").Setup();
            Zip z = Zip.Read(File.ReadAllBytes(P(App + "/base.apk")));
            Ok(Mine() && Given() && Apk.Version(z) == "0.58.2" && Apk.Same(z.Find(Apk.Lib + "libmain_orig.so").Content(), was.Find(Apk.Lib + "libmain.so").Content()), "a copy with another key's H3Coop: replaced, the game's own library kept");
            Put("sdcard/Android/data/com.rustltd.h3vr2/files/h3coop.log", "log");
            ui = new Script();
            On(ui, "0.58.2").GetLog();
            Ok(ui.Has("The log is on this PC") && Directory.GetFiles(keep, "h3coop-headset-*.log").Length == 1 && Directory.GetFiles(keep, "h3coop-android-*.log").Length == 1, "the log comes over, with Android's lines");

            Console.WriteLine("# a headset from before 25 Dec 2026: black screen, three dots");
            foreach (bool cut in new[] { false, true })
            {
                Device(Flat(Apk.Patch(store, Res.Bytes("libmain.so"), Res.Bytes("libh3coop.so"), "0.58.2", ours)), b, true);
                Put("sdcard/Android/data/com.rustltd.h3vr2/files/h3coop-patch.txt", "version=0.58.2");
                ui = new Script();
                if (cut) Put("state/gone-after", "mv '/sdcard/Android/data/com");
                m = Stops(delegate { On(ui, "0.58.2").Setup(); });
                if (cut) On(ui, "0.58.2").Recover();
                Ok(m.Length > 0 == cut && ui.Has("Repairing that") && Given() && ObbAt(false) && TmpGone() && !File.Exists(P(GiveF + "files/h3coop-patch.txt")), cut ? "...also when the cable comes out and Put back finishes it" : "Install again repairs it: the save lies ready, the game makes its own folder");
            }
            Device(store, b, true);
            Put("bin/du", "#!/bin/bash\necho \"9000000 x\"\n");
            Ok(Stops(delegate { On(new Script(), "0.58.2").Setup(); }).Contains("Make room") && !Mine() && SaveAt(false), "no room for a second copy of the game data: says so first");
            byte[] bad = Flat(Apk.Patch(store, Res.Bytes("libmain.so"), Res.Bytes("libh3coop.so"), "0.58.2", ours));
            bad[bad.Length / 3] ^= 1;
            Ok(Stops(delegate { try { Apk.Signer(Zip.Read(bad), true); } catch (Stop) { throw; } catch (Exception e) { throw new Stop(e.Message); } }).Contains("doesn't match"), "one changed byte: the signature check notices");

            Console.WriteLine("# finding the headset");
            string quest = "1WMHH000X00000 device product:eureka model:Quest_3\n";
            Action<string, string, bool[], string> find = delegate(string what, string list, bool[] yes, string want)
            {
                Device(store, b, true);
                Put("state/devices", list);
                ui = new Script(yes);
                string got = Stops(delegate { On(ui, "0.58.2"); });
                Ok((got + string.Join("\n", ui.Said.ToArray()) + string.Join("\n", ui.Asked.ToArray())).Contains(want) && (got.Length == 0) == list.EndsWith(quest) || got.Length > 0 && got.Contains(want), what);
            };
            find("nothing plugged in", "List of devices attached\n", new bool[0], "No headset answered");
            find("not allowed yet, then allowed", "1WMHH000X00000 unauthorized usb:1-1#" + quest, new bool[0], "press Allow");
            find("a phone is plugged in as well: the Quest is used", "PHONE1 device model:Pixel_9\n" + quest, new bool[0], "Connected to Quest 3");
            find("two headsets", quest + "2G0YC device model:Quest_3S\n", new bool[0], "More than one device");
            string[] hints = { "some cables only charge", "developer mode is off", "no driver" };
            for (Usb = 0; Usb < 3; Usb++) find("nothing answers, Windows says " + Usb, "List of devices attached\n", new bool[0], hints[Usb]);
            Usb = -1;
            Device(store, b, true);
            File.WriteAllText(keep + "-file", "");
            string was2 = keep;
            keep += "-file";   // (a file where the folder should be: nothing can be written there)
            ui = new Script();
            On(ui, "0.58.2").Setup();
            Ok(Mine() && ui.Said.Exists(delegate(string x) { return x.Contains("saves\\h3vr2-save-"); }), "Documents can't be written to: the copy goes elsewhere, and it says where");
            keep = was2;
            find("only a phone, not wanted", "PHONE1 device model:Pixel_9\n", new[] { false }, "Nothing was changed");
        }
        static Key Other()
        {
            Key k = (Key)FormatterServices.GetUninitializedObject(typeof(Key));
            using (RSACryptoServiceProvider r = new RSACryptoServiceProvider(2048)) { r.PersistKeyInCsp = false; k.Rsa = r.ExportParameters(true); }
            k.Cert = Encoding.ASCII.GetBytes("somebody else's");
            k.Spki = ours.Spki;
            return k;
        }

        static int Main(string[] a)
        {
            Console.OutputEncoding = new UTF8Encoding(false);
            string lang = Environment.GetEnvironmentVariable("FLOW_LANG");   // (tr-TR: another i; th-TH: another year)
            if (lang != null) System.Threading.Thread.CurrentThread.CurrentCulture = new System.Globalization.CultureInfo(lang);
            Look.Start();
            if (a[0] == "pc")
            {
                Script ui = new Script();
                for (int i = 1; i < a.Length; i++) ui.Folders.Enqueue(a[i]);
                string why = Stops(delegate { PcSetup.Run(ui); });
                foreach (string s in ui.Said) Console.WriteLine(s);
                foreach (string s in ui.Asked) Console.WriteLine("Asked: " + s);
                if (why.Length > 0) Console.WriteLine("Stop: " + why);
                return why.Length > 0 ? 1 : 0;
            }
            if (a[0] == "adb")   // the real adb.exe that's in LOCALAPPDATA, or one fetched from FLOW_ADB: no headset is plugged in
            {
                Script ui = new Script();
                Adb d = new Adb(ui);
                d.WaitSeconds = 10;
                string why = Stops(d.Connect);
                foreach (string s in ui.Said) Console.WriteLine(s);
                foreach (string s in ui.Asked) Console.WriteLine("Asked: " + s);
                Console.WriteLine("Stop: " + why);
                d.Quit();
                return 0;
            }
            string work = Path.GetFullPath(a[1]);
            bash = a[2];
            root = Path.Combine(work, "headset");
            keep = Path.Combine(work, "pc");
            if (Directory.Exists(keep)) Directory.Delete(keep, true);
            Environment.SetEnvironmentVariable("FAKE_HEADSET", root);
            Environment.SetEnvironmentVariable("FAKE_BASH", bash);
            Environment.SetEnvironmentVariable("LOCALAPPDATA", Path.Combine(work, "local"));
            string tools = Adb.Dir();
            Directory.CreateDirectory(tools);
            File.Copy(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "adb.exe"), Path.Combine(tools, "adb.exe"), true);
            foreach (string d in new[] { "AdbWinApi.dll", "AdbWinUsbApi.dll" }) File.WriteAllText(Path.Combine(tools, d), "");
            ours = new Key(Res.Bytes("key.pk8"), Res.Bytes("key.cert"), Res.Bytes("key.spki"));
            if (a[0] == "real")   // the real game's own APK through all of it, for apksigner to look at
            {
                Stopwatch t = Stopwatch.StartNew();
                Device(File.ReadAllBytes(a[3]), Res.Text("builds.txt").Split(' ')[0], true);
                On(new Script(), Res.Text("version.txt")).Setup();
                Ok(Mine() && Given() && ObbAt(false), "the real game's APK, in " + t.Elapsed.TotalSeconds.ToString("0") + " s");
                File.Copy(P(App + "/base.apk"), a[4], true);
            }
            else QuestTests();
            Console.WriteLine(checks - fails + " of " + checks + " checks passed");
            return fails > 0 ? 1 : 0;
        }
    }
}
