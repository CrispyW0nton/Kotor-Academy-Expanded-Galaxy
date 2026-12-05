using System.IO;
using System.Text.Json;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using KotorAcademy.Launcher;
using KotorAcademy.Launcher.Core;

internal static class Program
{
    [STAThread]
    private static int Main(string[] args)
    {
        if (args.Length != 1 || !Path.IsPathFullyQualified(args[0]) || Directory.Exists(args[0]))
            throw new ArgumentException("Supply an absent, absolute LAUNCH02 output directory.");
        string lane = Environment.GetEnvironmentVariable("KJA_REVIEW_LANE") ?? throw new ArgumentException("KJA_REVIEW_LANE is required.");
        string output = Path.GetFullPath(args[0]);
        if (!output.StartsWith(Path.TrimEndingDirectorySeparator(Path.GetFullPath(lane)) + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase))
            throw new ArgumentException("Review output must be inside LAUNCH02.");
        Directory.CreateDirectory(output);
        System.Windows.Media.RenderOptions.ProcessRenderMode = System.Windows.Interop.RenderMode.SoftwareOnly;
        var app = new App(); app.InitializeComponent(); // Do not call Run, Show, or App.OnStartup.
        var receipts = new List<object>();
        string fixtures = "";
        string[] failures = [];
        foreach (var page in new[] { "main", "k1-enabled", "credits", "settings", "verify" }.Concat(failures))
        {
            var options = LauncherOptions.Parse(["--game", Path.Combine(output, "synthetic-k2")], AppContext.BaseDirectory);
            var campaigns = page == "k1-enabled" ? new CampaignCatalog(new("KOTOR II", options.Game), new("KOTOR I", options.Game, "k1"), null) : null;
            var window = new MainWindow(options, true, campaigns);
            if (failures.Contains(page, StringComparer.Ordinal))
            {
                string message = File.ReadAllText(Path.Combine(fixtures, "handoff-" + page, "screen.txt"));
                window.ReviewLaunchFailure(message);
                if (window.PageTitle.Text != "Could not start KOTOR II" ||
                    window.PageContent.Children[0] is not System.Windows.Controls.Button retry || !string.Equals(retry.Content as string, "Retry", StringComparison.Ordinal) ||
                    window.PageContent.Children[1] is not System.Windows.Controls.TextBox detail || detail.Text != message)
                    throw new Exception("Play failure overlay did not show the fixture result and Retry.");
            }
            else window.ReviewPage(page == "k1-enabled" ? "main" : page);
            var root = window.ReviewRoot;
            root.Measure(new Size(600, 736)); root.Arrange(new Rect(0, 0, 600, 736)); root.UpdateLayout();
            foreach (double scale in page == "main" ? new[] { 1.0, 1.5, 2.0 } : new[] { 1.0 })
            {
                var frame = new RenderTargetBitmap((int)(600 * scale), (int)(736 * scale), 96 * scale, 96 * scale, PixelFormats.Pbgra32);
                frame.Render(root); var encoder = new PngBitmapEncoder(); encoder.Frames.Add(BitmapFrame.Create(frame));
                var name = page + "_" + (int)(100 * scale) + "_v001.png";
                using var file = new FileStream(Path.Combine(output, name), FileMode.CreateNew); encoder.Save(file);
                receipts.Add(new { name, width = frame.PixelWidth, height = frame.PixelHeight, logicalWidth = 600, logicalHeight = 736, dpi = 96 * scale });
            }
            if (page == "main")
            {
                if (window.K1Button.IsEnabled) throw new Exception("KOTOR I unexpectedly enabled.");
                if (window.Icon == null) throw new Exception("Missing chosen icon.");
            }
            if (page == "k1-enabled" && !window.K1Button.IsEnabled) throw new Exception("KOTOR I flag did not enable entry.");
            if (page == "k1-enabled")
            {
                window.K1Button.RaiseEvent(new RoutedEventArgs(System.Windows.Controls.Primitives.ButtonBase.ClickEvent));
                if (!window.StatusText.Text.Contains("KOTOR I", StringComparison.Ordinal)) throw new Exception("Campaign selection failed.");
            }
            if (page is "main" or "settings")
            {
                var content = (FrameworkElement)window.Content;
                content.Measure(new Size(420, 483)); content.Arrange(new Rect(0, 0, 420, 483)); content.UpdateLayout();
                var frame = new RenderTargetBitmap(420, 483, 96, 96, PixelFormats.Pbgra32); frame.Render(content);
                var encoder = new PngBitmapEncoder(); encoder.Frames.Add(BitmapFrame.Create(frame));
                var name = page + "_minimum_420x483_v001.png";
                using var file = new FileStream(Path.Combine(output, name), FileMode.CreateNew); encoder.Save(file);
                receipts.Add(new { name, width = 420, height = 483, logicalWidth = 420, logicalHeight = 483, dpi = 96 });
            }
            window.Close();
        }
        var extra = new MainWindow(LauncherOptions.Parse(["--game", Path.Combine(output, "synthetic-k2")], AppContext.BaseDirectory), true, null);
        var pictures = new List<(string, Window, double)>
        {
            ("message", Kja.Reporter.Wpf.Brand.Build(null, "Kotor Academy", "The launcher is already open for this installation."), 500),
            ("message_error", Kja.Reporter.Wpf.Brand.Build(null, "Kotor Academy could not start", "The shortcut does not match this Setup-owned installation."), 500),
            ("setup_progress", new SetupProgressWindow(false).View, 440),
            ("bug_report", new Kja.Reporter.Wpf.ReporterWindow(Kja.Reporter.Wpf.ReporterHostOptions.ForGame(Path.Combine(output, "synthetic-k2"), new("K2"), forceBrowser: true)), 780),
        };
        extra.ReviewPage("delta");
        if (extra.ReviewDelta is { } delta) pictures.Add(("updates", delta, 540));
        foreach (var (name, view, wide) in pictures)
        {
            var root = (FrameworkElement)view.Content;
            double high = name == "bug_report" ? 780 : double.PositiveInfinity;
            root.Measure(new Size(wide, high));
            var size = new Size(wide, double.IsInfinity(high) ? root.DesiredSize.Height : high);
            root.Arrange(new Rect(size)); root.UpdateLayout();
            var frame = new RenderTargetBitmap((int)size.Width, (int)size.Height, 96, 96, PixelFormats.Pbgra32);
            frame.Render(root);
            var encoder = new PngBitmapEncoder(); encoder.Frames.Add(BitmapFrame.Create(frame));
            using var file = new FileStream(Path.Combine(output, name + "_v001.png"), FileMode.CreateNew); encoder.Save(file);
        }
        File.WriteAllText(Path.Combine(output, "evidence_v001.json"), JsonSerializer.Serialize(new { status = "OFFSCREEN_WPF_RENDER_PASSED", frames = receipts,
            limitations = "No displayed window, desktop input, game/backend start, audio, monitor DPI transition or physical controller tested. Refusal image is illustrative, not backend execution." }, new JsonSerializerOptions { WriteIndented = true }));
        Console.WriteLine("PASS WPF resource loading, all pages, chosen icon, campaign flags and 100/150/200% offscreen render. No game or backend started.");
        return 0;
    }
}
