// H3Linked-Presence.exe: what you do in H3VR2, on Discord: one small program that needs nothing but Windows (after h3vr2_presence.py).
//   Playing H3VR2
//   Campaign: Warehouses
//   Playing with Linked (2 of 4)      in a lobby; alone, only how the last run or challenge ended
// setup.py puts it into %LOCALAPPDATA%\H3-Linked and lets it start with Windows. It reads the log that Venture writes while the game runs, and tells the Discord on this PC.
// It says no names: how many are in the lobby is all it knows. Without the mod in the game it shows nothing. It goes online only after H3VR2 was updated, to ask whether H3-Linked is ready for that (after.cs).
//   --quit: the one that's running ends (an update).   --log FILE: prints what it would show for that log, and ends (tests).
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.IO.Pipes;
using System.Net;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

namespace H3Linked {
class Shown {
    public string What, State;
    public int In, Most;
    public override string ToString() { return What + (State == null ? "" : " | " + State) + (Most > 0 ? " (" + In + " of " + Most + ")" : ""); }
}

/// <summary>What the player is doing, worked out from the log.</summary>
class Game {
    const string Booting = "Booting up", BackInHub = "Back in the Hub", Range = "At the Challenge Range";
    static readonly Dictionary<string, string> Scenes = Map("StartScreen=At the main menu;Hub=In the Hub;Facility=Heading into the Facility;FacilityScoreboard=In Transit;ChallengesRange=" + Range + ";ChallengesRangeLarge=" + Range);
    static readonly Dictionary<string, string> Sandboxes = Map("duney=Duney Range;hangar=Hangar;sniperrange=Sniper Range;indoorrange=Indoor Range");
    // The Facility's levels: the name in the log, the name in the game, and "in" or "on" it
    static readonly Dictionary<string, string> Levels = Map("upperreach=Upper Reach;infectedreach=Infected Reach;offices=Offices;warehouses=Warehouses;habs=Habs;stilts=Stilts;bridge=Bridge");
    static readonly Dictionary<string, string> Challenges = Map("ipscbeginner=Rapid Fire;ipscadvance=Onward!;ipscthewall=Angle Work;ipscdinnerparty=Dinner For One;ipscroom=Around the Corner;ipscdiamond=Symmetry;" +
        "ipscthreegun=Three Gun;ipscclubhouse=House Party;ipscjunglegym=Jungle Gym;ipscclaustrophobia=Funhouse;ipsconboarding1=Tutorial 1 - Un-Dynamic;ipsconboarding2=Tutorial 2 - On Your Feet;" +
        "ipsconboarding3=Tutorial 3 - Which Way?;ipsconboarding4=Tutorial 4 - Single Handed;ipsconboarding5=Tutorial 5 - Empty Handed;alphapistol=Alpha Pistol;alpharifle=Alpha Rifle;alphashotgun=Alpha Shotgun;" +
        "rollingblockaccuracy=Rolling Block - Accuracy;breakactioninduction=Break Action Induction;derringerinduction=Derringer Induction;rollingblockinduction=Rolling Block Induction;" +
        "trapdoorinduction=Trapdoor Induction;fallingblockinduction=Falling Block Induction;pumpactioninduction=Pump Action Induction;boltactioninduction=Bolt Action Induction;" +
        "semipistolinduction=Semi Pistol Induction;openboltinduction=Open Bolt Induction;closedboltinduction=Closed Bolt Induction;dinnerinterrupted=Dinner, Interrupted");
    const double OutcomeSeconds = 300, RewardWindow = 0.5; // how long "Died in..." stays; how soon after the scoreboard a payment means you got out

    static readonly Regex Time = R(@"^\s*(\d+\.\d+)\s"), Start = R(@"\[launch\] Process started"), Exit = R(@"\[launch\] Exit code"),
        Scene = R(@"\[Scene\] Begin loading new scene \S*?(?:SceneDef_|/Scene/)([A-Za-z0-9_]+)"), Campaign = R(@"\[Flags\] .*FacilityFlag/LevelUnlock_"),
        Level = R(@"\[Facility\] Beginning level generation of \S*?FLevel_(?:[A-Za-z]+?\d+_)?([A-Za-z0-9_]+)"), Challenge = R(@"Loaded challenge: \S*?ChallengeDefs/([A-Za-z0-9_]+)"),
        Done = R(@"Challenge completed! Final score: (\d+)"), Failed = R(@"Challenge failed!"), Abandoned = R(@"Challenge abandoned!"), Reward = R(@"\[Economy\] Added currencies|\[Experience\] Awarded"),
        Lobby = R(@"\[H3Coop\] in the lobby: (\d+) of (\d+)"), Alone = R(@"\[H3Coop\] in the lobby: no"), Mod = R(@"\[H3Coop\] ");
    static Regex R(string s) { return new Regex(s, RegexOptions.CultureInvariant); }
    static Dictionary<string, string> Map(string s) {
        var m = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        foreach (string p in s.Split(';')) { int i = p.IndexOf('='); m[p.Substring(0, i)] = p.Substring(i + 1); }
        return m;
    }

