// SPDX-License-Identifier: GPL-2.0-or-later
using System.Net.Http;
using Kja.Reporter;
using KotorAcademy.Launcher.Core;

namespace KotorAcademy.Launcher;

/// <summary>v025m: the signed Setup of the installed release for the Mods page: staged by an update, else fetched and verified.</summary>
internal static class ModsSetupSource
{
    internal static async Task<VerifiedSetup?> Resolve(string game)
    {
        try
        {
            string local = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
            if (string.IsNullOrWhiteSpace(local) ||
                !File.Exists(Path.Combine(AppContext.BaseDirectory, ReleaseServiceConfig.FileName)) ||
                !File.Exists(Path.Combine(game, ".kja", "current.json")))
                return null;
            string cache = Path.Combine(local, "KotorAcademy", "Launcher", "SetupUpdates", InstallationLease.Identity(game));
            var installed = InstalledRelease.Read(game);
            if (!DeltaManifest.NumericVersion(installed.Version)) return null;
            var trust = ReleaseServiceConfig.Read(AppContext.BaseDirectory, SetupTrustPin.Sha256);
            var feed = new SetupFeed(trust, cache);
            var staged = feed.StagedFor(installed);
            if (staged is null)
            {
                Directory.CreateDirectory(cache);
                LocalFiles.NoLinks(cache);
                using var http = new HttpClient(new HttpClientHandler { AllowAutoRedirect = false }) { Timeout = TimeSpan.FromSeconds(30) };
                using var limit = new CancellationTokenSource(TimeSpan.FromMinutes(15));
                var github = new GitHubReleaseSource(http, trust, new ReleaseCache(cache));
                var choices = await github.DeltaCandidates(limit.Token, publicOnly: true);
                staged = await feed.FetchFor(installed, choices.Select(c =>
                    (c, (IReleaseSource)new GitHubReleaseSource(http, trust, new ReleaseCache(cache), c))), limit.Token);
            }
            return staged is null ? null : new(staged.Executable, staged.Offer.Setup.Bytes, staged.Offer.Setup.Sha256);
        }
        catch (Exception error) when (error is not OutOfMemoryException)
        {
            throw new IOException(SetupModsClient.OfflineMessage, error);
        }
    }
}
