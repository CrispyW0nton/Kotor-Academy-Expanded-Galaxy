using System.Diagnostics;
using System.Windows;
using System.Windows.Controls;
using Kja.Reporter;

namespace Kja.Reporter.Wpf;

public sealed record UpdateHostOptions(string GameRoot, string InstalledManifestPath, string CacheRoot,
    string StagingRoot, string JkaRoot, string SwtorRoot, Action<InstallerPlan> Handoff, bool PrivateRepository = false);

public sealed class UpdateWindow : Window
{
    public const string PrivateMessage = "Updates are not set up for this installation. Run Kotor Academy Setup, choose Repair, and try again. Nothing was downloaded or changed.";
    private readonly UpdateHostOptions options;
    private readonly TextBlock status = Ui.Text("Check for a public release when you are ready.");
    private readonly TextBox notes = Ui.Box(0);
    private readonly Button check = Ui.Button("Check for updates"), download = Ui.Button("Download verified update"), install = Ui.Button("Open installer update");
    private readonly CancellationTokenSource cancel = new();
    private readonly HttpClient http = Ui.Http();
    private readonly TextBox jka = Ui.Box(2048, false), swtor = Ui.Box(2048, false);
    private readonly UpdateClient client;
    private ReleaseInfo? release;
    private VerifiedUpdate? verified;
    private bool busy;
    public UpdateWindow(UpdateHostOptions options)
    {
        this.options = options; client = new(http, new(options.CacheRoot)); Ui.Configure(this, "Kotor Academy · Updates");
        var panel = new StackPanel { Margin = new Thickness(20) };
        Content = new ScrollViewer { Content = panel, VerticalScrollBarVisibility = ScrollBarVisibility.Auto };
        Brand.Apply(this, "Updates", 260);
        if (options.PrivateRepository)
        {
            Height = 340; MinHeight = 280;
            panel.Children.Add(Ui.Text("Check for Updates"));
            panel.Children.Add(Ui.Text(PrivateMessage));
            var close = Ui.Button("Close"); close.Click += (_, _) => Close(); panel.Children.Add(close);
            Closed += (_, _) => { cancel.Cancel(); http.Dispose(); cancel.Dispose(); };
            return;
        }
        panel.Children.Add(Ui.Text("Check for updates"));
        panel.Children.Add(Ui.Text("Uses unauthenticated GitHub Releases. A private repository or unpublished beta cannot be checked publicly. Downloads go to a new staging folder; the existing installer owns installation and recovery."));
        panel.Children.Add(check); panel.Children.Add(status);
        notes.IsReadOnly = true; notes.Height = 300; panel.Children.Add(notes);
        panel.Children.Add(Ui.Text("Release notes are plain text. Every release asset must be listed in SHA256SUMS. Checksums verify downloaded bytes against that release; they do not provide an independent release signature."));
        jka.Text = options.JkaRoot; swtor.Text = options.SwtorRoot;
        panel.Children.Add(Ui.Text("Jedi Academy installation (needed by the installer)")); panel.Children.Add(jka);
        panel.Children.Add(Ui.Text("SWTOR installation (needed by the installer)")); panel.Children.Add(swtor);
        System.Windows.Automation.AutomationProperties.SetName(jka, "Jedi Academy installation");
        System.Windows.Automation.AutomationProperties.SetName(swtor, "SWTOR installation");
        panel.Children.Add(download); panel.Children.Add(install);
        download.IsEnabled = install.IsEnabled = false;
        check.Click += async (_, _) => await Run(async () => {
            release = null; verified = null; download.IsEnabled = install.IsEnabled = false;
            string installed = InstalledManifest.Version(options.InstalledManifestPath);
            var result = await client.CheckAsync(installed, cancel.Token);
            status.Text = result.Message; notes.Text = result.Release == null ? "" : result.Release.Tag + "\n\n" + result.Release.Notes;
            if (result.Status == UpdateStatus.Available) release = result.Release;
        });
        download.Click += async (_, _) => await Run(async () => {
            if (release == null) return;
            RequirePaths();
            status.Text = "Downloading and verifying all release assets…";
            verified = await client.DownloadAsync(release, options.StagingRoot, [options.GameRoot, jka.Text, swtor.Text], cancel.Token);
            status.Text = "All SHA256 checks passed. Close the game, review the installer prerequisites, then open the installer update.";
        });
        install.Click += async (_, _) => await Run(() => {
            if (verified == null) return Task.CompletedTask;
            string scratch = Path.Combine(options.StagingRoot, "install-" + Guid.NewGuid().ToString("N"));
            RequirePaths();
            var plan = InstallerPlan.Build(verified, options.GameRoot, jka.Text, swtor.Text, scratch);
            // Host must start only this plan, then exit the launcher so installed files are unlocked.
            options.Handoff(plan);
            return Task.CompletedTask;
        });
        Closing += (_, e) => { if (busy) { cancel.Cancel(); e.Cancel = true; status.Text = "Cancelling… wait before closing."; } };
        Closed += (_, _) => { cancel.Cancel(); http.Dispose(); cancel.Dispose(); };
    }
    private async Task Run(Func<Task> operation)
    {
        if (busy) return; busy = true; check.IsEnabled = download.IsEnabled = install.IsEnabled = false;
        jka.IsEnabled = swtor.IsEnabled = false;
        try { await operation(); }
        catch (Exception e) when (Ui.Expected(e)) { status.Text = new PrivacyScrubber().Scrub(e.Message); }
        finally { busy = false; jka.IsEnabled = swtor.IsEnabled = true; check.IsEnabled = true; download.IsEnabled = release != null && verified == null; install.IsEnabled = verified != null; }
    }
    private void RequirePaths()
    {
        foreach (string root in new[] { jka.Text, swtor.Text })
            if (!Path.IsPathFullyQualified(root) || !Directory.Exists(root)) throw new ArgumentException("Enter both existing absolute installation folders.");
    }
}
