// SPDX-License-Identifier: GPL-2.0-or-later
using System.Diagnostics;
using System.Text;
using System.Text.Json;

namespace KotorAcademy.Launcher.Core;

/// <summary>v025m: a Setup whose size and SHA-256 the launcher verified against the signed manifest of the installed release.</summary>
public sealed record VerifiedSetup(string Path, long Bytes, string Sha256);

public sealed class SetupModsClient(string installRoot, Func<string?>? testInterpreter = null, Func<Task<VerifiedSetup?>>? verified = null)
{
    public const string DownloadMessage = "Download the current KJA-Setup.exe into the install folder";
    // v025m: the launcher gets the signed Setup of the installed release itself; these replace the download page
    public const string OfflineMessage = "Mods could not get the Setup helper for this release. Check your internet connection, then choose Retry.";
    public const string MissingMessage = "Mods could not find the Setup helper for this release. Update Kotor Academy, then choose Retry.";
    public static bool Unavailable(string? message) => message is not null &&
        (message.Contains(DownloadMessage, StringComparison.Ordinal) || message.Contains(OfflineMessage, StringComparison.Ordinal) ||
         message.Contains(MissingMessage, StringComparison.Ordinal));
    public string InstallRoot { get; } = LaunchPlan.Absolute(installRoot);

    public string? FindSetup()
    {
        foreach (string relative in new[] { "KJA-Setup.exe", ".kja-setup/KJA-Setup.exe" })
        {
            string path = Path.Combine(InstallRoot, relative);
            SafePath.NoLinks(path);
            if (File.Exists(path)) return path;
        }
        return null;
    }

    public Task<ModsReply> RunAsync(string verb, params string[] operands) => Task.Run(async () =>
    {
        var args = new List<string> { "mods", verb };
        args.AddRange(operands);
        args.Add("--json");
        VerifiedSetup? helper = null;
        string? local = null;
        if (verified is not null)
        {
            try { helper = await verified(); }
            catch (IOException) when ((local = FindSetup()) is not null) { }
        }
        string executable = helper?.Path ?? local ?? FindSetup() ?? throw new IOException(verified is null ? DownloadMessage : MissingMessage);
        if (testInterpreter?.Invoke() is { } interpreter)
        {
            args.Insert(0, executable);
            executable = LaunchPlan.Absolute(interpreter);
            SafePath.NoLinks(executable);
        }
        var info = new LaunchPlan(executable, InstallRoot, args).StartInfo();
        info.Environment["KJA_INSTALL_ROOT"] = InstallRoot;
        info.StandardOutputEncoding = info.StandardErrorEncoding = Encoding.UTF8;
        Process? started;
        // v025m: hold the verified Setup read-only from its hash check through process creation
        using (var image = helper is null ? null : new FileStream(helper.Path, FileMode.Open, FileAccess.Read, FileShare.Read))
        {
            if (image is not null && (image.Length != helper!.Bytes ||
                Convert.ToHexStringLower(System.Security.Cryptography.SHA256.HashData(image)) != helper.Sha256))
                throw new IOException("The Setup helper changed after it was verified. " + MissingMessage);
            started = Process.Start(info);
        }
        using var worker = started ?? throw new IOException("Setup could not start.");
        var stdout = ReadBounded(worker.StandardOutput, 32 * 1024 * 1024);
        var stderr = ReadBounded(worker.StandardError, 4096);
        await worker.WaitForExitAsync();
        string? output = await stdout;
        string? detail = await stderr;
        try
        {
            if (output is null) throw new IOException("Setup returned too many results to display.");
            using var document = JsonDocument.Parse(output);
            ModsReply result = ModsReply.Read(document.RootElement, verb);
            if (worker.ExitCode != 0 && result.Ok)
                throw new IOException($"Setup exited with code {worker.ExitCode}.");
            return result;
        }
        catch (JsonException error)
        {
            string explanation = string.IsNullOrWhiteSpace(detail) ? "" : " " + detail.Trim();
            throw new IOException("Setup did not return a valid Mods response. " + DownloadMessage + "." + explanation, error);
        }
    });

    private static async Task<string?> ReadBounded(StreamReader reader, int limit)
    {
        var text = new StringBuilder();
        char[] buffer = new char[4096];
        bool exceeded = false;
        int count;
        while ((count = await reader.ReadAsync(buffer.AsMemory())) != 0)
        {
            int kept = Math.Min(count, limit - text.Length);
            text.Append(buffer, 0, kept);
            exceeded |= kept < count;
        }
        return exceeded ? null : text.ToString();
    }
}

