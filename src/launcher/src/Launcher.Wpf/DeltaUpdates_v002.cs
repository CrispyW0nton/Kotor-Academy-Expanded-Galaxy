using System.Net;
using System.Net.Http;
using System.Windows;
using System.Windows.Controls;
using Kja.Reporter;
using KotorAcademy.Launcher.Core;

namespace KotorAcademy.Launcher;

public partial class MainWindow
{
    internal string? PrivatePreviewDirectory { get; init; }
    private Window? deltaWindow;
    private CancellationTokenSource? deltaTransfer;

    private bool DeltaEnabled => options.Mode == "player" &&
        File.Exists(Path.Combine(AppContext.BaseDirectory, ReleaseServiceConfig.FileName)) &&
        File.Exists(Path.Combine(options.Game, LaunchPlan.BackendRelativePath));

    private DeltaFeed OpenDeltaFeed(out ReleaseServiceConfig trust, out string cache, out PrivatePreviewPolicy? preview)
    {
        trust = ReleaseServiceConfig.Read(AppContext.BaseDirectory, SetupTrustPin.Sha256);
        string appData = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
        if (string.IsNullOrWhiteSpace(appData)) throw new IOException("Local AppData is unavailable.");
        preview = PrivatePreviewDirectory is null ? null : PrivatePreviewPolicy.Read(PrivatePreviewDirectory, trust);
        // v025n (case-132062553c): ONE folder per install + channel (+ private preview), the SetupUpdates length (211 + user name to
        // update-manifest-v2.json). The update program is a Python process: with Windows' default LongPathsEnabled=0 it cannot open a
        // path of 260+ characters, and the v025m layout (install / repository-channel / index) put the manifest at 260 + user name.
        string key = Path.GetFullPath(options.Game).ToUpperInvariant() + "\n" + trust.Repository + "\n" + trust.Channel +
            (preview is null ? "" : "\nprivate-preview\n" + preview.Digest);
        cache = Path.Combine(appData, "KotorAcademy", "Launcher", "DeltaUpdates", Checksums.Hash(System.Text.Encoding.UTF8.GetBytes(key)));
        if (preview is not null && UpdateClient.Overlaps(PrivatePreviewDirectory!, cache))
            throw new IOException("Choose a private policy folder outside the update cache.");
        SafePath.NoLinks(cache);
        return new DeltaFeed(trust, cache);
    }

