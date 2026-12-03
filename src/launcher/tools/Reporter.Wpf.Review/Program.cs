using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using Kja.Reporter;
using Kja.Reporter.Wpf;
static class Program
{
    [STAThread]
    static void Main(string[] args)
    {
        if (args.Length != 1) throw new ArgumentException("Choose a new lane-owned output folder.");
        string root = Path.GetFullPath(args[0]); Directory.CreateDirectory(root);
        System.Windows.Media.RenderOptions.ProcessRenderMode = System.Windows.Interop.RenderMode.SoftwareOnly;
        var app = new Application();
        var options = new ReporterHostOptions(root, new(root,"unused.json",new Dictionary<string,string>(),"saves"),new("K2","101per","JKA"),new(),root,root);
        string stale = Path.Combine(root, ".kja/runtime/launcher/reporter-settings_v001.ini");
        Directory.CreateDirectory(Path.GetDirectoryName(stale)!);
        File.WriteAllText(stale, "delivery_mode=relay\nrelay_endpoint=invalid");
        var browser = ReporterHostOptions.ForGame(root, new("K1"), forceBrowser: true);
        if (browser.Delivery.Mode != DeliveryMode.Browser || browser.Delivery.RelayEndpoint != null)
            throw new Exception("Playtest reporter did not force no-server delivery.");
        var report = new ReporterWindow(options);
        var update = new UpdateWindow(new(root,Path.Combine(root,"unused.json"),root,root,"","",_ => throw new Exception("Handoff prohibited in review"), PrivateRepository: true));
        var privateText = string.Join(" ", ((StackPanel)((ScrollViewer)update.Content).Content).Children.OfType<TextBlock>().Select(t => t.Text));
        if (!privateText.Contains("is private", StringComparison.Ordinal) || privateText.Contains("SWTOR", StringComparison.Ordinal))
            throw new Exception("Private update view must show its availability message without installer fields.");
        foreach (var pair in new[] {("reporter", (Window)report),("updates",(Window)update)})
        {
            // Never Show(): no HWND, desktop input, collection, network or process start.
            var content = (FrameworkElement)pair.Item2.Content!; pair.Item2.Content = null;
            var rootVisual = new Border { Background = pair.Item2.Background, Child = content };
            System.Windows.Documents.TextElement.SetForeground(rootVisual, pair.Item2.Foreground);
            System.Windows.Documents.TextElement.SetFontSize(rootVisual, 14);
            rootVisual.Measure(new Size(780,780)); rootVisual.Arrange(new Rect(0,0,780,780));rootVisual.UpdateLayout();
            var image = new RenderTargetBitmap(780,780,96,96,PixelFormats.Pbgra32); image.Render(rootVisual);
            var png = new PngBitmapEncoder();png.Frames.Add(BitmapFrame.Create(image));
            using var file = new FileStream(Path.Combine(root,pair.Item1+".png"),FileMode.CreateNew);png.Save(file);
        }
        // Verify pixel-only re-encoding strips a synthetic author metadata field.
        var metadata = new BitmapMetadata("png");metadata.SetQuery("/tEXt/{str=Author}","SyntheticPrivateAuthor");
        byte[] pixels = new byte[16*16*4];Array.Fill(pixels,(byte)220);
        var source = BitmapSource.Create(16,16,96,96,PixelFormats.Bgra32,null,pixels,64);
        var encoder = new PngBitmapEncoder();encoder.Frames.Add(BitmapFrame.Create(source,null,metadata,null));
        string input = Path.Combine(root,"metadata-input.png");
        using (var file = new FileStream(input,FileMode.CreateNew)) encoder.Save(file);
        byte[] sanitized=Screenshot.Sanitize(input);
        if (System.Text.Encoding.Latin1.GetString(sanitized).Contains("SyntheticPrivateAuthor")) throw new Exception("Metadata leaked.");
        using (var file = new FileStream(Path.Combine(root,"sanitized.png"),FileMode.CreateNew)) file.Write(sanitized);
        if (ReporterLauncher.TryOpenFromArgs(["--unrelated"],out _)) throw new Exception("Startup handler captured unrelated args.");
        Console.WriteLine("PASS offscreen reporter/update render; screenshot metadata stripped; unrelated startup args ignored. No window shown, socket, shell or game call.");
        app.Shutdown();
    }
}