    public bool Running;
    bool mod, campaign, rewarded;
    string what, level, result, outcome;
    double now, resultAt, outcomeAt, scoreboardAt = -1;
    int inLobby, most;

    public void Reset(bool running) {
        Running = running;
        mod = campaign = rewarded = false;
        what = level = result = outcome = null;
        scoreboardAt = -1;
        inLobby = most = 0;
    }
    static string Words(string s) {
        string t = Regex.Replace(s, "(?<=[a-z0-9])(?=[A-Z])|_", " ").Trim();
        return t.Length > 0 ? t : s;
    }
    static string Find(Dictionary<string, string> m, string key) { string v; return m.TryGetValue(key, out v) ? v : null; }
    static string SceneText(string s) {
        if (!s.StartsWith("sandbox_", StringComparison.OrdinalIgnoreCase)) return Find(Scenes, s) ?? Words(s);
        return "Sandbox: " + (Find(Sandboxes, s.Substring(8)) ?? Words(s.Substring(8)));
    }

    public void Feed(string line) {
        Match m = Time.Match(line);
        if (m.Success) now = double.Parse(m.Groups[1].Value, CultureInfo.InvariantCulture);
        if (line.IndexOf('[') < 0 && line.IndexOf("hallenge", StringComparison.Ordinal) < 0) return;
        if (Start.IsMatch(line)) { Reset(true); return; }
        if (Exit.IsMatch(line)) { Reset(false); return; }
        if (Mod.IsMatch(line)) {
            mod = true;
            if ((m = Lobby.Match(line)).Success) { inLobby = int.Parse(m.Groups[1].Value); most = int.Parse(m.Groups[2].Value); }
            else if (Alone.IsMatch(line)) inLobby = most = 0;
            return;
        }
        if ((m = Scene.Match(line)).Success) {
            Running = true;
            string s = m.Groups[1].Value;
            if (s == "Hub" && scoreboardAt >= 0 && level != null) {
                outcome = rewarded ? "Extracted from the " + level : "Died " + (level == "Stilts" || level == "Bridge" ? "on" : "in") + " the " + level;
                outcomeAt = now;
                what = BackInHub;
            } else {
                what = SceneText(s);
                if (s != "Hub") outcome = null;
            }
            result = null;
            scoreboardAt = s == "FacilityScoreboard" ? now : -1;
            rewarded = false;
            if (!s.StartsWith("Facility", StringComparison.Ordinal)) { level = null; campaign = false; }
        } else if ((m = Level.Match(line)).Success) {
            Running = true;
            level = Find(Levels, m.Groups[1].Value) ?? Words(m.Groups[1].Value);
            what = (campaign ? "Campaign: " : "Free Play: ") + level; // (a daily run writes just what free play does)
        } else if (Campaign.IsMatch(line)) {
            campaign = true;
            if (level != null) what = "Campaign: " + level;
        } else if ((m = Challenge.Match(line)).Success) {
            string id = m.Groups[1].Value;
            what = "Challenges: " + (Find(Challenges, id) ?? Words(Regex.Replace(id, "^IPSC", "")));
            result = null;
        } else if ((m = Done.Match(line)).Success) { result = "Completed · " + long.Parse(m.Groups[1].Value).ToString("N0", CultureInfo.InvariantCulture) + " pts"; resultAt = now; }
        else if (Failed.IsMatch(line)) { result = "Failed"; resultAt = now; }
        else if (Abandoned.IsMatch(line)) { result = "Abandoned"; resultAt = now; }
        else if (Reward.IsMatch(line) && scoreboardAt >= 0 && now - scoreboardAt <= RewardWindow) rewarded = true;
    }