    private void OpenDeltaWindow()
    {
        if (busy) return;
        if (deltaWindow is not null) { deltaWindow.Activate(); return; }
        var feed = OpenDeltaFeed(out var trust, out var cache, out var preview);
        var window = new Window { Owner = review ? null : this, Title = "Kotor Academy · Updates", ResizeMode = ResizeMode.NoResize, Width = 540, SizeToContent = SizeToContent.Height,
            WindowStartupLocation = WindowStartupLocation.CenterOwner };
        deltaWindow = window;
        var panel = new StackPanel { Margin = new Thickness(18) };
        window.Content = panel;
        panel.Children.Add(new TextBlock { Text = preview is null
            ? "Release channel · " + trust.Channel : "Release channel · private preview" });
        var access = new PasswordBox { MaxLength = 512 };
        if (preview is not null)
        {
            panel.Children.Add(new TextBlock { Text = "GitHub access token", Margin = new Thickness(0, 12, 0, 3) });
            panel.Children.Add(access);
            window.Closed += (_, _) => access.Clear();
        }
        panel.Children.Add(new TextBlock { Text = "Jedi Academy installation folder", Margin = new Thickness(0, 12, 0, 3) });
        var location = new TextBox { Text = options.Ja ?? "", IsReadOnly = true };
        panel.Children.Add(location);
        var action = new Button { Content = "Check and download", Margin = new Thickness(0, 12, 0, 4) };
        var cancel = new Button { Content = "Cancel transfer", IsEnabled = false, Margin = new Thickness(0, 0, 0, 4) };
        var discard = new Button { Content = "Skip queued update", IsEnabled = feed.Ready() is not null };
        var status = new TextBlock { TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 12, 0, 0),
            Text = discard.IsEnabled ? "Update ready. It will apply the next time you press Play in KOTOR II." : "You can keep using the menu while an update downloads." };
        var notes = new TextBox { IsReadOnly = true, TextWrapping = TextWrapping.Wrap, Height = 120,
            VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Visibility = Visibility.Collapsed };
        panel.Children.Add(action);
        panel.Children.Add(cancel);
        panel.Children.Add(discard);
        panel.Children.Add(status);
        panel.Children.Add(notes);
        window.Closing += (_, _) => deltaTransfer?.Cancel();
        window.Closed += (_, _) => deltaWindow = null;
        cancel.Click += (_, _) => deltaTransfer?.Cancel();
        discard.Click += (_, _) =>
        {
            try
            {
                if (busy) return;
                feed.ClearReady();
                discard.IsEnabled = false;
                status.Text = "Queued update skipped. The current installation can be played.";
            }
            catch (Exception error) when (DeltaUiError(error)) { status.Text = new PrivacyScrubber().Scrub(error.Message); }
        };
        action.Click += async (_, _) =>
        {
            if (busy || deltaTransfer is not null) return;
            using var transfer = new CancellationTokenSource();
            deltaTransfer = transfer;
            action.IsEnabled = location.IsEnabled = discard.IsEnabled = false;
            cancel.IsEnabled = true;
            string token = access.Password;
            access.Clear();
            access.IsEnabled = false;
            try
            {
                string ja = options.Ja ?? throw new IOException("Rebind the selected Jedi Academy directory in Setup.");
                if (!Directory.Exists(ja)) throw new IOException("Choose an existing Jedi Academy installation folder.");
                SafePath.NoLinks(ja);
                if (UpdateClient.Overlaps(options.Game, cache) || UpdateClient.Overlaps(ja, cache) ||
                    (options.Swtor is { } sw && UpdateClient.Overlaps(sw, cache)))
                    throw new IOException("The update cache must be outside the game installations.");
                var installed = InstalledRelease.Read(options.Game);
                status.Text = "Checking the signed release feed…";
                using var http = preview is null
                    ? new HttpClient(new HttpClientHandler { AllowAutoRedirect = false }) { Timeout = TimeSpan.FromSeconds(30) }
                    : PreviewHttp.Create();
                using var metadata = CancellationTokenSource.CreateLinkedTokenSource(transfer.Token);
                metadata.CancelAfter(TimeSpan.FromMinutes(2));
                DeltaOffer? offer;
                if (preview is not null)
                    offer = await preview.Check(feed, installed, http, token, metadata.Token);
                else
                {
                    var github = new GitHubReleaseSource(http, trust, new ReleaseCache(cache));
                    var choices = await github.DeltaCandidates(metadata.Token);
                    offer = await feed.Check(installed, choices.Select(c =>
                        (c, (IReleaseSource)new GitHubReleaseSource(http, trust, new ReleaseCache(cache), c))),
                        metadata.Token);
                }
                if (offer is null) { status.Text = "No newer update on this channel."; return; }
                string rejected = Path.Combine(options.Game, ".kja", "update-rejected-" + offer.Manifest.Index.Sha256 + ".json");
                if (File.Exists(rejected)) { status.Text = "This update was rolled back on this installation."; return; }
                notes.Text = offer.Manifest.Notes;
                notes.Visibility = Visibility.Visible;
                long bytes = offer.Manifest.Assets.Sum(a => a.Bytes) + offer.Raw.Length + offer.Sig.Length;
                status.Text = $"{offer.Manifest.Version} · {bytes / (1024.0 * 1024):F2} MiB at most";
                await Task.Run(() => feed.Prepare(offer, ja, options.Swtor, message =>
                    Dispatcher.InvokeAsync(() => status.Text = message), transfer.Token), transfer.Token);
                status.Text = "Update ready. Press Play in KOTOR II to apply it and start the game.";
                if (!windowClosed) StatusText.Text = status.Text;
            }
            catch (OperationCanceledException) { status.Text = "Download paused. Check again to resume."; }
            catch (HttpRequestException) when (preview is not null)
            { status.Text = "The private GitHub transfer could not be completed. Check again to retry."; }
            catch (Exception error) when (DeltaUiError(error)) { status.Text = new PrivacyScrubber().Scrub(error.Message); }
            finally
            {
                deltaTransfer = null;
                cancel.IsEnabled = false;
                action.IsEnabled = location.IsEnabled = access.IsEnabled = true;
                try { discard.IsEnabled = feed.Ready() is not null; }
                catch (IOException) { discard.IsEnabled = false; }
            }
        };
        Kja.Reporter.Wpf.Brand.Apply(window, "Updates");
        if (!review) window.Show();
    }

    private async Task ApplyQueuedDelta()
    {
        if (deltaWindow is not null) deltaWindow.Close();
        var feed = OpenDeltaFeed(out _, out _, out var preview);
        if (deltaTransfer is null && feed.Ready() is { } pending)
        {
            var installed = InstalledRelease.Read(options.Game);
            if (pending.Index == installed.IndexSha256 || pending.Base != installed.IndexSha256 ||
                pending.ManifestBase != installed.ManifestSha256 ||
                !string.Equals(pending.JediAcademy, options.Ja, StringComparison.OrdinalIgnoreCase) ||
                !string.Equals(pending.Swtor, options.Swtor, StringComparison.OrdinalIgnoreCase))
                feed.ClearReady();
            else
            {
                preview?.RequirePending(installed, pending, feed.OfferFolder(pending.Index));
                if (SessionHandoff.ActiveSessionMessage(options.Game) is { } active) throw new IOException(active);
                StatusText.Text = "Verifying and applying the queued update…";
                var args = new List<string> { "delta-update", "--game", options.Game,
                    "--offer", feed.OfferFolder(pending.Index), "--jka", pending.JediAcademy };
                if (preview is not null) args.AddRange(["--expected-index", pending.Index]);
                if (pending.Swtor is { } swtor) args.AddRange(["--swtor", swtor]);
                var plan = new LaunchPlan(Path.Combine(options.Game, LaunchPlan.BackendRelativePath), options.Game, args);
                await RunModAwareMaintenance(await HasPlayerMods(), async () =>
                {
                    var applied = await BackendRunner.RunAsync(plan, DeltaProgress);
                    if (applied.ExitCode != 0)
                    {
                        if (preview is null) feed.ClearReady();
                        string retry = preview is null
                            ? "The update is no longer queued. Press Play again, or check for updates to retry." :
                            "The update is still queued. Close any active session and press Play to retry, or skip it in Check for Updates.";
                        throw new IOException(new PrivacyScrubber().Scrub(applied.Output) + "\n\n" + retry);
                    }
                    if (preview is null) feed.ClearReady();
                    if (InstalledRelease.Read(options.Game).IndexSha256 != pending.Index)
                        throw new IOException(preview is null
                            ? "The interrupted update was recovered. Press Play to start the restored release."
                            : "The interrupted update was recovered. Press Play again to retry the queued private update.");
                    if (preview is not null) feed.ClearReady();
                }, () =>
                {
                    if (!NativeUpdateIdle()) return false;
                    string current = InstalledRelease.Read(options.Game).IndexSha256;
                    return current == installed.IndexSha256 || current == pending.Index;
                });
            }
        }
    }

    private void DeltaProgress(string line)
    {
        if (line.StartsWith(BackendRunner.ProgressPrefix, StringComparison.Ordinal) || line.StartsWith("Step ", StringComparison.Ordinal))
            Dispatcher.InvokeAsync(() => StatusText.Text = new PrivacyScrubber().Scrub(line.Replace(BackendRunner.ProgressPrefix, "")));
    }

    private static bool DeltaUiError(Exception error) => error is IOException or UnauthorizedAccessException
        or ArgumentException or InvalidOperationException or FormatException or KeyNotFoundException or HttpRequestException
        or System.Text.Json.JsonException or System.Security.Cryptography.CryptographicException;
}
