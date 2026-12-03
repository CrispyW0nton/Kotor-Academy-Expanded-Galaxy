using Kja.Reporter;
using System.Net;
using System.Text;
using System.Text.Json;
using System.IO.Compression;

int passed = 0;
void Check(string name, bool value) { if (!value) throw new Exception(name); Console.WriteLine("PASS " + name); passed++; }
var scrub = new PrivacyScrubber(["Alice"]);
string privateText = @"Alice 76561198012345678 C:\Users\Alice\save\test.sav \\nas\private\doc 192.168.1.42 [2001:db8::12] /home/alice/file";
string clean = scrub.Scrub(privateText);
Check("scrub identifiers paths and IPs", !clean.Contains("Alice", StringComparison.OrdinalIgnoreCase) &&
    !clean.Contains("76561198012345678") && !clean.Contains("192.168.1.42") &&
    !clean.Contains("2001:db8") && !clean.Contains(@"\save") && !clean.Contains("/home"));
Check("scrub preserves build and module", scrub.Scrub("build v1.2.3 module 101per") == "build v1.2.3 module 101per");
Check("semver numeric order", SemVersion.Parse("v1.10.0").CompareTo(SemVersion.Parse("1.9.0")) > 0);
Check("semver prerelease order", SemVersion.Parse("1.0.0-beta.10").CompareTo(SemVersion.Parse("1.0.0-beta.2")) > 0);
Check("semver release wins", SemVersion.Parse("1.0.0").CompareTo(SemVersion.Parse("1.0.0-rc.1")) > 0);
Check("metadata ignored", SemVersion.Parse("1.0.0+a").CompareTo(SemVersion.Parse("1.0.0+b")) == 0);
string hash = Checksums.Hash("abc"u8);
Check("SHA256 known vector", hash == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
var sums = Checksums.Parse(hash + "  payload-001.zip\n");
Check("checksum parse", sums["payload-001.zip"] == hash);
var frozen = ReportFactory.Freeze(new("Title & details", "Gameplay", "Description", "Steps"), new("1.0.0", hash, "K2", "101per", "JKA", "save1", "Windows", "GPU", 32, []), scrub);
string url = IssueUrl.Build(frozen);
Check("URL repository and escaped title", url.StartsWith("https://github.com/CrispyW0nton/Kotor-Academy-Expanded-Galaxy/issues/new?") &&
    url.Contains("Title%20%26%20details") && url.Contains("labels=bug%2Ck2%2Cjka-mode"));
void Reject(string name, Action action)
{
    try { action(); } catch (Exception e) when (e is ArgumentException or FormatException or IOException) { Check(name, true); return; }
    throw new Exception("Expected refusal: " + name);
}
async Task RejectAsync(string name, Func<Task> action)
{
    try { await action(); } catch (Exception e) when (e is ArgumentException or FormatException or IOException) { Check(name, true); return; }
    throw new Exception("Expected refusal: " + name);
}
foreach (string version in new[] { "01.2.3", "1.2", "1.0.0-01", "1.0.0+", "-1.0.0", "1.0.0-", "1.0.0\n" })
    Reject("invalid SemVer " + version, () => SemVersion.Parse(version));
Check("semver specification precedence", new[] { "1.0.0-alpha", "1.0.0-alpha.1", "1.0.0-alpha.beta", "1.0.0-beta", "1.0.0-beta.2", "1.0.0-beta.11", "1.0.0-rc.1", "1.0.0" }
    .Zip(new[] { "1.0.0-alpha.1", "1.0.0-alpha.beta", "1.0.0-beta", "1.0.0-beta.2", "1.0.0-beta.11", "1.0.0-rc.1", "1.0.0", "2.0.0" }).All(p => SemVersion.Parse(p.First).CompareTo(SemVersion.Parse(p.Second)) < 0));
Check("large SemVer components", SemVersion.Parse("999999999999999999999.0.0").CompareTo(SemVersion.Parse("2.0.0")) > 0);
Check("secret lines suppressed", !scrub.Scrub("normal\nconfig.vdf loaded secret\npassword=letmein\nok").Contains("secret"));
Check("UNC with spaces removed", !scrub.Scrub(@"\\server\private folder\account.txt").Contains("folder"));
Check("GitHub token suppressed", scrub.Scrub("token ghp_1234567890abcd") == "token [secret]");
Check("Steam legacy IDs", scrub.Scrub("STEAM_0:1:12345 [U:1:123456]").Count(c => c == '[') == 2 &&
    !scrub.Scrub("STEAM_0:1:12345 [U:1:123456]").Contains("123"));
Check("absolute forward path", !scrub.Scrub("error D:/games/kja/file.log").Contains("games"));
Check("IPv6 compressed and scoped", !scrub.Scrub("::1 fe80::1234%12").Contains("1234"));
Check("IPv4 port", !scrub.Scrub("connect 10.1.2.3:123").Contains(":123"));
Check("no control character disguise", !scrub.Scrub("hello\u001b[32m").Contains('\u001b'));
Reject("checksum traversal", () => Checksums.Parse(hash + "  ../bad.zip"));
Reject("checksum duplicates", () => Checksums.Parse(hash + "  a.zip\n" + hash + "  A.zip"));
Reject("checksum malformed", () => Checksums.Parse("abcd  a.zip"));
Reject("checksum reserved device", () => Checksums.Parse(hash + "  NUL.zip"));
Reject("blank report", () => ReportFactory.Freeze(new("", "Crash", "", ""), new("", "", "K2", "", "KOTOR", "", "", "", 0, []), scrub));
var crash = ReportFactory.Freeze(new("Crash & emoji 😱", "Crash", "Alice crashed at C:\\private\\save", "Step 1"), new("1.0.0", hash, "K1", "101per", "KOTOR", "Alice", "Windows", "GPU", 8, []), scrub);
Check("K1 crash labels", crash.Labels.SequenceEqual(new[] { "bug", "k1", "crash" }));
Check("report scrubbed in JSON and markdown", !crash.Json.Contains("Alice") && !crash.Markdown.Contains("private"));
Check("URL title ampersand cannot inject query", IssueUrl.Build(crash).Contains("Crash%20%26%20emoji"));
Check("URL bounded for Unicode", IssueUrl.Build(ReportFactory.Freeze(new(new string('界',100), "UI", new string('界',6000), ""), new("", "", "Unknown", "", "Unknown", "", "", "", 0, []), scrub)).Length < 7000);
Reject("HTTP relay disallowed", () => new ReporterSettings(DeliveryMode.Relay,"http://relay.example/report").RequireRelay());
Reject("userinfo relay disallowed", () => new ReporterSettings(DeliveryMode.Relay,"https://secret@relay.example/report").RequireRelay());
Reject("query token relay disallowed", () => new ReporterSettings(DeliveryMode.Relay,"https://relay.example/report?token=secret").RequireRelay());
Reject("loopback relay disallowed", () => new ReporterSettings(DeliveryMode.Relay,"https://127.0.0.1/report").RequireRelay());
string root = Path.GetFullPath(Path.Combine(Environment.CurrentDirectory, "test_data_v001", Guid.NewGuid().ToString("N")));
Directory.CreateDirectory(root);
string settingsPath = Path.Combine(root,"reporter-settings.ini");
File.WriteAllText(settingsPath,"[reporter]\ndelivery_mode=relay\nrelay_endpoint=https://relay.example/report\n");
Check("INI relay setting", ReporterSettings.Load(settingsPath).Mode == DeliveryMode.Relay);
File.WriteAllText(settingsPath,"delivery_mode=browser\ndelivery_mode=relay");
Reject("duplicate INI setting refused",()=>ReporterSettings.Load(settingsPath));
string game = Path.Combine(root, "game"), jka = Path.Combine(root, "jka"), swtor = Path.Combine(root, "swtor");
foreach (string path in new[] { game, jka, swtor }) Directory.CreateDirectory(path);
Reject("account file never accepted", () => LocalFiles.Under(game,"config.vdf"));
Reject("ssfn file never accepted", () => LocalFiles.Under(game,"steam/ssfn1234"));
Reject("relative traversal refused", () => LocalFiles.Under(game,"../account"));
File.WriteAllText(Path.Combine(game,"manifest.json"), """{"build":"1.0.0","private":"unrelated-secret"}""");
File.WriteAllText(Path.Combine(game,"bridge.log"), string.Join('\n', Enumerable.Range(1,300).Select(i => "line " + i)) + "\nAlice 192.168.0.1");
Directory.CreateDirectory(Path.Combine(game,"saves","save-1"));
var context = ContextCollector.Collect(new(game,"manifest.json",new Dictionary<string,string>{{"bridge","bridge.log"}},"saves",2),new("K2","101per","JKA"),new("Windows","test GPU",16),scrub);
Check("bounded tail context", context.Logs[0].Text.StartsWith("line 300\n[user] [ip]"));
Check("manifest whitelist only", context.Build == "1.0.0" && !JsonSerializer.Serialize(context).Contains("unrelated-secret"));
Check("save metadata only", context.LatestSave == "save-1");
File.WriteAllText(Path.Combine(game,"manifest.json"), JsonSerializer.Serialize(new {build="1.0.0",manifest_sha256=new string('a',64)}));
Check("installer manifest hash extracted", ContextCollector.Collect(new(game,"manifest.json",new Dictionary<string,string>(),"saves"),new(),new("","",0),scrub).ManifestSha256 == new string('a',64));
Check("tail zero", ContextCollector.Tail(Path.Combine(game,"bridge.log"),0) == "");
var unavailable = ContextCollector.Collect(new(game,"absent.json",new Dictionary<string,string>{{"JA","absent.log"}},"no-saves"),new(),new("Windows","GPU",16),scrub);
Check("missing logs and manifest safe", unavailable.Build == "Unknown" && unavailable.Logs[0].Text == "[unavailable]");
Reject("non-log collection refused", () => ContextCollector.Collect(new(game,"manifest.json",new Dictionary<string,string>{{"JA","config.vdf"}},"saves"),new(),new("","",0),scrub));
string bundle = BundleWriter.Write(crash, Path.Combine(root,"bundles"));
using (var archive = ZipFile.OpenRead(Path.Combine(bundle,"kja-report.zip")))
{
    Check("bundle whitelist", archive.Entries.Select(x=>x.Name).SequenceEqual(new[] {"report.md","context.json"}));
    using var reader = new StreamReader(archive.GetEntry("report.md")!.Open());
    Check("bundle uses exact frozen preview", reader.ReadToEnd() == crash.Markdown);
}
string file = Path.Combine(root,"abc"); File.WriteAllText(file,"abc");
Checksums.Verify(file, hash); Check("file checksum valid", true);
Reject("file checksum mismatch", () => Checksums.Verify(file, new string('0',64)));
string cache = Path.Combine(root,"cache");
var fake = new FakeHandler();
using var http = new HttpClient(fake);
var client = new UpdateClient(http,new(cache));
byte[] payload = "synthetic payload, never executed"u8.ToArray();
byte[] index = JsonSerializer.SerializeToUtf8Bytes(new { build="1.1.0", mode="release", release_ready=true,
    assets=new[] {new { name="payload-001.zip", bytes=payload.Length, sha256=Checksums.Hash(payload)}}});
var assets = new Dictionary<string,byte[]> {["release.json"]=index, ["payload-001.zip"]=payload};
assets["SHA256SUMS"] = Encoding.UTF8.GetBytes(string.Join('\n',assets.Select(x=>Checksums.Hash(x.Value)+"  "+x.Key)));
byte[] metadata = JsonSerializer.SerializeToUtf8Bytes(new { tag_name="v1.1.0", draft=false, prerelease=false, body="Release notes test", html_url="https://github.com/"+IssueUrl.Repository+"/releases/tag/v1.1.0",
    assets=assets.Select(x=>new { name=x.Key, size=x.Value.Length, browser_download_url="https://github.com/"+IssueUrl.Repository+"/releases/download/v1.1.0/"+x.Key })});
fake.Respond = request => {
    if (request.RequestUri!.AbsoluteUri == UpdateClient.Api)
    {
        Check("update request unauthenticated", request.Headers.Authorization == null);
        var response = new HttpResponseMessage(HttpStatusCode.OK) { Content = new ByteArrayContent(metadata) };
        response.Headers.ETag = new("\"fixture-etag\""); return response;
    }
    return new(HttpStatusCode.OK) {Content = new ByteArrayContent(assets[request.RequestUri.Segments.Last()])};
};
var update = await client.CheckAsync("1.0.0",default);
Check("new release available", update.Status == UpdateStatus.Available && update.Release!.Notes == "Release notes test");
fake.Respond = request => {
    Check("ETag sent on second check", request.Headers.IfNoneMatch.Single().Tag == "\"fixture-etag\"");
    return new(HttpStatusCode.NotModified);
};
Check("304 cache current", (await client.CheckAsync("1.1.0",default)).Status == UpdateStatus.Current);
fake.Respond = _ => throw new HttpRequestException("synthetic offline");
var offline = await client.CheckAsync("1.0.0",default);
Check("offline cached notes cannot download", offline.Status == UpdateStatus.Offline && offline.Cached);
fake.Respond = _ => new(HttpStatusCode.NotFound);
Check("private repo clear message", (await client.CheckAsync("1.0.0",default)).Message.Contains("private"));
fake.Respond = _ => new((HttpStatusCode)429);
Check("API rate limit", (await client.CheckAsync("1.0.0",default)).Status == UpdateStatus.RateLimited);
Check("invalid installed version refused", (await client.CheckAsync("GP1110",default)).Status == UpdateStatus.Invalid);
fake.Respond = request => new(HttpStatusCode.OK) {Content=new ByteArrayContent(assets[request.RequestUri!.Segments.Last()])};
var staged = await client.DownloadAsync(update.Release!,Path.Combine(root,"updates"),[game,jka,swtor],default);
Check("all release payloads staged", assets.Keys.All(x=>File.Exists(Path.Combine(staged.Directory,x))));
staged.Reverify(); Check("verified update recheck", true);
string setup = Path.Combine(game,".kja","runtime","setup"); Directory.CreateDirectory(setup);
File.WriteAllText(Path.Combine(setup,"KotorAcademy.exe"),"not executed");
var plan = InstallerPlan.Build(staged,game,jka,swtor,Path.Combine(root,"new-scratch"));
Check("installer update command exact", plan.Arguments[0] == "update" && plan.Arguments.Contains("--index-sha256") && plan.Arguments.Contains("--jka") && plan.Arguments.Contains("--swtor"));
Check("installer arguments separate from shell", !plan.StartInfo().UseShellExecute && plan.StartInfo().ArgumentList.Contains(game));
Reject("scratch in game refused", () => InstallerPlan.Build(staged,game,jka,swtor,Path.Combine(game,"scratch")));
File.WriteAllText(Path.Combine(staged.Directory,"payload-001.zip"),"altered");
Reject("tamper prevents handoff", () => InstallerPlan.Build(staged,game,jka,swtor,Path.Combine(root,"scratch-2")));
await RejectAsync("staging inside game refused", async () => await client.DownloadAsync(update.Release!,Path.Combine(game,"updates"),[game],default));
assets["payload-001.zip"] = new byte[payload.Length];
await RejectAsync("corrupt download refused", async () => await client.DownloadAsync(update.Release!,Path.Combine(root,"corrupt"),[game],default));
fake.Respond = _ => new(HttpStatusCode.OK) {Content=new StringContent("""{"issue_url":"https://github.com/other/repo/issues/1"}""")};
await RejectAsync("unexpected relay issue URL refused", async () => await RelayClient.SendAsync(http,new(DeliveryMode.Relay,"https://relay.example/report"),crash,default));
fake.Respond = _ => new((HttpStatusCode)429);
await RejectAsync("relay rate limit surfaced", async () => await RelayClient.SendAsync(http,new(DeliveryMode.Relay,"https://relay.example/report"),crash,default));
Check("no game files changed by updater", File.ReadAllText(Path.Combine(game,"manifest.json")).Contains(new string('a',64)));
Console.WriteLine($"Passed {passed} tests. No sockets or external processes were used. Fixtures: {root}");

sealed class FakeHandler : HttpMessageHandler
{
    public Func<HttpRequestMessage,HttpResponseMessage> Respond { get; set; } = _ => throw new Exception("No fake response configured.");
    protected override Task<HttpResponseMessage> SendAsync(HttpRequestMessage request, CancellationToken cancellationToken) => Task.FromResult(Respond(request));
}