    /// <summary>null: nothing. In a lobby the second line is the lobby's, so how it ended goes up into the first.</summary>
    public Shown Show() {
        if (!Running || !mod) return null;
        if (outcome != null && now - outcomeAt > OutcomeSeconds) { outcome = null; if (what == BackInHub) what = "In the Hub"; }
        if (result != null && now - resultAt > OutcomeSeconds) { result = null; what = Range; }
        var s = new Shown { What = what ?? Booting, State = outcome ?? result };
        if (most <= 0) return s;
        if (outcome != null) s.What = outcome;
        else if (result != null) s.What += " · " + result;
        s.State = "Playing with Linked";
        s.In = Math.Min(inLobby, most);
        s.Most = most;
        return s;
    }
}

/// <summary>The log Venture starts anew with every game. Opened only for a moment: a handle kept open would stop Venture from moving the old one aside.</summary>
class Log {
    readonly string path;
    long at;
    readonly byte[] b = new byte[256 << 10];
    byte[] head = new byte[0], rest = new byte[0];
    public Log(string path) { this.path = path; }
    public bool Read(Action<string> line) { // false: there's more
        try {
            using (var f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete)) {
                var h = new byte[64];
                int n = f.Read(h, 0, 64);
                Array.Resize(ref h, n);
                if (f.Length < at || !Same(h, head)) { at = 0; rest = new byte[0]; }
                head = h;
                f.Position = at;
                int got = f.Read(b, 0, b.Length), from = 0;
                at += got;
                for (int i = 0; i < got; i++) {
                    if (b[i] != 10) continue;
                    string s = Encoding.UTF8.GetString(rest) + Encoding.UTF8.GetString(b, from, i - from);
                    if (rest.Length > 0) rest = new byte[0];
                    from = i + 1;
                    line(s);
                }
                if (from < got) { int was = rest.Length; Array.Resize(ref rest, was + got - from); Array.Copy(b, from, rest, was, got - from); }
                if (rest.Length > 1 << 20) rest = new byte[0];
                return got < b.Length;
            }
        } catch (IOException) { return true; } // (not there, or being swapped right now)
        catch (UnauthorizedAccessException) { return true; }
    }
    static bool Same(byte[] now, byte[] was) { // (it may have been shorter than 64 when it was looked at first)
        if (was.Length == 0 || now.Length < was.Length) return false;
        for (int i = 0; i < was.Length; i++) if (now[i] != was[i]) return false;
        return true;
    }
}

