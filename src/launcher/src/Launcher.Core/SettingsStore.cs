using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace KotorAcademy.Launcher.Core;

public static class SafePath
{
    public static void NoLinks(string path)
    {
        for (var p = new FileInfo(Path.GetFullPath(path)); p != null; p = p.Directory is { } d ? new FileInfo(d.FullName) : null)
        {
            if ((File.Exists(p.FullName) || Directory.Exists(p.FullName)) &&
                (File.GetAttributes(p.FullName) & FileAttributes.ReparsePoint) != 0)
                throw new IOException("Linked installation paths are not supported: " + p.FullName);
        }
    }
}

public sealed class IniSnapshot
{
    public string PathName { get; }
    public IniDocument Document { get; }
    private readonly byte[] original;
    private readonly Encoding encoding;
    private readonly byte[] preamble;
    private byte[]? installed;

    public IniSnapshot(string path)
    {
        PathName = System.IO.Path.GetFullPath(path);
        SafePath.NoLinks(PathName);
        using var file = new FileStream(PathName, FileMode.Open, FileAccess.Read, FileShare.Read);
        if (file.Length > IniDocument.MaxBytes) throw new InvalidDataException("INI exceeds 1 MiB.");
        original = new byte[checked((int)file.Length)];
        file.ReadExactly(original);
        int offset;
        if (original.AsSpan().StartsWith(new byte[] { 0xff, 0xfe })) { encoding = new UnicodeEncoding(false, false, true); offset = 2; }
        else if (original.AsSpan().StartsWith(new byte[] { 0xfe, 0xff })) { encoding = new UnicodeEncoding(true, false, true); offset = 2; }
        else if (original.AsSpan().StartsWith(new byte[] { 0xef, 0xbb, 0xbf })) { encoding = new UTF8Encoding(false, true); offset = 3; }
        else { encoding = new UTF8Encoding(false, true); offset = 0; }
        preamble = original[..offset];
        string text;
        try { text = encoding.GetString(original, offset, original.Length - offset); }
        catch (DecoderFallbackException) when (offset == 0)
        {
            Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);
            encoding = Encoding.GetEncoding(1252, EncoderFallback.ExceptionFallback, DecoderFallback.ExceptionFallback);
            text = encoding.GetString(original);
        }
        Document = new IniDocument(text);
    }

    private void Match(byte[] expected)
    {
        SafePath.NoLinks(PathName);
        using var file = new FileStream(PathName, FileMode.Open, FileAccess.Read, FileShare.Read);
        if (file.Length != expected.Length || !SHA256.HashData(file).AsSpan().SequenceEqual(SHA256.HashData(expected)))
            throw new IOException("INI changed since this dialog opened. Reopen Configure before saving.");
    }

    public void CheckUnchanged() => Match(original);

    public string Replace(string suffix)
    {
        Match(original);
        var bytes = preamble.Concat(encoding.GetBytes(Document.ToString())).ToArray();
        if (bytes.Length > IniDocument.MaxBytes) throw new InvalidDataException("Resulting INI exceeds 1 MiB.");
        string temporary = PathName + ".kja-new-" + suffix;
        string backup = PathName + ".kja-backup-" + suffix;
        using (var file = new FileStream(temporary, FileMode.CreateNew, FileAccess.Write, FileShare.None))
        { file.Write(bytes); file.Flush(true); }
        // Recheck after staging. File.Replace atomically preserves the replaced file in a fresh backup.
        Match(original);
        File.Replace(temporary, PathName, backup);
        installed = bytes;
        return backup;
    }

    public void Restore(string suffix)
    {
        if (installed == null) return;
        Match(installed); // Never overwrite another program's later edit during rollback.
        string temporary = PathName + ".kja-rollback-" + suffix;
        using (var file = new FileStream(temporary, FileMode.CreateNew, FileAccess.Write, FileShare.None))
        { file.Write(original); file.Flush(true); }
        File.Replace(temporary, PathName, PathName + ".kja-failed-save-" + suffix);
        installed = null;
    }
}

public sealed class SettingsStore
{
    private readonly string root;
    private readonly IniSnapshot game;
    private readonly IniSnapshot bridge;
    public PlayerSettings Values => PlayerSettings.Read(game.Document, bridge.Document);

