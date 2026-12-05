using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace KotorAcademy.Launcher;

/// <summary>
/// Storage optimisation (director Dec 2-3: "space optimization is also highly important"; "the most important thing is that there is a
/// functional release up at all times"). Runs in the background after each update (its marker records the installed build), at low
/// priority, never blocks Play:
///  1. deletes the "removed" folders finished updates left in .kja-setup-work, and every file named in a retired_*.json list shipped
///     beside the launcher, but ONLY when its SHA-256 still equals the listed one; a player's own file of that name is kept and stays
///     in charge (our new .tpc of the same name is renamed aside so the engine keeps showing the player's texture);
///  2. KOTOR I movies byte-identical to the KOTOR II ones become hard links (NTFS); updates and repair write a new file and rename it,
///     which un-shares that one file;
///  3. (only if storage_share_override_v1.flag is shipped beside the launcher) the same for large identical Override textures / models;
///  4. Windows file compression (XPRESS8K) on game data; skips movies, sounds, pk3, saves, settings, logs and the Jedi Academy home.
/// Every step is safe to interrupt: deletions only touch files the build no longer uses, links are made under a temporary name and
/// renamed over the old file, compression is per file.
/// v005 (Dec 5 2026, player report: 190 GB, never shrank): RESUMABLE. Play (or closing the launcher) stops the job, and before v005 it
/// started over at every launcher start, so a player who pressed Play within the first hour never got the space back. Now every
/// finished step, linked movie and compressed folder is recorded in .kja-setup/storage_progress_v1.json (per installed build), and the
/// next launcher start continues from there. A drive that cannot do it (not NTFS) is said once, in plain words, and not retried.
/// v006 (Dec 5 2026): fast on installs Setup v35 compressed while installing: files already compressed are skipped, and movie
/// pairs that are already one file (hard link) are not read again.
/// </summary>
internal static class StorageMaintenance
{
    private const string Marker = ".kja-setup/storage_v1.json";
    private const string ProgressFile = ".kja-setup/storage_progress_v1.json";   // v005
    private static readonly string[] SkipDirs = ["movies", "saves", "ja_home", ".kja-setup", ".kja-setup-work", "gameinprogress", "logs", "log"];
    private static readonly string[] SkipExt = [".ini", ".log", ".cfg", ".txt", ".json", ".bik", ".tmp", ".kjatmp", ".part", ".pk3", ".wav", ".mp3", ".kjalink"];
    private static readonly string[] ShareExt = [".tpc", ".tga", ".mdl", ".mdx"];
    private const string Later = " · continues next time you open the launcher";

    private static string LauncherDir(string root) => Path.Combine(root, "game", ".kja", "runtime", "launcher");

    private static string InstalledIndex(string root)
    {
        try
        {
            using var doc = JsonDocument.Parse(File.ReadAllText(Path.Combine(root, ".kja-setup", "installed.json")));
            return doc.RootElement.TryGetProperty("index_sha256", out var v) ? v.GetString() ?? "" : "";
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or JsonException) { return ""; }
    }

    /// <summary>True when the job has not run yet for the build that is installed now.</summary>
    public static bool Needed(string installRoot)
    {
        try
        {
            string path = Path.Combine(installRoot, Marker);
            if (!File.Exists(path)) return true;
            using var doc = JsonDocument.Parse(File.ReadAllText(path));
            return !doc.RootElement.TryGetProperty("index", out var v) || v.GetString() != InstalledIndex(installRoot);
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or JsonException) { return true; }
    }

    /// <summary>v005: what is finished so far for one installed build. Saved at most every few seconds and whenever a step ends or the
    /// job stops; a launcher killed in between redoes at most those few seconds of work, which is safe (see the summary).</summary>
    private sealed class Job
    {
        public string Root = "", Index = "";
        public readonly HashSet<string> Steps = new(StringComparer.Ordinal);
        public readonly HashSet<string> Done = new(StringComparer.OrdinalIgnoreCase);
        public long Purged, Shared;
        public int Compressed;
        private DateTime saved = DateTime.MinValue;

