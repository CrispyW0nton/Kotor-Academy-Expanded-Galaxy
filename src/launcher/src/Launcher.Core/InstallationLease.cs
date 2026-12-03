using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

namespace KotorAcademy.Launcher.Core;

public sealed class InstallationLease : IDisposable
{
    private readonly Mutex mutex;
    private static readonly Dictionary<int, string> caseFold = LoadCaseFold();

    private static Dictionary<int, string> LoadCaseFold()
    {
        using var stream = typeof(InstallationLease).Assembly.GetManifestResourceStream("Launcher.Core.CaseFold_v001.json")
            ?? throw new InvalidDataException("Missing installation identity data.");
        return JsonSerializer.Deserialize<Dictionary<int, string>>(stream) ?? throw new InvalidDataException("Invalid identity data.");
    }

    // Exact Python json.dumps(path.casefold(), ensure_ascii=True) identity used by installer/lease_v1.py.
    public static string Identity(string root)
    {
        var folded = new StringBuilder();
        foreach (Rune rune in LaunchPlan.Absolute(root).EnumerateRunes())
            folded.Append(caseFold.TryGetValue(rune.Value, out var value) ? value : rune.ToString());
        var json = new StringBuilder("\"");
        foreach (char c in folded.ToString())
        {
            if (c == '\\') json.Append("\\\\");
            else if (c == '"') json.Append("\\\"");
            else if (c < 32 || c > 126) json.Append("\\u").Append(((int)c).ToString("x4"));
            else json.Append(c);
        }
        json.Append('"');
        return Convert.ToHexStringLower(SHA256.HashData(Encoding.UTF8.GetBytes(json.ToString())));
    }

    public InstallationLease(string root)
    {
        mutex = new Mutex(false, "Global\\KotorAcademy-" + Identity(root));
        try
        {
            if (!mutex.WaitOne(0)) throw new IOException("Kotor Academy is in use by setup, verification, or a game session.");
        }
        catch (AbandonedMutexException)
        {
            mutex.ReleaseMutex(); mutex.Dispose();
            throw new IOException("A prior operation abandoned the installation lease. Run installer Recover first.");
        }
        catch { mutex.Dispose(); throw; }
    }

    public void Dispose() { mutex.ReleaseMutex(); mutex.Dispose(); }
}
