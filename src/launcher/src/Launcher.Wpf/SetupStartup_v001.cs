using System.Diagnostics;
using System.Net.Http;
using System.Security.Cryptography;
using System.Windows;
using System.Windows.Controls;
using Kja.Reporter;
using KotorAcademy.Launcher.Core;

namespace KotorAcademy.Launcher;

internal static class SetupStartup
{
    /// <summary>v017: true when the start-up loop stopped at its cap with updates still listed (the storage job waits).</summary>
    internal static bool HoldStorage { get; private set; }
    /// <summary>v020: newest release tag on the list (for "update available"), and the update helper still running from an earlier start.</summary>
    internal static string? Newest { get; private set; }
    internal static int? RunningHelper { get; private set; }
    private const int MaxSteps = 12;

    private sealed class StepNote { public int Step = 1, Total, More; public bool Applied; }

    private static string Label(StepNote? note, string version, string message) =>
        note is null || note.Total <= 1 ? message : $"Update {note.Step} of {note.Total} · {version}: {message}";

    internal static (string[] Args, string? Draft) ReadArguments(string[] args)
    {
        int marker = Array.IndexOf(args, "--setup-draft");
        if (marker < 0) return (args, null);
        if (marker + 1 >= args.Length || args[marker + 1].StartsWith("--", StringComparison.Ordinal) ||
            Array.LastIndexOf(args, "--setup-draft") != marker)
            throw new ArgumentException("Use --setup-draft followed by the absolute folder of the approved tester offer.");
        return (args.Take(marker).Concat(args.Skip(marker + 2)).ToArray(), LaunchPlan.Absolute(args[marker + 1]));
    }

    internal static async Task<string?> Check(LauncherOptions options, string? draft)
    {
#if LAUNCHSETUP48_FIXTURE
        var fixture = SetupFixtureHooks.Open();
        if (fixture is not null)
        {
            using var replay = fixture.Client;
            return await Check(options, draft, replay, fixture.Cache, () => true, fixture.Progress, null);
        }
#endif
        if (options.Ja is null || options.Swtor is null)
            return "Setup needs the selected Jedi Academy and SWTOR folders before it can check for updates.";
        string local = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
        if (string.IsNullOrWhiteSpace(local)) return null;
        string cache = Path.Combine(local, "KotorAcademy", "Launcher", "SetupUpdates",
            InstallationLease.Identity(options.Game));
        if (UpdateGuard.Running(cache) is int helper)   // v020: second-update guard
        {
            RunningHelper = helper;
            return "An update is still finishing in the background. Play and Verify are off until it ends; the launcher says when.";
        }
        using var http = new HttpClient(new HttpClientHandler { AllowAutoRedirect = false })
        {
            Timeout = TimeSpan.FromSeconds(20)
        };
        Func<bool> idle = () => SessionHandoff.ActiveSessionMessage(options.Game) is null;
        if (draft is not null) return await Check(options, draft, http, cache, idle, () => new SetupProgressWindow(), null);
        // v017: keep stepping until current; every step is exactly the one-step path below
        var note = new StepNote();
        string? last = null;
        for (int step = 1; step <= MaxSteps; step++)
        {
            note.Step = step; note.Applied = false;
            string? status = await Check(options, null, http, cache, idle, () => new SetupProgressWindow(), note);
            if (!note.Applied) return last is null ? status : status is null ? last : last + " " + status;
            last = status;
            if (note.More == 0) return status;
        }
        HoldStorage = true;
        return last;
    }

    internal static bool Newer(string tag, string version)
    {
        static int[]? Parse(string s)
        {
            var m = System.Text.RegularExpressions.Regex.Match(s, @"(\d+)\.(\d+)\.(\d+)");
            return m.Success ? [int.Parse(m.Groups[1].Value), int.Parse(m.Groups[2].Value), int.Parse(m.Groups[3].Value)] : null;
        }
        if (!tag.StartsWith("beta-v", StringComparison.OrdinalIgnoreCase) || Parse(tag) is not { } a || Parse(version) is not { } b) return false;
        for (int i = 0; i < 3; i++) if (a[i] != b[i]) return a[i] > b[i];
        return false;
    }