        public static Job Load(string root, string index)
        {
            var job = new Job { Root = root, Index = index };
            try
            {
                string path = Path.Combine(root, ProgressFile);
                if (!File.Exists(path)) return job;
                var node = JsonNode.Parse(File.ReadAllText(path));
                if (node is null || node["index"]?.GetValue<string>() != index) return job;   // another build: start over
                foreach (var s in node["steps"]?.AsArray() ?? new JsonArray()) if (s?.GetValue<string>() is { } v) job.Steps.Add(v);
                foreach (var s in node["done"]?.AsArray() ?? new JsonArray()) if (s?.GetValue<string>() is { } v) job.Done.Add(v);
                job.Purged = node["purged"]?.GetValue<long>() ?? 0;
                job.Shared = node["shared"]?.GetValue<long>() ?? 0;
                job.Compressed = node["compressed"]?.GetValue<int>() ?? 0;
            }
            catch (Exception error) when (error is IOException or UnauthorizedAccessException or JsonException or InvalidOperationException
                                              or FormatException)
            {
                return new Job { Root = root, Index = index };   // unreadable record: start over (every step is safe to repeat)
            }
            return job;
        }

        public void Save(bool now = false)
        {
            if (!now && DateTime.UtcNow - saved < TimeSpan.FromSeconds(5)) return;
            saved = DateTime.UtcNow;
            try
            {
                var o = new JsonObject
                {
                    ["index"] = Index,
                    ["steps"] = new JsonArray(Steps.Select(s => (JsonNode?)JsonValue.Create(s)).ToArray()),
                    ["done"] = new JsonArray(Done.Select(s => (JsonNode?)JsonValue.Create(s)).ToArray()),
                    ["purged"] = Purged,
                    ["shared"] = Shared,
                    ["compressed"] = Compressed,
                    ["saved"] = DateTime.Now.ToString("s"),
                };
                string path = Path.Combine(Root, ProgressFile);
                Directory.CreateDirectory(Path.GetDirectoryName(path)!);
                File.WriteAllText(path + ".tmp", o.ToJsonString());
                File.Move(path + ".tmp", path, true);
            }
            catch (Exception error) when (error is IOException or UnauthorizedAccessException) { }
        }
    }

    /// <summary>Runs (or continues) the job and returns the status line to show when it has finished.</summary>
    public static async Task<string> RunAsync(string installRoot, IProgress<string> progress, CancellationToken cancel)
    {
        return await Task.Run(() =>
        {
            string index = InstalledIndex(installRoot);
            var job = Job.Load(installRoot, index);
            bool finished = false;
            try
            {
                if (!job.Steps.Contains("purge")) { Purge(job, progress, cancel); job.Steps.Add("purge"); job.Save(true); }
                bool ntfs = Ntfs(installRoot);
                if (ntfs)
                {
                    if (!job.Steps.Contains("movies")) { ShareMovies(job, progress, cancel); job.Steps.Add("movies"); job.Save(true); }
                    if (File.Exists(Path.Combine(LauncherDir(installRoot), "storage_share_override_v1.flag")) && !job.Steps.Contains("override"))
                    { ShareOverride(job, progress, cancel); job.Steps.Add("override"); job.Save(true); }
                    if (!job.Steps.Contains("compress")) { Compress(job, progress, cancel); job.Steps.Add("compress"); job.Save(true); }
                }
                string summary = $"purged {job.Purged / 1_000_000} MB, shared movies {job.Shared / 1_000_000} MB, compressed {job.Compressed} folders";
                string line = ntfs ? "Storage optimized · " + summary
                    : $"Space saving needs an NTFS drive. This install is on a {DriveFormat(installRoot)} drive, so it keeps its full size.";
                try
                {
                    Directory.CreateDirectory(Path.Combine(installRoot, ".kja-setup"));
                    File.WriteAllText(Path.Combine(installRoot, Marker), JsonSerializer.Serialize(new Dictionary<string, string>
                        { ["done"] = DateTime.Now.ToString("s"), ["index"] = index, ["summary"] = ntfs ? summary : summary + " (not NTFS)" }));
                    File.Delete(Path.Combine(installRoot, ProgressFile));
                }
                catch (Exception error) when (error is IOException or UnauthorizedAccessException) { }
                finished = true;
                return line;
            }
            finally
            {
                if (!finished) job.Save(true);   // stopped (Play / close) or failed: keep what is done for the next start
            }
        }, cancel);
    }

