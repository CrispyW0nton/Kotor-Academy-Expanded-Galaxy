using System.Diagnostics;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using KotorAcademy.Launcher;
using KotorAcademy.Launcher.Core;

int count = 0, failures = 0;
void Check(string name, Action test)
{
    count++;
    try { test(); Console.WriteLine("PASS " + name); }
    catch (Exception e) { failures++; Console.WriteLine("FAIL " + name + ": " + e); }
}
void Equal<T>(T expected, T actual) { if (!EqualityComparer<T>.Default.Equals(expected, actual)) throw new Exception($"Expected {expected}; got {actual}"); }
void Reject<T>(Action action) where T : Exception
{
    try { action(); } catch (T) { return; }
    throw new Exception("Expected " + typeof(T).Name);
}
Check("Malformed numeric INIs use bounded defaults", () =>
{
    var value = PlayerSettings.Read(new IniDocument("garbage\n[Graphics Options]\nWidth=2147483648\nHeight=-1\nFullscreen=banana"), new IniDocument("[kja]\nfirst_person_hfov=NaN"));
    Equal(1920, value.Width); Equal(1080, value.Height); Equal(true, value.Fullscreen); Equal(90, value.FirstPersonFov);
});
Check("Case-insensitive keys and whitespace", () => Equal(1280, new IniDocument("[graphics options]\n width = 1280 ").Integer("Graphics Options", "Width", 1920, 640, 7680)));
Check("Malformed section and comment lines do not crash", () => Equal<string?>(null, new IniDocument("[broken\n#x=y\n;foo\n=no key").Get("kja", "x")));
Check("Only native 0/1 switches accepted", () =>
{
    foreach (var invalid in new[] { "true", "yes", "2", "-1", "1;comment", "999999999999999999999" })
        Equal(false, new IniDocument("[kja]\naction_hud=" + invalid).Boolean("kja", "action_hud", false));
});
Check("First duplicate key is read", () => Equal("0", new IniDocument("[kja]\naction_hud=0\naction_hud=1").Get("kja", "action_hud")));
Check("Unknown lines, comments and CRLF survive", () =>
{
    const string text = ";keep\r\n[kja]\r\naction_hud=0\r\nprivate_debug=7\r\n[unrelated]\r\nx=42\r\n";
    var ini = new IniDocument(text); ini.Set("kja", "action_hud", "1");
    Equal(text.Replace("action_hud=0", "action_hud=1", StringComparison.Ordinal), ini.ToString());
});
Check("Missing key inserted in the right section", () =>
{
    var ini = new IniDocument("[kja]\nkeep=1\n[Other]\nx=9\n"); ini.Set("kja", "action_hud", "1");
    Equal("1", new IniDocument(ini.ToString()).Get("kja", "action_hud"));
    Equal<string?>(null, new IniDocument(ini.ToString()).Get("Other", "action_hud"));
});
Check("Duplicate owned keys normalized across repeated sections", () =>
{
    var ini = new IniDocument("[kja]\naction_hud=0\n[Other]\nx=2\n[kja]\naction_hud=banana"); ini.Set("kja", "action_hud", "1");
    Equal(2, ini.ToString().Split('\n').Count(x => x == "action_hud=1"));
});
Check("New section appended", () => { var ini = new IniDocument("[Other]\nx=2"); ini.Set("kja", "action_hud", "1"); Equal("1", new IniDocument(ini.ToString()).Get("kja", "action_hud")); });
Check("Section comments retained", () => Equal("0", new IniDocument("[kja] ; user note\naction_hud=0").Get("kja", "action_hud")));
Check("INI line injection rejected", () => Reject<ArgumentException>(() => new IniDocument("").Set("kja", "action_hud", "1\r\nunsafe=1")));
Check("NUL and oversized input rejected", () => { Reject<InvalidDataException>(() => new IniDocument("\0")); Reject<InvalidDataException>(() => new IniDocument(new string('x', IniDocument.MaxBytes + 1))); });
Check("Mode and fullscreen use existing native keys", () =>
{
    var game = new IniDocument(""); var bridge = new IniDocument(""); new PlayerSettings(1280, 720, false, false, true, false, 95).Apply(game, bridge);
    Equal("0", game.Get("Kotor Academy", "LiveCombat")); Equal("0", game.Get("Graphics Options", "Fullscreen"));
    Equal("0", game.Get("Display Options", "Fullscreen")); Equal("1", game.Get("Graphics Options", "AllowWindowedMode"));
    Equal("95", bridge.Get("kja", "first_person_hfov")); Equal("0", bridge.Get("kja", "interact_prompt"));
});
Check("Settings range validation", () => Reject<ArgumentOutOfRangeException>(() => new PlayerSettings(1, 720, true, true, true, true, 90).Apply(new IniDocument(""), new IniDocument(""))));
Check("Play uses admission backend with no preview bypass", () =>
{
    var p = LaunchPlan.Build(@"C:\Games\KOTOR II", "launch"); Equal(@"C:\Games\KOTOR II\.kja\runtime\setup\KotorAcademy.exe", p.Executable);
    Equal("launch|--game|C:\\Games\\KOTOR II", string.Join('|', p.Arguments));
});
Check("Play handoff pipes startup stderr and keeps the backend log file-based", () =>
{
    var plan = PlaytestLaunch.Build(PlaytestLaunch.LiveGame, "k2", apply: true, mode: "playtest");
    const string worker = @"C:\KJA Project\launcher_handoff_v002.py";
    const string directory = @"C:\KJA Logs\session-123";
    var start = SessionHandoff.CreateStartInfo(plan, worker, directory);
    Equal(false, start.UseShellExecute);
    Equal(true, start.CreateNoWindow);
    Equal(false, start.RedirectStandardOutput);
    Equal(true, start.RedirectStandardError);
    Equal(false, start.RedirectStandardInput);
    Equal("-u|-B|" + worker + "|" + directory + "|campaign|--campaign|k2|--mode|playtest|--apply", string.Join('|', start.ArgumentList));
});
Check("ArgumentList keeps spaces and metacharacters as data", () =>
{
    var p = LaunchPlan.Build(@"C:\Games\KOTOR II & test", "verify-files", @"C:\Games\SWTOR"); var s = p.StartInfo();
    Equal(false, s.UseShellExecute); Equal(true, s.CreateNoWindow); Equal(5, s.ArgumentList.Count);
    Equal(@"C:\Games\KOTOR II & test", s.ArgumentList[2]); Equal(@"C:\Games\SWTOR", s.ArgumentList[4]);
});
Check("Relative roots and option injection rejected", () =>
{
    Reject<ArgumentException>(() => LaunchPlan.Build("../game", "launch")); Reject<ArgumentException>(() => LaunchPlan.Build("C:\\Games\\K2\" --preview", "launch"));
    Reject<ArgumentException>(() => LaunchPlan.Build("C:\\Games\\K2\n", "launch"));
});
Check("No arbitrary backend operation", () => { Reject<ArgumentException>(() => LaunchPlan.Build(@"C:\Game", "cmd")); Reject<ArgumentException>(() => LaunchPlan.Build(@"C:\Game", "uninstall")); });
Check("SWTOR not forwarded to gameplay", () => Reject<ArgumentException>(() => LaunchPlan.Build(@"C:\Game", "launch", @"C:\SWTOR")));
Check("Play shortcut opens UI without automatic game start", () => { var o = LauncherOptions.Parse(["launch", "--game", @"C:\My Game"], @"C:\ignored"); Equal(false, o.Verify); Equal(@"C:\My Game", o.Game); });
Check("Verify shortcut selects full Verify Files", () => Equal(true, LauncherOptions.Parse(["verify-files", "--game", @"C:\My Game", "--swtor", @"C:\SWTOR"], @"C:\ignored").Verify));
Check("Installed path inference ignores current directory", () => Equal(@"C:\My Game", LauncherOptions.Parse([], @"C:\My Game\.kja\runtime\launcher\").Game));
Check("Unknown, duplicate and incomplete UI flags rejected", () =>
{
    Reject<ArgumentException>(() => LauncherOptions.Parse(["--game"], @"C:\base")); Reject<ArgumentException>(() => LauncherOptions.Parse(["--raw-exe", @"C:\evil"], @"C:\base"));
    Reject<ArgumentException>(() => LauncherOptions.Parse(["--game", @"C:\game", "--game", @"C:\game2"], @"C:\base"));
});
foreach (var line in File.ReadLines(Path.Combine(AppContext.BaseDirectory, "lease-identities_v001.tsv")))
{
    var pair = line.Split('\t'); Check("Shared installer lease identity " + pair[0], () => Equal(pair[1], InstallationLease.Identity(pair[0])));
}
string root = Environment.GetEnvironmentVariable("KJA_TEST_ROOT") ?? throw new Exception("KJA_TEST_ROOT must name a task-owned lane folder.");
root = Path.GetFullPath(root);
Directory.CreateDirectory(root);

void CheckHandoff(string scenario, string reason, int expectedExit, bool held = false, bool junction = false)
{
    Check("Play handoff " + scenario, () =>
    {
        string fixture = Environment.GetEnvironmentVariable("KJA_HANDOFF_FIXTURE")
            ?? throw new InvalidOperationException("KJA_HANDOFF_FIXTURE is required.");
        string python = Environment.GetEnvironmentVariable("KJA_FIXTURE_PYTHON")
            ?? throw new InvalidOperationException("KJA_FIXTURE_PYTHON is required.");
        string project = Path.Combine(root, "handoff-" + scenario);
        if (Directory.Exists(project)) throw new IOException("Choose a fresh fixture root.");
        string physical = Path.Combine(project, "physical");
        Directory.CreateDirectory(physical);
        File.WriteAllText(Path.Combine(project, "case.txt"), scenario);
        string sessionRoot = physical;
        if (junction)
        {
            sessionRoot = Path.Combine(project, "alias");
            var start = new ProcessStartInfo(python) { UseShellExecute = false, CreateNoWindow = true };
            foreach (string arg in new[] { "-B", "-c", "import _winapi,sys; _winapi.CreateJunction(*sys.argv[1:])", physical, sessionRoot })
                start.ArgumentList.Add(arg);
            using var link = Process.Start(start) ?? throw new IOException("Fixture junction helper did not start.");
            if (!link.WaitForExit(10000) || link.ExitCode != 0)
                throw new IOException("Could not set up the fixture junction.");
        }

        var plan = PlaytestLaunch.Build(PlaytestLaunch.LiveGame, "k2", apply: true) with
        {
            Executable = scenario == "python-missing" ? Path.Combine(project, "missing-python.exe") : python,
            WorkingDirectory = project
        };
        var notes = new List<string>();
        using var mutex = held ? new Mutex(false, @"Local\KjaHandoffFixture-" + Path.GetFileName(project)) : null;
        using var timeout = new CancellationTokenSource(TimeSpan.FromSeconds(10));
        var result = SessionHandoff.RunAttemptsAsync(plan, fixture, sessionRoot, () => null,
            () => { }, notes.Add, timeout.Token).GetAwaiter().GetResult();
        Equal(false, result.GameWindowReady);
        Equal(expectedExit, result.ExitCode);
        Equal(held, result.ReservationBusy);
        Equal(held ? 1 : 0, notes.Count(s => s.Contains("Trying again shortly", StringComparison.Ordinal)));
        Equal(true, result.Output.Contains(reason, StringComparison.Ordinal));
        string shownLog = result.Output.Split("Session log: ", StringSplitOptions.None).Last().Trim();
        string[] logs = Directory.GetFiles(physical, "backend.log", SearchOption.AllDirectories);
        Equal(held ? 2 : 1, logs.Length);
        Equal(true, logs.Contains(shownLog.StartsWith(@"\\?\", StringComparison.Ordinal) ? shownLog[4..] : shownLog,
            StringComparer.OrdinalIgnoreCase));
        foreach (string log in logs)
        {
            Equal(true, File.ReadAllText(log).Contains(reason, StringComparison.Ordinal));
            if (held) Equal(false, File.Exists(Path.Combine(Path.GetDirectoryName(log)!, "backend-active.v1")));
        }
        File.WriteAllText(Path.Combine(project, "screen.txt"), result.Output);
    });
}
CheckHandoff("junction", "Fixture backend reached the physical session folder.", 7, junction: true);
CheckHandoff("python-missing", "Python is missing at the configured path", 2);
CheckHandoff("reservation", SessionHandoff.BusyMessage, SessionHandoff.BusyExitCode, held: true);
CheckHandoff("backend-error", "Fixture backend error", 2);
CheckHandoff("early-stderr", "Play backend arguments are invalid", 2);

void Managed(string path)
{
    const string id = "0123456789abcdef0123456789abcdef", receiptHash = "1111111111111111111111111111111111111111111111111111111111111111";
    string control = Path.Combine(path, ".kja"), transaction = Path.Combine(control, "transactions", id); Directory.CreateDirectory(transaction);
    byte[] admission = JsonSerializer.SerializeToUtf8Bytes(new { root = path, transaction = id, receipt_sha256 = receiptHash, status = "COMMITTED" });
    File.WriteAllBytes(Path.Combine(transaction, "admission.json"), admission);
    File.WriteAllText(Path.Combine(control, "current.json"), JsonSerializer.Serialize(new { admission = "transactions/" + id + "/admission.json", receipt = "transactions/" + id + "/receipt.json", sha256 = receiptHash, admission_sha256 = Convert.ToHexStringLower(SHA256.HashData(admission)) }));
}
string Fixture()
{
    string p = Path.Combine(root, Guid.NewGuid().ToString("N")); Directory.CreateDirectory(p);
    Managed(p);
    File.WriteAllText(Path.Combine(p, "swkotor2.ini"), ";user comment\r\n[Graphics Options]\r\nWidth=1280\r\nHeight=720\r\n", new UTF8Encoding(true));
    Directory.CreateDirectory(Path.Combine(p, "patches"));
    File.WriteAllText(Path.Combine(p, "patches", "kja_bridge.ini"), "[kja]\r\naction_hud=1\r\nprivate_key=777\r\n", new UnicodeEncoding(false, true)); return p;
}
Check("Loading settings never rewrites malformed values", () =>
{
    string p = Fixture(), file = Path.Combine(p, "swkotor2.ini"); File.AppendAllText(file, "Fullscreen=banana"); var before = File.ReadAllBytes(file); _ = new SettingsStore(p).Values;
    Equal(Convert.ToHexString(SHA256.HashData(before)), Convert.ToHexString(SHA256.HashData(File.ReadAllBytes(file))));
});
Check("Save preserves encodings, unknown keys and exact backups", () =>
{
    string p = Fixture(); var before = File.ReadAllBytes(Path.Combine(p, "swkotor2.ini")); var store = new SettingsStore(p); var backups = store.Save(store.Values with { Width = 1600 });
    Equal(2, backups.Count); Equal(Convert.ToHexString(before), Convert.ToHexString(File.ReadAllBytes(backups[0])));
    Equal(true, File.ReadAllBytes(Path.Combine(p, "swkotor2.ini")).AsSpan().StartsWith(new byte[] { 0xef, 0xbb, 0xbf }));
    Equal(true, File.ReadAllBytes(Path.Combine(p, "patches", "kja_bridge.ini")).AsSpan().StartsWith(new byte[] { 0xff, 0xfe }));
    Equal("777", new IniSnapshot(Path.Combine(p, "patches", "kja_bridge.ini")).Document.Get("kja", "private_key"));
});
Check("Concurrent user edits refuse before replacing either file", () =>
{
    string p = Fixture(); var store = new SettingsStore(p); string file = Path.Combine(p, "swkotor2.ini"); File.AppendAllText(file, "\r\n;later edit");
    Reject<IOException>(() => store.Save(store.Values)); Equal(true, File.ReadAllText(file).Contains(";later edit", StringComparison.Ordinal)); Equal(0, Directory.GetFiles(p, "*.kja-backup-*").Length);
});
Check("Unfinished installer transaction refuses settings writes", () =>
{
    string p = Fixture(); Directory.CreateDirectory(Path.Combine(p, ".kja")); File.WriteAllText(Path.Combine(p, ".kja", "update.json"), "{}"); Reject<IOException>(() => new SettingsStore(p));
});
Check("Missing INI is never created implicitly", () =>
{
    string p = Path.Combine(root, Guid.NewGuid().ToString("N")); Directory.CreateDirectory(p); Managed(p);
    Reject<FileNotFoundException>(() => new SettingsStore(p)); Equal(0, Directory.GetFiles(p).Length);
});
Check("Legacy CP1252 user comments survive", () =>
{
    string p = Fixture(), file = Path.Combine(p, "swkotor2.ini"); File.WriteAllBytes(file, [59, 32, 233, 13, 10]); var store = new SettingsStore(p); store.Save(store.Values); Equal((byte)233, File.ReadAllBytes(file)[2]);
});
Check("Held installer lease blocks settings on another thread", () =>
{
    string p = Fixture(); var store = new SettingsStore(p); using var held = new InstallationLease(p); Task.Run(() => Reject<IOException>(() => store.Save(store.Values))).GetAwaiter().GetResult();
});
Check("Second-file failure restores the first INI and retains backups", () =>
{
    string p = Fixture(); var store = new SettingsStore(p); string game = Path.Combine(p, "swkotor2.ini");
    byte[] before = File.ReadAllBytes(game);
    using var held = new FileStream(Path.Combine(p, "patches", "kja_bridge.ini"), FileMode.Open, FileAccess.Read, FileShare.Read);
    Reject<IOException>(() => store.Save(store.Values with { Width = 1600 }));
    Equal(Convert.ToHexString(before), Convert.ToHexString(File.ReadAllBytes(game)));
    Equal(1, Directory.GetFiles(p, "swkotor2.ini.kja-backup-*").Length);
});
Check("Existing Display Options resolution is read and kept in sync", () =>
{
    var game = new IniDocument("[Display Options]\r\nWidth=1600\r\nHeight=900\r\n"); var bridge = new IniDocument("");
    var settings = PlayerSettings.Read(game, bridge); Equal(1600, settings.Width); Equal(900, settings.Height);
    (settings with { Width = 1280, Height = 720 }).Apply(game, bridge);
    Equal("1280", game.Get("Display Options", "Width")); Equal("1280", game.Get("Graphics Options", "Width"));
});
Check("Unmanaged director installs and changed admission records refuse settings", () =>
{
    string p = Path.Combine(root, Guid.NewGuid().ToString("N")); Directory.CreateDirectory(p); Reject<IOException>(() => new SettingsStore(p));
    p = Fixture(); File.AppendAllText(Path.Combine(p, ".kja", "transactions", "0123456789abcdef0123456789abcdef", "admission.json"), " ");
    Reject<IOException>(() => new SettingsStore(p));
});
Check("New WPF executable path matches installer contract", () => Equal(".kja/runtime/launcher/KotorAcademyExpandedGalaxy.exe", LaunchPlan.LauncherRelativePath));
Check("Missing campaign flag leaves KOTOR I unavailable", () => Equal<Campaign?>(null, CampaignCatalog.Load(Fixture()).Kotor1));
Check("Disabled campaign flag needs no installed KOTOR I root", () =>
    Equal<Campaign?>(null, CampaignCatalog.Parse(@"C:\Game", "{\"schema\":1,\"kotor1\":{\"enabled\":false,\"game_root\":null}}").Kotor1));
Check("Enabled campaign routes through the same admission owner", () =>
{
    var campaigns = CampaignCatalog.Parse(@"C:\Game", "{\"schema\":1,\"kotor1\":{\"enabled\":true,\"game_root\":\"C:\\\\K1 Campaign\"}}");
    var plan = LaunchPlan.Build(campaigns.Kotor1!.GameRoot, "launch");
    Equal(@"C:\K1 Campaign", plan.Arguments[2]); Equal(3, plan.Arguments.Count);
    Equal(@"C:\K1 Campaign\.kja\runtime\setup\KotorAcademy.exe", plan.Executable);
});
Check("Unqualified relative, missing and same-root campaigns refuse", () =>
{
    foreach (var game in new[] { "relative", "" })
        Reject<ArgumentException>(() => CampaignCatalog.Parse(@"C:\Game", JsonSerializer.Serialize(new { schema = 1, kotor1 = new { enabled = true, game_root = game } })));
    Reject<InvalidDataException>(() => CampaignCatalog.Parse(@"C:\Game", JsonSerializer.Serialize(new { schema = 1, kotor1 = new { enabled = true, game_root = @"C:\Game" } })));
});
Check("Malformed, oversized, unknown and duplicate campaign manifests fail closed", () =>
{
    foreach (var json in new[] { "{", "{\"schema\":2}", "{\"schema\":1,\"schema\":1}", "{\"schema\":1,\"kotor1\":{\"enabled\":true,\"enabled\":false}}", new string(' ', 17000) })
    {
        string p = Fixture(), file = Path.Combine(p, ".kja", "runtime", "launcher", "campaigns_v001.json");
        Directory.CreateDirectory(Path.GetDirectoryName(file)!); File.WriteAllText(file, json);
        var catalog = CampaignCatalog.Load(p); Equal<Campaign?>(null, catalog.Kotor1); Equal(true, catalog.Warning != null);
    }
});
Check("Controller accept and back activate only on edges", () =>
{
    var input = new NavigationInput(); Equal(NavigationAction.Accept, input.Poll(16, 0).Single());
    Equal(0, input.Poll(16, 9999).Count); input.Poll(0, 10000);
    Equal(NavigationAction.Accept, input.Poll(16, 10001).Single());
    Equal(NavigationAction.Back, input.Poll(32, 10002).Single());
});
Check("Controller directions delay and repeat; disconnect resets", () =>
{
    var input = new NavigationInput(); Equal(NavigationAction.Next, input.Poll(2, 0).Single());
    Equal(0, input.Poll(2, 359).Count); Equal(NavigationAction.Next, input.Poll(2, 360).Single());
    Equal(0, input.Poll(2, 489).Count); Equal(NavigationAction.Next, input.Poll(2, 490).Single());
    input.Reset(); Equal(NavigationAction.Next, input.Poll(2, 500).Single());
});
Check("Controller diagonals yield one navigation move per poll", () => Equal(1, new NavigationInput().Poll(15, 0).Count));
Check("Single-instance guard refuses a second thread on the same installation", () =>
{
    string game = Fixture(); using var first = new LauncherInstance(game); Equal(true, first.IsOwner);
    Task.Run(() => { using var second = new LauncherInstance(game); Equal(false, second.IsOwner); }).GetAwaiter().GetResult();
});
Check("Single-instance guard permits independent installations", () =>
{
    using var first = new LauncherInstance(Fixture());
    Task.Run(() => { using var second = new LauncherInstance(Fixture()); Equal(true, second.IsOwner); }).GetAwaiter().GetResult();
});
Check("Playtest defaults to a read-only plan", () =>
{
    var p = PlaytestLaunch.Build(PlaytestLaunch.LiveGame, "k2");
    Equal(PlaytestLaunch.Python, p.Executable); Equal(false, p.Arguments.Contains("--apply"));
    Equal("k2", p.Arguments[4]); Equal(PlaytestLaunch.Project, p.WorkingDirectory);
    string driver = Path.Combine(PlaytestLaunch.Project, "research", "expanded_galaxy_20261116", "LAUNCHK1_07", "delivery_v003", "launch_mods_v010.py");
    Equal(driver, p.Arguments[2]);
    Equal(Path.Combine(Path.GetDirectoryName(driver)!, "K1_FOLDER_v001.json"), PlaytestLaunch.FolderRecord);
});
Check("Explicit Play uses keeper driver with a typed K1 selection", () =>
{
    var p = PlaytestLaunch.Build(PlaytestLaunch.LiveGame, "k1", apply: true);
    Equal(true, p.Arguments.Contains("--apply")); Equal("k1", p.Arguments[4]);
    Equal(PlaytestLaunch.Driver, p.Arguments[2]); Equal(false, p.StartInfo().UseShellExecute);
});
Check("Playtest refuses other game installations", () => Reject<ArgumentException>(() => PlaytestLaunch.Build(@"C:\Other Game", "k2")));
Check("Playtest refuses campaign argument injection", () => Reject<ArgumentException>(() => PlaytestLaunch.Build(PlaytestLaunch.LiveGame, "k2 --preview")));
Check("Missing record leaves K1 unavailable even with a legacy marker", () =>
{
    string p = Fixture(); Directory.CreateDirectory(Path.Combine(p, ".kja", "profiles", "k1"));
    var c = PlaytestLaunch.LoadCampaigns(p, Path.Combine(p, "missing.json"));
    Equal<Campaign?>(null, c.Kotor1); Equal("k2", c.Kotor2.Id);
});
Check("Record enables K1 in its separate folder and changed EXE disables it", () =>
{
    string p = Fixture(), k1 = Fixture(), record = Path.Combine(p, "K1_FOLDER_v001.json");
    File.WriteAllText(Path.Combine(k1, "swkotor2.exe"), "fixture exe");
    string sha = Convert.ToHexString(SHA256.HashData(File.ReadAllBytes(Path.Combine(k1, "swkotor2.exe"))));
    File.WriteAllText(record, JsonSerializer.Serialize(new { path = k1, built_date = "2026-11-17", exe_sha256 = sha }));
    var c = PlaytestLaunch.LoadCampaigns(p, record); Equal("k1", c.Kotor1!.Id); Equal(k1, c.Kotor1.GameRoot);
    File.AppendAllText(Path.Combine(k1, "swkotor2.exe"), "changed");
    Equal<Campaign?>(null, PlaytestLaunch.LoadCampaigns(p, record).Kotor1);
});
Check("Malformed or duplicate record refuses K1", () =>
{
    string p = Fixture(), record = Path.Combine(p, "K1_FOLDER_v001.json");
    File.WriteAllText(record, "{\"path\":\"x\",\"path\":\"y\"}");
    Equal<Campaign?>(null, PlaytestLaunch.LoadCampaigns(p, record).Kotor1);
});
Check("Verify continues using the setup verification owner", () => Equal("verify-files", LaunchPlan.Build(PlaytestLaunch.LiveGame, "verify-files").Arguments[0]));
Check("Player mode is the default and strict mode is explicit", () =>
{
    Equal("player", LauncherOptions.Parse([], @"C:\base").Mode);
    Equal("playtest", LauncherOptions.Parse(["--mode", "playtest"], @"C:\base").Mode);
    Equal(true, PlaytestLaunch.Build(PlaytestLaunch.LiveGame, "k1").Arguments.Contains("player"));
    Equal(true, PlaytestLaunch.Build(PlaytestLaunch.LiveGame, "k2", mode: "playtest").Arguments.Contains("playtest"));
});
Check("Repair is an explicit separate backend action", () =>
{
    Equal(true, PlaytestLaunch.ModAction(PlaytestLaunch.LiveGame, "k1", "repair").Arguments.Contains("--repair"));
    Equal(false, PlaytestLaunch.Build(PlaytestLaunch.LiveGame, "k1", apply: true).Arguments.Contains("--repair"));
    Reject<ArgumentException>(() => PlaytestLaunch.ModAction(PlaytestLaunch.LiveGame, "k1", "uninstall"));
});
Console.WriteLine($"{count - failures}/{count} tests passed; no game or backend process was started.");
return failures == 0 ? 0 : 1;