public sealed record ModOption(int Index, string Name);

public sealed record PlayerMod(string Id, string Name, string Campaign, string Kind, bool Enabled,
    long? ArchiveBytes, int SelectedOption, IReadOnlyList<ModOption> Options, string? Reason, string? ArchiveSha);

public sealed record ModsReply(bool Ok, string? Error, IReadOnlyList<PlayerMod> Mods,
    IReadOnlyList<string> Conflicts, IReadOnlyList<string> Blocked, IReadOnlyList<string> Foreign,
    long? TotalBytes, long? InstalledDelta, long? FreeBytes, bool HasModList)
{
    internal static ModsReply Read(JsonElement root, string verb)
    {
        if (root.ValueKind != JsonValueKind.Object || !root.TryGetProperty("ok", out var ok) ||
            ok.ValueKind is not (JsonValueKind.True or JsonValueKind.False))
            throw new JsonException("The Setup response has no success flag.");

        var rows = new List<PlayerMod>();
        var ids = new HashSet<string>(StringComparer.Ordinal);
        foreach (var row in Items(root, "mods"))
        {
            if (Text(row, "id") is not { Length: > 0 } id || !ids.Add(id))
                throw new JsonException("Setup returned an invalid mod ID.");
            var options = Items(row, "options").Select((option, position) => new ModOption(
                Number(option, "index") is long index ? checked((int)index) : position + 1,
                AsText(option) ?? Text(option, "name") ?? $"Option {position + 1}")).ToArray();
            var kind = Text(row, "kind") ?? "unknown";
            rows.Add(new(id, Text(row, "name") ?? id, (Text(row, "campaign") ?? "?").ToUpperInvariant(),
                kind, Field(row, "enabled").ValueKind == JsonValueKind.True,
                Number(row, "archive_bytes") ?? Number(row, "size_bytes") ?? Number(row, "size"),
                checked((int)(Number(row, "option") ?? Number(row, "selected_option") ?? 1)), options, Text(row, "reason"), Text(row, "archive_sha256")));
        }
        JsonElement sizes = Field(root, "sizes");
        bool success = ok.GetBoolean();
        string? error = Text(root, "error");
        var blocked = Messages(root, "blocked");
        return new(success, string.IsNullOrWhiteSpace(error) ? (blocked.Length == 0 ? null : string.Join(" ", blocked)) : error,
            rows, Messages(root, "conflicts"), blocked,
            Field(root, "foreign").ValueKind == JsonValueKind.Array ? Messages(root, "foreign") :
                verb == "scan" ? Messages(root, "files") : [],
            Number(sizes, "archive_bytes") ?? Number(sizes, "total_bytes") ?? Number(root, "archive_bytes"),
            Number(sizes, "installed_delta_bytes") ?? Number(sizes, "installed_delta") ?? Number(root, "installed_delta_bytes"),
            Number(root, "free_bytes"), Field(root, "mods").ValueKind == JsonValueKind.Array);
    }

    private static string[] Messages(JsonElement root, string key) => Items(root, key).Select(item =>
    {
        if (AsText(item) is { } message) return message;
        string? path = Text(item, "path") ?? Text(item, "target");
        string? reason = Text(item, "reason") ?? Text(item, "message") ?? Text(item, "error") ?? Text(item, "resolution");
        string? winner = Text(item, "winner") ?? Text(item, "later");
        string subject = path ?? Text(item, "name") ?? Text(item, "id") ?? "";
        return string.Join(" — ", new[] { subject, reason ?? "", winner is null ? "" : "Later mod: " + winner }
            .Where(value => value.Length > 0));
    }).Where(message => message.Length > 0).ToArray();

    internal static JsonElement Field(JsonElement item, string key) =>
        item.ValueKind == JsonValueKind.Object && item.TryGetProperty(key, out var value) ? value : default;
    internal static IEnumerable<JsonElement> Items(JsonElement item, string key) =>
        Field(item, key) is { ValueKind: JsonValueKind.Array } rows ? rows.EnumerateArray() : [];
    internal static string? AsText(JsonElement item) => item.ValueKind == JsonValueKind.String ? item.GetString() : null;
    internal static string? Text(JsonElement item, string key) => AsText(Field(item, key));
    internal static long? Number(JsonElement item, string key) =>
        Field(item, key) is { ValueKind: JsonValueKind.Number } value && value.TryGetInt64(out long n) ? n : null;
}
