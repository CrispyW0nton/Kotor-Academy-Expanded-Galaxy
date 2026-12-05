using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using Kja.Reporter;

namespace Kja.Reporter.Wpf;

public sealed record ReporterHostOptions(string GameRoot, CollectionPlan Collection, SessionContext Session,
    ReporterSettings Delivery, string BundleRoot, string CacheRoot)
{
    public static ReporterHostOptions ForGame(string game, SessionContext? session = null, bool forceBrowser = false)
    {
        string local = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "KotorAcademy", "Reporter");
        session ??= new();
        string manifest;
        CollectionPlan plan;
        string? install = Path.GetDirectoryName(Path.GetFullPath(game).TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar));
        bool portable = install != null && Directory.Exists(Path.Combine(install, "k1game")) && Directory.Exists(Path.Combine(install, "game"));
        if (portable)
        {
            // v014: portable layout - logs live under the install root, per campaign.
            bool k1 = session.Campaign == "K1";
            string campaignDir = k1 ? "k1game" : "game";
            try { manifest = Path.GetRelativePath(install!, InstalledManifest.Resolve(game)); }
            catch (Exception e) when (Ui.Expected(e)) { manifest = "game/.kja/runtime/launcher/version_v001.json"; }
            string kja = "game/.kja/state/portable-sessions/none.log";
            try
            {
                var newest = new DirectoryInfo(Path.Combine(install!, "game", ".kja", "state", "portable-sessions"))
                    .EnumerateFiles("*.log").Take(5000).Where(f => (f.Attributes & FileAttributes.ReparsePoint) == 0)
                    .OrderByDescending(f => f.LastWriteTimeUtc).FirstOrDefault();
                if (newest != null) kja = Path.GetRelativePath(install!, newest.FullName).Replace('\\', '/');
            }
            catch (Exception e) when (Ui.Expected(e)) { }
            plan = new(install!, manifest, new Dictionary<string,string> {
                ["KJA"] = kja, ["bridge"] = campaignDir + "/patches/kja_bridge.log",
                ["JA"] = k1 ? "ja_k1/home/base/qconsole.log" : "ja_home/base/qconsole.log" }, campaignDir + "/saves");
        }
        else
        {
            try { manifest = Path.GetRelativePath(game, InstalledManifest.Resolve(game)); }
            catch (Exception e) when (Ui.Expected(e)) { manifest = ".kja/runtime/launcher/version_v001.json"; }
            plan = new(game, manifest,
                new Dictionary<string,string> { ["KJA"] = "kja.log", ["bridge"] = "patches/kja_bridge.log", ["JA"] = "base/ja.log" }, "saves");
        }
        return new(game, plan, session, forceBrowser ? new ReporterSettings() : ReporterSettings.Load(LocalFiles.Under(game, ".kja/runtime/launcher/reporter-settings_v001.ini")),
            Path.Combine(local, "Reports"), Path.Combine(local, "UpdateCache"));
    }
}
public static class ReporterLauncher
{
    public static bool TryOpenFromArgs(string[] args, out Window? window)
    {
        window = null;
        if (args.Length == 0 || args[0] != "--bug-report") return false;
        var values = new Dictionary<string, string>(StringComparer.Ordinal);
        for (int i = 1; i < args.Length; i += 2)
        {
            if (i + 1 == args.Length || args[i] is not ("--game" or "--campaign" or "--module" or "--mode") ||
                !values.TryAdd(args[i], args[i + 1])) throw new ArgumentException("Invalid reporter startup arguments.");
        }
        string game = values.GetValueOrDefault("--game") ?? Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, "..", "..", ".."));
        if (!Path.IsPathFullyQualified(game)) throw new ArgumentException("Game root must be absolute.");
        string campaign = values.GetValueOrDefault("--campaign", "Unknown"), mode = values.GetValueOrDefault("--mode", "Unknown");
        string module = values.GetValueOrDefault("--module", "Unknown");
        if (campaign is not ("K1" or "K2" or "Unknown") || mode is not ("JKA" or "KOTOR" or "Unknown") ||
            module.Length is < 1 or > 32 || module.Any(c => !char.IsAsciiLetterOrDigit(c) && c != '_'))
            throw new ArgumentException("Invalid reporter session context.");
        window = new ReporterWindow(ReporterHostOptions.ForGame(game, new(campaign, module, mode), forceBrowser: true));
        return true;
    }
}
internal static class Ui
{
    public static bool Expected(Exception e) => e is IOException or UnauthorizedAccessException or ArgumentException or
        InvalidOperationException or FormatException or System.Text.Json.JsonException or System.ComponentModel.Win32Exception or
        System.Net.Http.HttpRequestException or OperationCanceledException or KeyNotFoundException or NotSupportedException;
    public static HttpClient Http() => new(new HttpClientHandler { AllowAutoRedirect = false, UseCookies = false, UseDefaultCredentials = false })
        { Timeout = TimeSpan.FromMinutes(30) };
    public static void Open(string target) => Process.Start(new ProcessStartInfo(target) { UseShellExecute = true });
    public static void Configure(Window window, string title)
    {
        window.Title = title; window.Width = 780; window.Height = 780; window.MinWidth = 480; window.MinHeight = 480;
        window.WindowStartupLocation = WindowStartupLocation.CenterOwner;
        window.FontFamily = new FontFamily("Segoe UI"); window.FontSize = 14;
    }
    public static System.Windows.Controls.TextBlock Text(string text) => new()
        { Text = text, TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 8, 0, 8), Foreground = new SolidColorBrush(Color.FromRgb(0xEE, 0xE9, 0xDD)) };
    public static System.Windows.Controls.Button Button(string text) => new()
        { Content = text, Padding = new Thickness(12, 7, 12, 7), Margin = new Thickness(0, 5, 8, 5), MinHeight = 36 };
    public static System.Windows.Controls.TextBox Box(int max, bool multiline = true) => new()
        { MaxLength = max, AcceptsReturn = multiline, TextWrapping = TextWrapping.Wrap, MinHeight = multiline ? 65 : 30,
            VerticalScrollBarVisibility = System.Windows.Controls.ScrollBarVisibility.Auto };
}
public static class Screenshot
{
    // Decode only the user-selected local image; no metadata, original name/path or EXIF survives.
    public static byte[] Sanitize(string path)
    {
        if (Path.GetExtension(path).ToLowerInvariant() is not (".png" or ".jpg" or ".jpeg"))
            throw new ArgumentException("Select a PNG or JPEG image.");
        var data = LocalFiles.ReadBounded(path, 8 * 1024 * 1024);
        using var source = new MemoryStream(data);
        var decoder = BitmapDecoder.Create(source, BitmapCreateOptions.DelayCreation, BitmapCacheOption.OnDemand);
        var frame = decoder.Frames[0];
        if (frame.PixelWidth is < 1 or > 4096 || frame.PixelHeight is < 1 or > 4096 ||
            (long)frame.PixelWidth * frame.PixelHeight > 12_000_000) throw new ArgumentException("Screenshot must be at most 4096 pixels per side and 12 megapixels.");
        var converted = new FormatConvertedBitmap(frame, PixelFormats.Bgra32, null, 0);
        int stride = converted.PixelWidth * 4;
        byte[] pixels = new byte[stride * converted.PixelHeight]; converted.CopyPixels(pixels, stride, 0);
        var clean = BitmapSource.Create(converted.PixelWidth, converted.PixelHeight, 96, 96, PixelFormats.Bgra32, null, pixels, stride);
        var encoder = new PngBitmapEncoder(); encoder.Frames.Add(BitmapFrame.Create(clean));
        using var result = new MemoryStream(); encoder.Save(result);
        if (result.Length > 4 * 1024 * 1024) throw new ArgumentException("Re-encoded screenshot exceeds 4 MiB.");
        return result.ToArray();
    }
    public static BitmapSource Image(byte[] data)
    {
        using var stream = new MemoryStream(data);
        var image = new BitmapImage(); image.BeginInit(); image.CacheOption = BitmapCacheOption.OnLoad;
        image.StreamSource = stream; image.EndInit(); image.Freeze(); return image;
    }
}
public static class Hardware
{
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    private struct DisplayDevice
    {
        public int Size;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string Name;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string Description;
        public uint Flags;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string Id;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string Key;
    }
    [StructLayout(LayoutKind.Sequential)]
    private struct MemoryStatus
    { public uint Length, Load; public ulong TotalPhysical, AvailablePhysical, TotalPage, AvailablePage, TotalVirtual, AvailableVirtual, Extended; }
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool EnumDisplayDevices(string? name, uint index, ref DisplayDevice device, uint flags);
    [DllImport("kernel32.dll")] [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool GlobalMemoryStatusEx(ref MemoryStatus status);
    public static HardwareContext Collect()
    {
        string gpu = "Unavailable"; var d = new DisplayDevice { Size = Marshal.SizeOf<DisplayDevice>(), Name = "", Description = "", Id = "", Key = "" };
        if (EnumDisplayDevices(null, 0, ref d, 0)) gpu = d.Description;
        var memory = new MemoryStatus { Length = (uint)Marshal.SizeOf<MemoryStatus>() };
        long ram = GlobalMemoryStatusEx(ref memory) ? (long)Math.Round(memory.TotalPhysical / (1024d * 1024 * 1024)) : 0;
        return new(RuntimeInformation.OSDescription, gpu, ram);
    }
}