    private static async Task<string?> Check(LauncherOptions options, string? draft, HttpClient http, string cache,
        Func<bool> idle, Func<SetupProgress> progress, StepNote? note)
    {
        if (options.Mode != "player" || options.Verify ||
            !Path.GetFullPath(Path.Combine(options.Game, LaunchPlan.LauncherRelativePath)).Equals(Environment.ProcessPath, StringComparison.OrdinalIgnoreCase) ||
            !File.Exists(Path.Combine(AppContext.BaseDirectory, ReleaseServiceConfig.FileName)) ||
            !File.Exists(Path.Combine(options.Game, ".kja", "current.json")))
            return draft is null ? null : "Open the installed player launcher to use a tester offer.";

        try
        {
            if (UpdateClient.Overlaps(options.Game, cache) || (draft is not null && UpdateClient.Overlaps(draft, cache)))
                throw new IOException("Use a Setup cache outside the installation and tester offer.");
            LocalFiles.NoLinks(cache);
            if (!idle()) return null;
            var installed = InstalledRelease.Read(options.Game);
            if (!DeltaManifest.NumericVersion(installed.Version))
                return draft is null ? null : "This installation needs enrollment before it can accept a tester offer.";
            var trust = ReleaseServiceConfig.Read(AppContext.BaseDirectory, SetupTrustPin.Sha256);
            var github = new GitHubReleaseSource(http, trust, new ReleaseCache(cache));
            var feed = new SetupFeed(trust, cache);
            using var check = new CancellationTokenSource(TimeSpan.FromSeconds(5));
            SetupOffer? offer;
            ServiceCatalog[] choices = [];
            if (draft is null)
            {
                choices = await github.DeltaCandidates(check.Token, publicOnly: true);
                foreach (var choice in choices)   // v020: newest listed release, for the version line
                    if (Newer(choice.Tag, installed.Version ?? "") && (Newest is null || Newer(choice.Tag, Newest))) Newest = choice.Tag;
                offer = await feed.Check(installed, choices.Select(c =>
                    (c, (IReleaseSource)new GitHubReleaseSource(http, trust, new ReleaseCache(cache), c))), false, check.Token);
            }
            else
            {
                var source = new LocalSetupSource(draft);
                offer = await feed.Check(installed, [(await source.Catalog(check.Token), source)], true, check.Token);
            }
            if (offer is null) return draft is null ? null : "No newer tester offer matches the installed release.";
            if (note is not null && note.Step == 1) note.Total = Math.Max(1, choices.Count(c => Newer(c.Tag, installed.Version ?? "")));
            string rejected = LocalFiles.Under(options.Game, ".kja/update-rejected-" + offer.Envelope.IndexSha256 + ".json");
            if (File.Exists(rejected)) return "The installed release was restored after this update failed its first session.";

            using var ui = progress();
            var staged = await Task.Run(() => feed.Stage(offer, m => ui.Report(Label(note, offer.Envelope.Version, m)), ui.Cancel), ui.Cancel);
            ui.Cancel.ThrowIfCancellationRequested();
            if (InstalledRelease.Read(options.Game) != installed || !idle())
                return "Setup was deferred because the installation or running session changed.";
            ui.Applying();
            int exit;
            try { exit = await SetupFeed.Run(staged, options.Game, options.Swtor, draft is not null, helper => UpdateGuard.Mark(cache, helper)); }
            finally { UpdateGuard.Clear(cache); }
            if (exit != 0)
                return "Setup did not finish. Open the launcher again to retry, or recover the installed release through Setup.";
            var current = InstalledRelease.Read(options.Game);
            if (current.Version != offer.Envelope.Version || current.IndexSha256 != offer.Envelope.IndexSha256)
                return "Setup recovered the installed release. Open the launcher again to retry the update.";
            // v016: one update per launcher start; say when more are listed, so a player stepping up knows to open it again
            int more = choices.Count(c => Newer(c.Tag, current.Version));
            if (note is not null)
            {
                note.Applied = true; note.More = more;
                if (more == 0 && note.Step > 1) return $"Updated to {current.Version} ({note.Step} updates).";
            }
            return more > 0 ? $"Updated to {current.Version} · {more} more update{(more == 1 ? "" : "s")}: open the launcher again to install the next one."
                : $"Updated to {current.Version}.";
        }
        catch (Exception error) when (error is IOException or HttpRequestException or OperationCanceledException or
            UnauthorizedAccessException or ArgumentException or InvalidOperationException or KeyNotFoundException or
            FormatException or System.Text.Json.JsonException or CryptographicException or System.ComponentModel.Win32Exception)
        {
            // Startup stays usable. Never execute a previously cached offer after a failed metadata check.
            return draft is null ? "Setup update unavailable. The launcher is ready." : "Setup could not verify or stage this tester offer.";
        }
    }
}

internal abstract class SetupProgress : IDisposable
{
    private readonly CancellationTokenSource cancellation = new();
    public CancellationToken Cancel => cancellation.Token;
    protected void StopTransfer() => cancellation.Cancel();
    public abstract void Report(string message);
    public abstract void Applying();
    public virtual void Dispose() => cancellation.Dispose();
}

internal sealed class SetupProgressWindow : SetupProgress
{
    private readonly Window window;
    private readonly Button cancel;
    private readonly TextBlock status;
    private bool canClose;

    internal Window View => window;

    public SetupProgressWindow(bool show = true)
    {
        status = new TextBlock { Text = "Preparing the verified Setup download…", TextWrapping = TextWrapping.Wrap };
        cancel = new Button { Content = "Continue without updating" };
        cancel.Click += (_, _) => StopTransfer();
        var content = new StackPanel { Margin = new Thickness(20) };
        content.Children.Add(status);
        content.Children.Add(cancel);
        window = new Window { Title = "Kotor Academy · Update", Content = content, Width = 440,
            SizeToContent = SizeToContent.Height,
            WindowStartupLocation = WindowStartupLocation.CenterScreen, ResizeMode = ResizeMode.NoResize };
        window.Closing += (_, args) =>
        {
            if (canClose) return;
            args.Cancel = true;
            if (cancel.IsEnabled) StopTransfer();
        };
        Kja.Reporter.Wpf.Brand.Apply(window, "Update");
        if (show) window.Show();
    }

    public override void Report(string message) => window.Dispatcher.InvokeAsync(() => status.Text = message);

    public override void Applying()
    {
        cancel.IsEnabled = false;
        status.Text = "Setup is checking the installed files and applying the update.";
    }

    public override void Dispose()
    {
        canClose = true;
        window.Close();
        base.Dispose();
    }
}
