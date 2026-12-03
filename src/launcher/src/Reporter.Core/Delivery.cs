using System.Net.Http.Json;
using System.Text.Json;

namespace Kja.Reporter;

public enum DeliveryMode { Browser, Relay }
public sealed record ReporterSettings(DeliveryMode Mode = DeliveryMode.Browser, string? RelayEndpoint = null)
{
    public Uri RequireRelay()
    {
        if (!Uri.TryCreate(RelayEndpoint, UriKind.Absolute, out var uri) || uri.Scheme != "https" ||
            !string.IsNullOrEmpty(uri.UserInfo) || uri.IsLoopback || !string.IsNullOrEmpty(uri.Query) || !string.IsNullOrEmpty(uri.Fragment))
            throw new ArgumentException("Relay requires a public HTTPS endpoint without credentials, query or fragment.");
        return uri;
    }
    public static ReporterSettings Load(string path)
    {
        if (!File.Exists(path)) return new();
        var values = new Dictionary<string,string>(StringComparer.Ordinal);
        foreach (string line in System.Text.Encoding.UTF8.GetString(LocalFiles.ReadBounded(path,4096)).Split('\n'))
        {
            string row = line.Trim();
            if (row.Length == 0 || row.StartsWith(';') || row == "[reporter]") continue;
            int equals = row.IndexOf('=');
            if (equals < 1) throw new FormatException("Invalid reporter INI setting.");
            string key = row[..equals].Trim(), value = row[(equals+1)..].Trim();
            if (key is not ("delivery_mode" or "relay_endpoint") || !values.TryAdd(key,value)) throw new FormatException("Unknown or duplicate reporter setting.");
        }
        var result = values.GetValueOrDefault("delivery_mode") switch {
            "browser" => new(),
            "relay" => new ReporterSettings(DeliveryMode.Relay, values.GetValueOrDefault("relay_endpoint")),
            _ => throw new ArgumentException("delivery_mode must be browser or relay.")
        };
        if (result.Mode == DeliveryMode.Relay) result.RequireRelay();
        return result;
    }
}
public sealed record RelayPayload(string Title, string Body, string[] Labels, string ContextJson, string? ScreenshotBase64);
public static class RelayClient
{
    public static RelayPayload Payload(FrozenReport report) =>
        new(report.Title, report.Markdown, report.Labels.ToArray(), report.Json,
            report.ScreenshotPng is byte[] png ? Convert.ToBase64String(png) : null);
    // Only the confirmed Submit click calls this. Caller supplies a no-redirect, unauthenticated HTTP client.
    public static async Task<Uri> SendAsync(HttpClient http, ReporterSettings settings, FrozenReport report, CancellationToken cancel)
    {
        using var response = await http.PostAsJsonAsync(settings.RequireRelay(), Payload(report), cancel).ConfigureAwait(false);
        if ((int)response.StatusCode == 429) throw new IOException("Report limit reached. Wait before submitting again, or choose browser mode.");
        if (!response.IsSuccessStatusCode) throw new IOException("Relay did not accept the report. Keep your local bundle.");
        byte[] bytes = await HttpBytes.Read(response.Content, 8192, cancel).ConfigureAwait(false);
        using var json = JsonDocument.Parse(bytes);
        if (!Uri.TryCreate(json.RootElement.GetProperty("issue_url").GetString(), UriKind.Absolute, out var issue) ||
            issue.Scheme != "https" || issue.Host != "github.com" || !string.IsNullOrEmpty(issue.UserInfo) ||
            !issue.AbsolutePath.StartsWith("/" + IssueUrl.Repository + "/issues/", StringComparison.Ordinal) ||
            !long.TryParse(issue.Segments.Last().Trim('/'), out _))
            throw new IOException("Relay returned an unexpected issue URL.");
        return issue;
    }
}
public static class HttpBytes
{
    public static async Task<byte[]> Read(HttpContent content, int max, CancellationToken cancel)
    {
        if (content.Headers.ContentLength > max) throw new IOException("Response exceeds limit.");
        using var input = await content.ReadAsStreamAsync(cancel).ConfigureAwait(false);
        using var output = new MemoryStream(); byte[] buffer = new byte[8192]; int n;
        while ((n = await input.ReadAsync(buffer, cancel).ConfigureAwait(false)) > 0)
        { if (output.Length + n > max) throw new IOException("Response exceeds limit."); output.Write(buffer, 0, n); }
        return output.ToArray();
    }
}
