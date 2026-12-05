// SPDX-License-Identifier: GPL-2.0-or-later
using System.Security.Cryptography;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace KotorAcademy.Launcher.Core;

public static class PlayerModState
{
    private const string ModsPath = ".kja-mods/mods.json";
    private const string LedgerPath = ".kja-mods/ledger.json";

    public static bool HasMods(string installRoot)
    {
        using var mods = Read(installRoot, ModsPath);
        if (Registry(mods).Any()) return true;
        using var ledger = Read(installRoot, LedgerPath);
        return LedgerRows(ledger).Any();
    }

    private static IEnumerable<JsonElement> Registry(JsonDocument? mods)
    {
        if (mods is null) return [];
        if (mods.RootElement.ValueKind == JsonValueKind.Array) return mods.RootElement.EnumerateArray();
        if (ModsReply.Field(mods.RootElement, "mods") is { ValueKind: JsonValueKind.Array } rows) return rows.EnumerateArray();
        throw new IOException("Setup's player mod registry has an unrecognized format.");
    }

    private static IEnumerable<JsonProperty> LedgerRows(JsonDocument? ledger)
    {
        if (ledger is null) return [];
        var root = ledger.RootElement;
        var files = ModsReply.Field(root, "files");
        if (files.ValueKind == JsonValueKind.Undefined) files = ModsReply.Field(root, "paths");
        if (files.ValueKind != JsonValueKind.Object)
            throw new IOException("Setup's player mod ledger has an unrecognized file list.");
        return files.EnumerateObject();
    }

    private static JsonDocument? Read(string root, string relative)
    {
        string path = Path.Combine(root, relative);
        SafePath.NoLinks(path);
        try
        {
            using var input = File.OpenRead(path);
            if (input.Length > 64 * 1024 * 1024) throw new IOException("Player mod metadata is too large to read.");
            return JsonDocument.Parse(input);
        }
        catch (FileNotFoundException) { return null; }
        catch (DirectoryNotFoundException) { return null; }
        catch (JsonException error) { throw new IOException("Setup's player mod metadata could not be read.", error); }
    }

    public static Task<ModVerification> VerifyAsync(string installRoot) =>
        Task.Run(() => Verify(installRoot));

    private static ModVerification Verify(string installRoot)
    {
        using var mods = Read(installRoot, ModsPath);
        using var ledger = Read(installRoot, LedgerPath);
        var names = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (var mod in Registry(mods))
        {
            if (ModsReply.Text(mod, "id") is { } id) names[id] = ModsReply.Text(mod, "name") ?? id;
        }
        var changes = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        var drift = new List<string>();
        foreach (var entry in LedgerRows(ledger))
        {
            string path = Normalize(ModsReply.Text(entry.Value, "path") ?? entry.Name) ?? throw new IOException("Setup's player mod ledger has an invalid game path.");
            var owners = ModsReply.Items(entry.Value, "owners").ToArray();
            if (owners.Length == 0) owners = ModsReply.Items(entry.Value, "owner_chain").ToArray();
            JsonElement last = owners.LastOrDefault();
            string? id = ModsReply.AsText(last) ?? ModsReply.Text(last, "id") ?? ModsReply.Text(last, "mod_id");
            string? owner = ModsReply.Text(last, "name") ?? (id is null ? null : names.GetValueOrDefault(id, id));
            if (owner is null) continue;

            string installed = Path.Combine(installRoot, path);
            SafePath.NoLinks(installed);
            var final = ModsReply.Field(entry.Value, "final_sha256");
            if (final.ValueKind == JsonValueKind.Undefined) final = ModsReply.Field(entry.Value, "final_sha");
            if (final.ValueKind == JsonValueKind.Undefined)
                throw new IOException("Setup's player mod ledger is missing the final hash for " + path + ".");
            bool matches = MatchesRecordedOutput(installed, final);
            if (matches) changes.Add(path, "changed by player mod " + owner);
            else drift.Add(path + " — differs from the recorded output of player mod " + owner);
        }
        return new(changes, drift);
    }

    private static bool MatchesRecordedOutput(string path, JsonElement final)
    {
        try
        {
            if ((File.GetAttributes(path) & FileAttributes.Directory) != 0 ||
                ModsReply.AsText(final) is not { Length: 64 } expected) return false;
            using var file = File.OpenRead(path);
            return Convert.ToHexString(SHA256.HashData(file)).Equals(expected, StringComparison.OrdinalIgnoreCase);
        }
        catch (FileNotFoundException) { return final.ValueKind == JsonValueKind.Null; }
        catch (DirectoryNotFoundException) { return final.ValueKind == JsonValueKind.Null; }
    }

    internal static string? Normalize(string path)
    {
        string normalized = path.Replace('\\', '/');
        if (normalized.Split('/').Any(part => part is "" or "." or ".." || part.IndexOfAny(Path.GetInvalidFileNameChars()) >= 0))
            return null;
        return normalized.StartsWith("game/", StringComparison.OrdinalIgnoreCase) ||
            normalized.StartsWith("k1game/", StringComparison.OrdinalIgnoreCase) ? normalized : null;
    }

    public static Task WriteMarkerAsync(string game, string launcherVersion) => Task.Run(() =>
    {
        string marker = Path.Combine(game, ".kja", "state", "mods_aware.json");
        SafePath.NoLinks(marker);
        string folder = Path.GetDirectoryName(marker)!;
        Directory.CreateDirectory(folder);
        string scratch = Path.Combine(folder, $"mods_aware.{Guid.NewGuid():N}.tmp");
        try
        {
            using (var output = new FileStream(scratch, FileMode.CreateNew, FileAccess.Write, FileShare.None))
            {
                JsonSerializer.Serialize(output, new { mods_aware = 1, launcher_version = launcherVersion });
                output.Flush(flushToDisk: true);
            }
            File.Move(scratch, marker, overwrite: true);
        }
        finally { File.Delete(scratch); }
    });
}

public sealed record ModVerification(IReadOnlyDictionary<string, string> Changes, IReadOnlyList<string> Drift)
{
    public BackendResult Annotate(BackendResult result)
    {
        if (Changes.Count == 0 && Drift.Count == 0) return result;
        string output = result.Output;
        bool modOnly = false;
        try
        {
            if (JsonNode.Parse(output) is JsonObject report && report["changed"] is JsonArray changed)
            {
                var modRows = new JsonArray();
                foreach (var node in changed.OfType<JsonObject>().ToArray())
                {
                    if ((node["path"] ?? node["target"]) is not JsonValue value ||
                        !value.TryGetValue<string>(out var raw)) continue;
                    string? path = PlayerModState.Normalize(raw);
                    if (path is null || !Changes.TryGetValue(path, out string? label)) continue;
                    changed.Remove(node);
                    modRows.Add(new JsonObject { ["path"] = path, ["reason"] = label });
                }
                if (modRows.Count > 0) report["player_mod_changes"] = modRows;
                // Keep the native exit code. It can report backup or host failures independently.
                output = report.ToJsonString(new JsonSerializerOptions { WriteIndented = true });
                modOnly = modRows.Count > 0 && changed.Count == 0;
            }
        }
        catch (JsonException) { /* The portable verifier sometimes emits a plain-text refusal. */ }

        var lines = Changes.OrderBy(row => row.Key).Select(row => row.Key + " — " + row.Value).Concat(Drift);
        return result with { Output = string.Join(Environment.NewLine, lines) + Environment.NewLine + Environment.NewLine +
            (modOnly ? "Setup verification details" + Environment.NewLine : "") + output };
    }
}