    private static void Purge(Job job, IProgress<string> progress, CancellationToken cancel)
    {
        string root = job.Root;
        string work = Path.Combine(root, ".kja-setup-work");
        if (Directory.Exists(work))
            foreach (string update in Directory.EnumerateDirectories(work, "update_*"))
            {
                cancel.ThrowIfCancellationRequested();
                string removed = Path.Combine(update, "removed");
                if (!Directory.Exists(removed)) continue;
                progress.Report("Freeing space from earlier updates…" + Later);
                try
                {
                    long bytes = 0;
                    foreach (var file in new DirectoryInfo(removed).EnumerateFiles("*", SearchOption.AllDirectories)) bytes += file.Length;
                    Directory.Delete(removed, true);
                    job.Purged += bytes;
                }
                catch (Exception error) when (error is IOException or UnauthorizedAccessException) { }
            }
        string launcher = LauncherDir(root);
        if (!Directory.Exists(launcher)) return;
        foreach (string list in Directory.EnumerateFiles(launcher, "retired_*.json"))
        {
            JsonDocument doc;
            try { doc = JsonDocument.Parse(File.ReadAllText(list)); }
            catch (Exception error) when (error is IOException or UnauthorizedAccessException or JsonException) { continue; }
            using (doc)
                foreach (var row in doc.RootElement.EnumerateArray())
                {
                    cancel.ThrowIfCancellationRequested();
                    string? rel = row.TryGetProperty("path", out var p) ? p.GetString() : null;
                    string? sha = row.TryGetProperty("sha256", out var s) ? s.GetString() : null;
                    if (rel is null || sha is null || rel.Contains("..")) continue;
                    string full = Path.Combine(root, rel.Replace('/', Path.DirectorySeparatorChar));
                    try
                    {
                        if (!File.Exists(full)) continue;
                        progress.Report("Removing textures this version replaced…" + Later);
                        long size = new FileInfo(full).Length;
                        bool ours;
                        using (var stream = File.OpenRead(full))
                            ours = string.Equals(Convert.ToHexString(SHA256.HashData(stream)), sha, StringComparison.OrdinalIgnoreCase);
                        if (!ours)
                        {
                            // The player's own texture under this name: keep it in charge. Our new .tpc of the same name would win in the
                            // engine, so it is set aside (renamed, not deleted); Repair can restore it if the player wants ours back.
                            string tpc = Path.ChangeExtension(full, ".tpc");
                            if (File.Exists(tpc) && !File.Exists(tpc + ".kja-off")) File.Move(tpc, tpc + ".kja-off");
                            continue;
                        }
                        File.Delete(full);
                        job.Purged += size;
                    }
                    catch (Exception error) when (error is IOException or UnauthorizedAccessException) { }
                }
        }
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct FileId { public uint Attributes; public long Created, Accessed, Written; public uint Volume, SizeHigh, SizeLow, Links, IndexHigh, IndexLow; }

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool GetFileInformationByHandle(Microsoft.Win32.SafeHandles.SafeFileHandle file, out FileId info);

    /// <summary>v006: true when both names are the same file on disk (already linked).</summary>
    private static bool SameFile(string a, string b)
    {
        try
        {
            using var x = File.OpenHandle(a, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
            using var y = File.OpenHandle(b, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
            return GetFileInformationByHandle(x, out var i) && GetFileInformationByHandle(y, out var j) &&
                i.Volume == j.Volume && i.IndexHigh == j.IndexHigh && i.IndexLow == j.IndexLow;
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException) { return false; }
    }

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern bool CreateHardLink(string newFile, string existingFile, IntPtr security);

    private static string DriveFormat(string root)
    {
        try { return new DriveInfo(Path.GetPathRoot(Path.GetFullPath(root))!).DriveFormat; }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or ArgumentException) { return "non-NTFS"; }
    }

    private static bool Ntfs(string root) => string.Equals(DriveFormat(root), "NTFS", StringComparison.OrdinalIgnoreCase);

    private static void LinkIdentical(Job job, string key, string fromDir, string toDir, Func<string, bool> eligible, string message,
        IProgress<string> progress, CancellationToken cancel)
    {
        var all = Directory.EnumerateFiles(fromDir).Where(eligible).ToList();
        int n = 0;
        foreach (string one in all)
        {
            cancel.ThrowIfCancellationRequested();
            n++;
            string done = key + ":" + Path.GetFileName(one);
            if (job.Done.Contains(done)) continue;   // v005: linked (or checked) in an earlier session
            string other = Path.Combine(toDir, Path.GetFileName(one));
            try
            {
                var a = new FileInfo(one); var b = new FileInfo(other);
                if (b.Exists && a.Length == b.Length && a.Length >= 1_000_000 && !SameFile(one, other))   // v006: linked already
                {
                    progress.Report($"{message} {n} of {all.Count}{Later}");
                    if (SameBytes(one, other))
                    {
                        string temp = one + ".kjalink";
                        if (File.Exists(temp)) File.Delete(temp);
                        if (CreateHardLink(temp, other, IntPtr.Zero))
                        {
                            File.Move(temp, one, true);
                            job.Shared += a.Length;
                        }
                    }
                }
                job.Done.Add(done);
                job.Save();
            }
            catch (Exception error) when (error is IOException or UnauthorizedAccessException) { }
        }
    }

    private static void ShareMovies(Job job, IProgress<string> progress, CancellationToken cancel)
    {
        string k2 = Path.Combine(job.Root, "game", "Movies"), k1 = Path.Combine(job.Root, "k1game", "Movies");
        if (!Directory.Exists(k2) || !Directory.Exists(k1)) return;
        LinkIdentical(job, "movie", k1, k2, _ => true, "Sharing identical movies between the campaigns…", progress, cancel);
    }

    private static void ShareOverride(Job job, IProgress<string> progress, CancellationToken cancel)
    {
        string k2 = Path.Combine(job.Root, "game", "Override"), k1 = Path.Combine(job.Root, "k1game", "Override");
        if (!Directory.Exists(k2) || !Directory.Exists(k1)) return;
        LinkIdentical(job, "override", k1, k2, f => ShareExt.Contains(Path.GetExtension(f).ToLowerInvariant()),
            "Sharing identical textures and models between the campaigns…", progress, cancel);
    }

    private static bool SameBytes(string a, string b)
    {
        using var x = File.OpenRead(a); using var y = File.OpenRead(b);
        return SHA256.HashData(x).AsSpan().SequenceEqual(SHA256.HashData(y));
    }

    private static void Compress(Job job, IProgress<string> progress, CancellationToken cancel)
    {
        string root = job.Root;
        // v005: list the folders first (names only), so the status line can say how far it is and finished folders are skipped
        var dirs = new List<string>();
        var stack = new Stack<string>(); stack.Push(root);
        while (stack.Count > 0)
        {
            cancel.ThrowIfCancellationRequested();
            string dir = stack.Pop();
            string name = Path.GetFileName(dir).ToLowerInvariant();
            if (dir != root && SkipDirs.Contains(name)) continue;
            dirs.Add(dir);
            try { foreach (string sub in Directory.EnumerateDirectories(dir)) stack.Push(sub); }
            catch (Exception error) when (error is IOException or UnauthorizedAccessException) { }
        }
        int seen = 0;
        foreach (string dir in dirs)
        {
            cancel.ThrowIfCancellationRequested();
            seen++;
            string done = "compress:" + Path.GetRelativePath(root, dir).Replace('\\', '/');
            if (job.Done.Contains(done)) continue;
            progress.Report($"Compressing game files to save space… {seen * 100 / Math.Max(1, dirs.Count)}%{Later}");
            List<string> files;
            try
            {
                // v006: a file Setup (v35) or an earlier run already compressed is a WOF reparse point or carries the Compressed flag
                files = Directory.EnumerateFiles(dir).Select(f => new FileInfo(f)).Where(f => !SkipExt.Contains(f.Extension.ToLowerInvariant())
                    && f.Length >= 4096 && (f.Attributes & (FileAttributes.ReparsePoint | FileAttributes.Compressed)) == 0)
                    .Select(f => f.Name).ToList();
            }
            catch (Exception error) when (error is IOException or UnauthorizedAccessException) { continue; }
            for (int i = 0; i < files.Count; i += 60)
            {
                cancel.ThrowIfCancellationRequested();
                var info = new ProcessStartInfo("compact.exe") { WorkingDirectory = dir, UseShellExecute = false, CreateNoWindow = true,
                    RedirectStandardOutput = true, RedirectStandardError = true };
                foreach (string arg in new[] { "/c", "/exe:xpress8k", "/i", "/q" }.Concat(files.Skip(i).Take(60))) info.ArgumentList.Add(arg);
                try
                {
                    using var run = Process.Start(info);
                    if (run is null) continue;
                    try { run.PriorityClass = ProcessPriorityClass.BelowNormal; } catch (Exception error) when (error is InvalidOperationException or System.ComponentModel.Win32Exception) { }
                    run.StandardOutput.ReadToEnd(); run.StandardError.ReadToEnd();
                    run.WaitForExit();
                }
                catch (System.ComponentModel.Win32Exception) { return; }   // no compact.exe: nothing more this step can do
            }
            job.Done.Add(done);
            job.Compressed++;
            job.Save();
        }
    }
}