    public SettingsStore(string gameRoot)
    {
        root = LaunchPlan.Absolute(gameRoot);
        RequireIdle();
        game = new IniSnapshot(Path.Combine(root, "swkotor2.ini"));
        bridge = new IniSnapshot(Path.Combine(root, "patches", "kja_bridge.ini"));
    }

    /// <summary>v018: the install's one record lives in the KOTOR II folder (game/.kja); KOTOR I (k1game) shares it.</summary>
    private static string ManagedRoot(string root)
    {
        if (File.Exists(Path.Combine(root, ".kja", "current.json"))) return root;
        string parent = Path.GetDirectoryName(root) ?? root, game = Path.Combine(parent, "game");
        return string.Equals(Path.GetFileName(root), "k1game", StringComparison.OrdinalIgnoreCase) &&
            File.Exists(Path.Combine(game, ".kja", "current.json")) ? game : root;
    }

    private void RequireIdle()
    {
        SafePath.NoLinks(root);
        string managed = ManagedRoot(root);
        if (File.Exists(Path.Combine(managed, ".kja", "update.json")))
            throw new IOException("An installer transaction is unfinished. Run Recover before changing settings.");
        // This UI belongs to the managed beta, whose lease it shares. The older
        // director keeper has a different ownership protocol; do not edit its INIs.
        try
        {
            using var pointer = ReadMetadata(Path.Combine(managed, ".kja", "current.json"), 8192, out _);
            var ptr = pointer.RootElement;
            string name = ptr.GetProperty("admission").GetString() ?? "";
            if (!Regex.IsMatch(name, "\\Atransactions/[0-9a-f]{32}/admission\\.json\\z") ||
                ptr.GetProperty("receipt").GetString() != name.Replace("admission.json", "receipt.json", StringComparison.Ordinal))
                throw new IOException("Invalid managed installation pointer.");
            using var admission = ReadMetadata(Path.Combine(managed, ".kja", name.Replace('/', Path.DirectorySeparatorChar)), 65536, out var bytes);
            var rec = admission.RootElement;
            if (Convert.ToHexStringLower(SHA256.HashData(bytes)) != ptr.GetProperty("admission_sha256").GetString() ||
                rec.GetProperty("root").GetString() != managed || rec.GetProperty("transaction").GetString() != name.Split('/')[1] ||
                rec.GetProperty("receipt_sha256").GetString() != ptr.GetProperty("sha256").GetString() ||
                rec.GetProperty("status").GetString() != "COMMITTED")
                throw new IOException("Managed installation is not committed or its admission record changed.");
        }
        catch (Exception e) when (e is JsonException or KeyNotFoundException or InvalidOperationException or FileNotFoundException or DirectoryNotFoundException)
        { throw new IOException("This install's record could not be read, so Configure cannot change its settings. Ask on our Discord and send KJA_SETUP_LOG.txt from your install folder.", e); }
    }

    private static JsonDocument ReadMetadata(string path, int limit, out byte[] bytes)
    {
        SafePath.NoLinks(path);
        using var file = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read);
        if (file.Length > limit) throw new IOException("Installation metadata exceeds its bounded read budget.");
        bytes = new byte[checked((int)file.Length)]; file.ReadExactly(bytes);
        return JsonDocument.Parse(bytes, new JsonDocumentOptions { MaxDepth = 16 });
    }

    public IReadOnlyList<string> Save(PlayerSettings settings)
    {
        using var lease = new InstallationLease(root);
        RequireIdle();
        game.CheckUnchanged(); bridge.CheckUnchanged();
        settings.Apply(game.Document, bridge.Document);
        string suffix = DateTime.UtcNow.ToString("yyyyMMddTHHmmssfff") + "-" + Guid.NewGuid().ToString("N");
        var backups = new List<string>();
        try
        {
            backups.Add(game.Replace(suffix));
            RequireIdle();
            backups.Add(bridge.Replace(suffix));
            return backups;
        }
        catch (Exception saveError) when (saveError is IOException or UnauthorizedAccessException)
        {
            try { game.Restore(suffix); }
            catch (Exception rollbackError) when (rollbackError is IOException or UnauthorizedAccessException)
            { throw new IOException("Settings save and rollback were interrupted. Backups remain beside the INIs; inspect them before retrying.", new AggregateException(saveError, rollbackError)); }
            throw;
        }
    }
}
