using System.ComponentModel;
using System.Diagnostics;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using Microsoft.Win32.SafeHandles;

[assembly: InternalsVisibleTo("Launcher.Tests")]

namespace KotorAcademy.Launcher.Core;

public sealed record SessionHandoffResult(bool GameWindowReady, int ExitCode, string Output, bool ReservationBusy = false);

public static class SessionHandoff
{
    private const string ActiveMarker = "backend-active.v1";
    private const string ReadyMarker = "game-window-ready.v1";
    private const string LogName = "backend.log";
    private const string PinsName = "BACKEND_PINS_v002.json";
    internal const string BusyMessage = "A Kotor Academy session is already active or finishing cleanup.";
    internal const int BusyExitCode = 23;
    private static readonly string[] Reservations =
    [
        @"Local\KotorAcademyLauncherHandoffV001",
        @"Local\ExpandedGalaxyCampaignChainV001",
        @"Local\KotorAcademyPlaytest"
    ];

    internal sealed record SessionBlock(string Message, bool ReservationBusy = false);

    public static string? ActiveSessionMessage(string game) => CheckActiveSession(game)?.Message;

    private static SessionBlock? CheckActiveSession(string game)
    {
        foreach (string name in Reservations)
        {
            if (!Mutex.TryOpenExisting(name, out var mutex)) continue;
            mutex.Dispose();
            return new(BusyMessage + " Quit the game and wait for cleanup.", ReservationBusy: true);
        }
        foreach (string name in new[] { "swkotor2", "swkotor", "BasiliskLauncher", "openjk_sp.x86", "openjk_sp.x86_64", "jasp" })
        {
            var processes = Process.GetProcessesByName(name);
            foreach (var process in processes) process.Dispose();
            if (processes.Length != 0)
                return new("A game or its launch process is already running. Close it before retrying.");
        }
        string reservation = Path.Combine(game, "patches", "k2_session_lock.json");
        SafePath.NoLinks(reservation);
        return File.Exists(reservation)
            ? new(BusyMessage + " If it persists, ask the coordinator to review the reservation.", ReservationBusy: true)
            : null;
    }

#if KJA_LEGACY_LAUNCH_TESTS
    public static ProcessStartInfo CreateStartInfo(LaunchPlan plan, string worker, string directory)
    {
        if (plan.Arguments.Count < 6 ||
            plan.Arguments[0] != "-u" || plan.Arguments[1] != "-B" || plan.Arguments[2] != PlaytestLaunch.Driver ||
            !plan.Arguments.Contains("--apply"))
            throw new ArgumentException("The launch plan does not use the reviewed play backend.");
        string route = Path.GetFileName(PlaytestLaunch.Driver) switch
        {
            "launch_playtest_v004.py" => "legacy",
            "launch_mods_v007.py" => "mods",
            "launch_mods_v010.py" => "campaign",
            _ => throw new ArgumentException("The play backend is missing a reviewed hand-off binding.")
        };
        var start = new ProcessStartInfo(plan.Executable)
        {
            WorkingDirectory = plan.WorkingDirectory,
            UseShellExecute = false,
            CreateNoWindow = true,
            RedirectStandardError = true,
            StandardErrorEncoding = Encoding.UTF8
        };
        start.Environment["PYTHONIOENCODING"] = "utf-8";
        foreach (string argument in new[] { "-u", "-B", worker, directory, route }.Concat(plan.Arguments.Skip(3)))
            start.ArgumentList.Add(argument);
        return start;
    }

    public static Task<SessionHandoffResult> RunAsync(LaunchPlan plan, string game, Action onDetached,
        Action<string> onLog, CancellationToken observeCancellation)
    {
        string worker = Path.Combine(PlaytestLaunch.Project, "research", "expanded_galaxy_20261116",
            "LAUNCHFIX02", "launcher_handoff_v002.py");
        string local = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
        if (string.IsNullOrEmpty(local))
            return Task.FromResult(new SessionHandoffResult(false, 2,
                "Local AppData is unavailable for the Play session.\n\nSession log unavailable."));
        return RunAttemptsAsync(plan, worker, Path.Combine(local, "KotorAcademy", "Launcher", "Sessions"),
            () => CheckActiveSession(game), onDetached, onLog, observeCancellation);
    }

