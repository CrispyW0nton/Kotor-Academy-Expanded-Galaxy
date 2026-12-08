using System.IO;
using System.Net;
using System.Net.Http;
using System.Text;
using System.Text.Json;
using Kja.Reporter;
using Kja.Reporter.Wpf;

// Off-screen check of the launcher's own code: the update button's check and download against a simulated GitHub that
// serves a signed offer from a folder, and a complete bug report without opening a browser. Nothing is installed or
// sent.
internal static class Program
{
    private sealed class FakeGitHub(string folder, string tag, string repository, long bigAsset) : HttpMessageHandler
    {
        public int Requests;
        protected override Task<HttpResponseMessage> SendAsync(HttpRequestMessage request, CancellationToken cancel)
        {
            Requests++;
            var uri = request.RequestUri!;
            if (uri.Host == "api.github.com")
            {
                var assets = Directory.GetFiles(folder).Select(f => new { name = Path.GetFileName(f), size = new FileInfo(f).Length,
                    browser_download_url = $"https://github.com/{repository}/releases/download/{tag}/{Path.GetFileName(f)}" }).ToList();
                if (bigAsset > 0) assets.Add(new { name = "KJA_PACK_P008.zip", size = bigAsset,
                    browser_download_url = $"https://github.com/{repository}/releases/download/{tag}/KJA_PACK_P008.zip" });
                var json = JsonSerializer.Serialize(new[] { new { tag_name = tag, draft = false, prerelease = false, assets } });
                return Task.FromResult(new HttpResponseMessage(HttpStatusCode.OK) { Content = new StringContent(json, Encoding.UTF8, "application/json") });
            }
            if (uri.Host == "github.com")
            {
                var redirect = new HttpResponseMessage(HttpStatusCode.Found);
                redirect.Headers.Location = new Uri("https://release-assets.githubusercontent.com/" + uri.Segments[^1]);
                return Task.FromResult(redirect);
            }
            var path = Path.Combine(folder, Uri.UnescapeDataString(uri.Segments[^1]));
            if (!File.Exists(path)) return Task.FromResult(new HttpResponseMessage(HttpStatusCode.NotFound));
            return Task.FromResult(new HttpResponseMessage(HttpStatusCode.OK) { Content = new StreamContent(File.OpenRead(path)) });
        }
    }

    [STAThread]
    private static int Main(string[] args)
    {
        // <offer folder> <trust folder> <tag> <base index> <base manifest> <base version> <game> <jka> <out folder>
        string offer = args[0], output = args[8];
        Directory.CreateDirectory(output);
        var trust = ReleaseServiceConfig.Read(args[1]);
        var installed = new InstalledRelease("test", args[4], args[3], args[5], false);
        foreach (long big in new[] { 0L, 2_041_300_884L })
            try
            {
                string cache = Path.Combine(output, "cache" + big);
                var fake = new FakeGitHub(offer, args[2], trust.Repository, big);
                using var http = new HttpClient(fake);
                var releases = new ReleaseCache(cache);
                var feed = new DeltaFeed(trust, cache);
                var choices = new GitHubReleaseSource(http, trust, releases).DeltaCandidates(CancellationToken.None).Result;
                var found = feed.Check(installed, choices.Select(c => (c, (IReleaseSource)new GitHubReleaseSource(http, trust, releases, c))), CancellationToken.None).Result;
                if (found is null) { Console.WriteLine($"big asset {big}: no update offered"); continue; }
                feed.Prepare(found, args[7], null, _ => { }, CancellationToken.None).Wait();
                Console.WriteLine($"big asset {big}: offered {found.Manifest.Version}, {found.Manifest.Assets.Count()} files downloaded and verified, queued {feed.Ready()?.Index[..12]}, {fake.Requests} requests");
            }
            catch (Exception e) { Console.WriteLine($"big asset {big}: FAILED {(e.InnerException ?? e).GetType().Name}: {(e.InnerException ?? e).Message}"); }
        try
        {
            var host = ReporterHostOptions.ForGame(args[6], new("K2"), forceBrowser: true);
            var scrub = new PrivacyScrubber();
            var context = ContextCollector.Collect(host.Collection, host.Session, Hardware.Collect(), scrub);
            var report = ReportFactory.Freeze(new("Test report", ReportFactory.Categories[0], "It happened after C:\\Users\\" + Environment.UserName + "\\x.", "1. Start"), context, scrub, null);
            File.WriteAllText(Path.Combine(output, "report.md"), report.Markdown);
            string bundle = BundleWriter.Write(report, Path.Combine(output, "bundles"));
            string url = IssueUrl.Build(report);
            Console.WriteLine($"bug report: {report.Markdown.Length} characters, bundle {Directory.GetFiles(bundle, "*", SearchOption.AllDirectories).Length} file(s), link {url.Length} characters, user name in text: {report.Markdown.Contains(Environment.UserName, StringComparison.OrdinalIgnoreCase)}, in link: {url.Contains(Environment.UserName, StringComparison.OrdinalIgnoreCase)}");
            File.WriteAllText(Path.Combine(output, "link.txt"), url);
        }
        catch (Exception e) { Console.WriteLine("bug report: FAILED " + e.GetType().Name + ": " + e.Message); }
        return 0;
    }
}