/// <summary>Discord's own way in for programs on the same PC: a pipe, and short messages.</summary>
class Discord {
    const string App = "1578335218958467104"; // "H3VR2"
    static readonly string Pipe = Environment.GetEnvironmentVariable("H3LINKED_PIPE") ?? "discord-ipc-"; // (the tests have one of their own)
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] [return: MarshalAs(UnmanagedType.Bool)] static extern bool WaitNamedPipe(string name, uint ms);
    NamedPipeClientStream pipe;
    string said = "";
    readonly string party = Guid.NewGuid().ToString("N");
    DateTime again = DateTime.MinValue;

    static string Q(string s) {
        var b = new StringBuilder("\"");
        foreach (char c in s) if (c == '"' || c == '\\') b.Append('\\').Append(c); else if (c < 32 || c > 126) b.Append("\\u").Append(((int)c).ToString("x4")); else b.Append(c);
        return b.Append('"').ToString();
    }
    void Send(int op, string json) {
        byte[] t = Encoding.UTF8.GetBytes(json), b = new byte[8 + t.Length];
        BitConverter.GetBytes(op).CopyTo(b, 0);
        BitConverter.GetBytes(t.Length).CopyTo(b, 4);
        t.CopyTo(b, 8);
        Within(pipe.BeginWrite(b, 0, b.Length, null, null));
        pipe.Flush();
    }
    static void Within(IAsyncResult r) { if (!r.AsyncWaitHandle.WaitOne(5000)) throw new IOException("Discord doesn't answer"); }
    byte[] Take(int n) {
        var b = new byte[n];
        for (int i = 0; i < n;) {
            IAsyncResult r = pipe.BeginRead(b, i, n - i, null, null);
            Within(r);
            int got = pipe.EndRead(r);
            if (got <= 0) throw new IOException("Discord is gone");
            i += got;
        }
        return b;
    }
    string Answer() {
        byte[] h = Take(8);
        int n = BitConverter.ToInt32(h, 4);
        if (n < 0 || n > 1 << 20) throw new IOException("not Discord");
        string t = Encoding.UTF8.GetString(Take(n));
        if (BitConverter.ToInt32(h, 0) == 2) throw new IOException("Discord closed it");
        return t;
    }
    bool Connect() {
        if (pipe != null) return true;
        if (DateTime.UtcNow < again) return false;
        again = DateTime.UtcNow.AddSeconds(15);
        for (int i = 0; i < 10; i++) {
            try {
                if (!WaitNamedPipe(@"\\.\pipe\" + Pipe + i, 1)) continue; // (at once, and without knocking)
                pipe = new NamedPipeClientStream(".", Pipe + i, PipeDirection.InOut, PipeOptions.Asynchronous);
                pipe.Connect(500);
                Send(0, "{\"v\":1,\"client_id\":\"" + App + "\"}");
                if (Answer().IndexOf("\"READY\"", StringComparison.Ordinal) >= 0) { said = ""; return true; }
            } catch (Exception e) { if (!(e is IOException || e is TimeoutException || e is UnauthorizedAccessException || e is InvalidOperationException)) throw; }
            Close();
        }
        return false;
    }
    public void Close() {
        try { if (pipe != null) pipe.Dispose(); } catch (IOException) { }
        pipe = null;
    }
    public void Show(Shown s, long since) {
        string a = "null";
        if (s != null) {
            a = "{\"details\":" + Q(s.What) + (s.State == null ? "" : ",\"state\":" + Q(s.State)) + ",\"timestamps\":{\"start\":" + since + "},\"assets\":{\"large_image\":\"h3vr2\",\"large_text\":" +
                Q("Hot Dogs, Horseshoes & Hand Grenades 2") + "}" + (s.Most > 0 ? ",\"party\":{\"id\":\"" + party + "\",\"size\":[" + s.In + "," + s.Most + "]}" : "") + "}";
        }
        if (a == said || (s == null && pipe == null) || !Connect() || a == said) return;
        try {
            Send(1, "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" + Process.GetCurrentProcess().Id + ",\"activity\":" + a + "},\"nonce\":\"" + Guid.NewGuid() + "\"}");
            Answer();
            said = a;
            if (s == null) Close(); // (nothing is held open while the game is closed)
        } catch (Exception e) {
            if (!(e is IOException || e is InvalidOperationException)) throw;
            Close();
        }
    }
}

static class Program {
    static readonly string Test = Environment.GetEnvironmentVariable("H3LINKED_PIPE") ?? "";
    static readonly string QuitName = "H3Linked-Presence-quit" + Test, OneName = "H3Linked-Presence-one" + Test;
    const int OldOne = 47823; // h3vr2_presence.py's: never two of them at Discord. (It holds the port without listening, so netstat doesn't show it. Not in a test: that has a Discord of its own)

    static string LogPath() {
        string d = Environment.GetEnvironmentVariable("VENTURE_DATA_DIR");
        if (string.IsNullOrEmpty(d)) d = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Venture");
        return Path.Combine(d, "logs", "runtime-com.rustltd.h3vr2.log");
    }
    static bool GameRuns() {
        Process[] all = Process.GetProcessesByName(Test == "" ? "venture-runtime" : "h3pres-game");
        foreach (Process p in all) p.Dispose();
        return all.Length > 0;
    }
    static int Try(string file) {
        var g = new Game();
        string was = "";
        Console.SetOut(new StreamWriter(Console.OpenStandardOutput(), new UTF8Encoding(false)) { AutoFlush = true });
        var log = new Log(file);
        while (!log.Read(l => {
            g.Feed(l);
            Shown s = g.Show();
            string t = s == null ? "nothing" : s.ToString();
            if (t != was) Console.WriteLine(was = t);
        })) { }
        return 0;
    }
    [STAThread]
    static int Main(string[] args) {
        if (args.Length == 2 && args[0] == "--log") return Try(args[1]);
        if (args.Length == 3 && args[0] == "--picture") return After.Picture(args[1], args[2]);
        bool made;
        using (var quit = new EventWaitHandle(false, EventResetMode.ManualReset, QuitName, out made))
        using (var one = new Mutex(false, OneName)) {
            if (args.Length > 0 && args[0] == "--quit") { quit.Set(); Thread.Sleep(1500); quit.Reset(); return 0; }
            try { if (!one.WaitOne(0)) return 0; } catch (AbandonedMutexException) { } // (the one before was ended by force: ours now)
            var old = new TcpListener(IPAddress.Loopback, OldOne);
            try { old.Start(); } catch (SocketException e) { if (Test == "" && e.SocketErrorCode == SocketError.AddressAlreadyInUse) return 0; }
            var log = new Log(LogPath());
            var game = new Game();
            var discord = new Discord();
            long since = 0;
            int turn = 0;
            After.Sharp();
            After.Start(GameRuns, quit);
            do {
                bool was = game.Running;
                while (!log.Read(game.Feed)) { }
                if (game.Running && (turn++ % 5 == 0 || !was) && !GameRuns()) game.Reset(false); // (crashed or closed without a word; or the log of the last time)
                if (game.Running && !was) since = (long)(DateTime.UtcNow - new DateTime(1970, 1, 1)).TotalSeconds;
                discord.Show(game.Show(), since);
            } while (!quit.WaitOne(game.Running ? 1000 : 3000));
            discord.Show(null, 0);
            discord.Close();
            old.Stop();
            one.ReleaseMutex();
        }
        return 0;
    }
}
}