    internal static async Task<SessionHandoffResult> RunAttemptsAsync(LaunchPlan plan, string worker, string sessionRoot,
        Func<SessionBlock?> checkActive, Action onDetached, Action<string> onLog, CancellationToken observeCancellation)
    {
        var attempt = await RunAttemptAsync(plan, worker, sessionRoot, checkActive, onDetached, onLog, observeCancellation);
        if (!attempt.ReservationBusy) return attempt;
        onLog(attempt.Output + "\n\nTrying again shortly…");
        await Task.Delay(750, observeCancellation);
        return await RunAttemptAsync(plan, worker, sessionRoot, checkActive, onDetached, onLog, observeCancellation);
    }

    private static async Task<SessionHandoffResult> RunAttemptAsync(LaunchPlan plan, string worker, string sessionRoot,
        Func<SessionBlock?> checkActive, Action onDetached, Action<string> onLog, CancellationToken observeCancellation)
    {
        string? log = null;
        try
        {
            observeCancellation.ThrowIfCancellationRequested();
            // The live handle excludes delete sharing for the session leaf while it is observed.
            using var session = CreateSession(sessionRoot);
            string directory = FinalPath(session);
            log = Path.Combine(directory, LogName);

            if (checkActive() is { } block)
                return FinishFailure(log, block.Message, block.ReservationBusy ? BusyExitCode : 2, block.ReservationBusy);

            var missing = new List<string>();
            if (!File.Exists(plan.Executable)) missing.Add($"Python is missing at the configured path: {plan.Executable}");
            if (!Directory.Exists(plan.WorkingDirectory)) missing.Add($"The launcher project folder is missing: {plan.WorkingDirectory}");
            if (!File.Exists(worker)) missing.Add($"The reviewed Play backend worker is missing: {worker}");
            string pins = Path.Combine(Path.GetDirectoryName(worker)!, PinsName);
            if (!File.Exists(pins)) missing.Add($"The Play backend pins are missing: {pins}");
            if (missing.Count != 0) return FinishFailure(log, string.Join("\n", missing), 2);
            SafePath.NoLinks(plan.Executable);
            SafePath.NoLinks(worker);
            SafePath.NoLinks(pins);

            using var process = new Process { StartInfo = CreateStartInfo(plan, worker, directory) };
            try
            {
                if (!process.Start()) return FinishFailure(log, "The Play backend did not start.", 2);
            }
            catch (Win32Exception error)
            {
                return FinishFailure(log, $"Python could not start the Play backend: {error.Message}", 2);
            }

            using var workerStderr = process.StandardError;
            Task<string> stderr = ReadStandardErrorAsync(workerStderr);
            bool detached = false;
            string prior = "";
            string active = Path.Combine(directory, ActiveMarker);
            string ready = Path.Combine(directory, ReadyMarker);
            while (true)
            {
                observeCancellation.ThrowIfCancellationRequested();
                if (process.HasExited)
                {
                    // Descendants may briefly retain inherited handles. Do not wait indefinitely for EOF.
                    string early = "";
                    try { early = await stderr.WaitAsync(TimeSpan.FromMilliseconds(500), observeCancellation); }
                    catch (TimeoutException) { }
                    string tail = ReadLogTail(log).Trim();
                    int exit = process.ExitCode;
                    if (early.Length != 0) return FinishFailure(log, early, exit);
                    if (tail.Length == 0)
                        return FinishFailure(log, $"The Play backend exited with code {exit} before reporting a game window.", exit);
                    bool busy = exit == BusyExitCode && !File.Exists(active) &&
                        tail.Equals(BusyMessage, StringComparison.Ordinal);
                    return new(false, exit, WithLog(tail, log), busy);
                }
                if (!detached && File.Exists(active))
                {
                    detached = true;
                    onDetached();
                }
                if (detached && File.Exists(ready) && !process.HasExited)
                    return new(true, 0, "");
                string output = ReadLogTail(log);
                if (output != prior)
                {
                    prior = output;
                    onLog(output);
                }
                // Disposing Process closes this observer's handle. The backend owns the session.
                await Task.Delay(200, observeCancellation);
            }
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or Win32Exception or ArgumentException or InvalidOperationException)
        {
            return FinishFailure(log, error.Message, 2);
        }
    }

    private static string WithLog(string detail, string? log) =>
        log == null ? $"{detail}\n\nSession log unavailable." : $"{detail}\n\nSession log: {log}";

