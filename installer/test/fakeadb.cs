// A pretend adb.exe for the tests: the "headset" is the folder in FAKE_HEADSET. Shell commands run in the bash of Git for
// Windows, with that folder's paths and with pretend pm, dumpsys, df and stat in bin/ (flow.cs writes them).
using System;
using System.Diagnostics;
using System.IO;

static class FakeAdb
{
    static string root = Environment.GetEnvironmentVariable("FAKE_HEADSET");
    static string Here(string p) { return Path.Combine(root, p.TrimStart('/').Replace('/', '\\')); }

    static int Main(string[] a)
    {
        string state = Path.Combine(root, "state");
        if (a[0] == "start-server" || a[0] == "kill-server") return 0;
        if (a[0] == "devices")
        {
            Console.Write("List of devices attached\n");
            string f = Path.Combine(state, "devices");
            if (!File.Exists(f)) { Console.Write("1WMHH000X00000       device product:eureka model:Quest_3 device:eureka transport_id:1\n\n"); return 0; }
            string[] lists = File.ReadAllText(f).Replace("\r", "").Split('#');   // one list per time it's asked, the last one stays
            if (lists.Length > 1) File.WriteAllText(f, string.Join("#", lists, 1, lists.Length - 1));
            Console.Write(lists[0]);
            return 0;
        }
        if (a[0] != "-s" || a[1] != "1WMHH000X00000") { Console.Error.WriteLine("adb: device not found"); return 1; }
        if (a[2] == "pull" || a[2] == "push")
        {
            string from = a[2] == "pull" ? Here(a[3]) : a[3], to = a[2] == "pull" ? a[4] : Here(a[4]), cut = Path.Combine(state, "cut-" + a[2]);
            if (!File.Exists(from) || !Directory.Exists(Path.GetDirectoryName(to))) { Console.Error.WriteLine("adb: error: no such file"); return 1; }
            byte[] b = File.ReadAllBytes(from);
            if (File.Exists(cut) && b.Length > 100000) { File.Delete(cut); Array.Resize(ref b, b.Length / 2); }
            File.WriteAllBytes(to, b);
            return 0;
        }
        if (a[2] != "shell") return 1;
        string cmd = a[3], gone = Path.Combine(state, "gone-after");
        File.AppendAllText(Path.Combine(state, "log"), cmd + "\n");
        string unix = root.Replace('\\', '/');
        string here = cmd.Replace("'/sdcard", "'" + unix + "/sdcard").Replace("'/data", "'" + unix + "/data").Replace("df -k /data", "df -k");
        ProcessStartInfo p = new ProcessStartInfo(Environment.GetEnvironmentVariable("FAKE_BASH"), "--noprofile --norc -s");
        p.UseShellExecute = false;
        p.RedirectStandardInput = p.RedirectStandardOutput = true;
        p.EnvironmentVariables["ROOT"] = unix;
        p.EnvironmentVariables["MSYS_NO_PATHCONV"] = "1";
        using (Process r = Process.Start(p))
        {
            r.StandardInput.Write("PATH=\"$(cygpath -u \"$ROOT\")/bin:/usr/bin:/bin\"\n" + here + "\n");
            r.StandardInput.Close();
            string got = r.StandardOutput.ReadToEnd().Replace(unix, "");
            r.WaitForExit();
            if (File.Exists(gone) && cmd.Contains(File.ReadAllText(gone))) { File.Delete(gone); Console.Error.WriteLine("adb: error: device offline"); return 1; }   // (it was done, but no answer came)
            Console.Write(got);
            return r.ExitCode;
        }
    }
}