    private static SessionHandoffResult FinishFailure(string? log, string detail, int exit, bool busy = false)
    {
        if (log != null)
        {
            try
            {
                // Before the worker owns a log, the launcher can leave a diagnostic in the same folder.
                using var file = new FileStream(log, FileMode.CreateNew, FileAccess.Write, FileShare.Read);
                using var writer = new StreamWriter(file, new UTF8Encoding(false));
                writer.WriteLine(detail);
            }
            catch (Exception error) when (error is IOException or UnauthorizedAccessException)
            {
                if (!File.Exists(log)) detail += "\nCould not write the session log: " + error.Message;
            }
        }
        return new(false, exit, WithLog(detail, log), busy);
    }

    private static async Task<string> ReadStandardErrorAsync(StreamReader reader)
    {
        const int limit = 4096;
        char[] buffer = new char[1024];
        var output = new StringBuilder();
        try
        {
            int count;
            while ((count = await reader.ReadAsync(buffer.AsMemory()).ConfigureAwait(false)) != 0)
                output.Append(buffer, 0, Math.Min(count, limit - output.Length));
        }
        catch (Exception error) when (error is IOException or ObjectDisposedException) { }
        return output.ToString().Trim();
    }

    private static string ReadLogTail(string path)
    {
        try
        {
            using var file = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
            const int limit = 24 * 1024;
            long length = file.Length;
            if (length > limit) file.Seek(length - limit, SeekOrigin.Begin);
            byte[] bytes = new byte[(int)Math.Min(limit, length)];
            int count = file.ReadAtLeast(bytes, bytes.Length, throwOnEndOfStream: false);
            return Encoding.UTF8.GetString(bytes, 0, count);
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException) { return ""; }
    }

    private const uint FileReadAttributes = 0x80;
    private const uint ShareReadWrite = 3;
    private const uint OpenExisting = 3;
    private const uint BackupSemantics = 0x02000000;
    private const uint VolumeNameGuid = 1;
    private const int ErrorPathNotFound = 3;

    private static SafeFileHandle CreateSession(string root)
    {
        Directory.CreateDirectory(root);
        string path = Path.Combine(root, Guid.NewGuid().ToString("N"));
        // CreateDirectoryW fails if the leaf already exists. An existence check followed by a create can race.
        if (!CreateDirectoryW(path, IntPtr.Zero))
            throw NativeFailure("Could not create a new Play session folder");
        var handle = CreateFileW(path, FileReadAttributes, ShareReadWrite, IntPtr.Zero, OpenExisting, BackupSemantics, IntPtr.Zero);
        if (!handle.IsInvalid) return handle;
        var error = NativeFailure("Could not open the new Play session folder");
        handle.Dispose();
        throw error;
    }

    private static string FinalPath(SafeFileHandle handle)
    {
        var path = new StringBuilder(512);
        uint flags = 0;
        uint length = GetFinalPathNameByHandleW(handle, path, (uint)path.Capacity, flags);
        if (length == 0 && Marshal.GetLastWin32Error() == ErrorPathNotFound)
        {
            flags = VolumeNameGuid;
            length = GetFinalPathNameByHandleW(handle, path, (uint)path.Capacity, flags);
        }
        if (length >= path.Capacity)
        {
            path = new StringBuilder(checked((int)length + 1));
            length = GetFinalPathNameByHandleW(handle, path, (uint)path.Capacity, flags);
        }
        if (length == 0) throw NativeFailure("Could not resolve the Play session folder");
        if (length >= path.Capacity) throw new IOException("The resolved Play session path is too long.");
        string final = path.ToString();
        if (final.Length >= 240) return final;
        if (final.StartsWith(@"\\?\UNC\", StringComparison.OrdinalIgnoreCase)) return @"\\" + final[8..];
        if (final.StartsWith(@"\\?\", StringComparison.Ordinal) && final.Length > 6 && final[5] == ':') return final[4..];
        return final;
    }

    private static IOException NativeFailure(string message)
    {
        var error = new Win32Exception(Marshal.GetLastWin32Error());
        return new IOException($"{message}: {error.Message}", error);
    }

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, ExactSpelling = true, SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool CreateDirectoryW(string path, IntPtr securityAttributes);

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, ExactSpelling = true, SetLastError = true)]
    private static extern SafeFileHandle CreateFileW(string path, uint access, uint share, IntPtr securityAttributes,
        uint disposition, uint flags, IntPtr template);

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, ExactSpelling = true, SetLastError = true)]
    private static extern uint GetFinalPathNameByHandleW(SafeFileHandle handle, StringBuilder path, uint capacity, uint flags);
#endif
}
