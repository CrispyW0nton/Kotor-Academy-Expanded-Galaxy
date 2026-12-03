using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Shell;

namespace Kja.Reporter.Wpf;

/// <summary>The Kotor Academy look for every window besides the launcher's own page: black, gold frame, emblem.</summary>
public static class Brand
{
    private static readonly Brush Black = Solid(0x0C, 0x0D, 0x10), Field = Solid(0x15, 0x17, 0x1C), Gold = Solid(0xEF, 0xCE, 0x85),
        Frame = Solid(0xB8, 0x8A, 0x3C), Crimson = Solid(0x7A, 0x16, 0x12), Ink = Solid(0xEE, 0xE9, 0xDD);

    private static SolidColorBrush Solid(byte r, byte g, byte b)
    { var brush = new SolidColorBrush(Color.FromRgb(r, g, b)); brush.Freeze(); return brush; }

    private static Style Based(Type type, params Setter[] setters)
    {
        var style = new Style(type, Application.Current?.TryFindResource(type) as Style);
        foreach (var setter in setters) style.Setters.Add(setter);
        return style;
    }

    /// <summary>Wraps the window's content in the shared frame. Call it after the content is set.</summary>
    public static void Apply(Window window, string heading, double emblem = 300)
    {
        window.Background = Black; window.Foreground = Ink; window.FontFamily = new FontFamily("Segoe UI"); window.FontSize = 14;
        window.WindowStyle = WindowStyle.None;
        WindowChrome.SetWindowChrome(window, new WindowChrome { CaptionHeight = 0, CornerRadius = new CornerRadius(0),
            GlassFrameThickness = new Thickness(0), UseAeroCaptionButtons = false,
            ResizeBorderThickness = new Thickness(window.ResizeMode == ResizeMode.NoResize ? 0 : 5) });
        window.Resources[typeof(Button)] = Based(typeof(Button), new Setter(Control.BackgroundProperty, Field),
            new Setter(Control.BorderBrushProperty, Frame), new Setter(Control.ForegroundProperty, Gold));
        window.Resources[typeof(TextBox)] = Based(typeof(TextBox), new Setter(Control.BackgroundProperty, Field),
            new Setter(Control.BorderBrushProperty, Frame), new Setter(Control.ForegroundProperty, Ink));

        var body = (UIElement)window.Content;
        window.Content = null;
        var bar = new DockPanel { Background = Black, Height = 34, LastChildFill = true };
        var close = new Button { Content = "✕", Width = 42, Margin = new Thickness(0), Padding = new Thickness(0),
            BorderThickness = new Thickness(0), ToolTip = "Close" };
        System.Windows.Automation.AutomationProperties.SetName(close, "Close window");
        close.Click += (_, _) => window.Close();
        DockPanel.SetDock(close, Dock.Right);
        bar.Children.Add(close);
        bar.Children.Add(new TextBlock { Text = heading.ToUpperInvariant(), FontSize = 11, Foreground = Gold,
            Margin = new Thickness(14, 0, 0, 0), VerticalAlignment = VerticalAlignment.Center });
        bar.MouseLeftButtonDown += (_, e) => { if (e.ChangedButton == MouseButton.Left && e.ButtonState == MouseButtonState.Pressed) window.DragMove(); };
        var logo = new Image { Source = new BitmapImage(new Uri("pack://application:,,,/Reporter.Wpf;component/Assets/lockup_720.png")),
            Width = emblem, Margin = new Thickness(0, 2, 0, 8), HorizontalAlignment = HorizontalAlignment.Center };
        RenderOptions.SetBitmapScalingMode(logo, BitmapScalingMode.HighQuality);
        var rule = new Border { Height = 2, Background = Crimson, Margin = new Thickness(18, 0, 18, 0) };
        var dock = new DockPanel { LastChildFill = true };
        foreach (var part in new UIElement[] { bar, logo, rule }) { DockPanel.SetDock(part, Dock.Top); dock.Children.Add(part); }
        dock.Children.Add(body);
        window.Content = new Border { BorderBrush = Frame, BorderThickness = new Thickness(1), Background = Black, Child = dock };
    }

    /// <summary>A styled message. Returns true when the first button was pressed.</summary>
    public static bool Message(Window? owner, string title, string text, string ok = "OK", string? cancel = null) =>
        Build(owner, title, text, ok, cancel).ShowDialog() == true;

    public static Window Build(Window? owner, string title, string text, string ok = "OK", string? cancel = null)
    {
        var window = new Window { Title = title, Width = 500, SizeToContent = SizeToContent.Height, ResizeMode = ResizeMode.NoResize,
            WindowStartupLocation = owner is null ? WindowStartupLocation.CenterScreen : WindowStartupLocation.CenterOwner,
            ShowInTaskbar = owner is null };
        if (owner is not null) window.Owner = owner;
        var panel = new StackPanel { Margin = new Thickness(24, 16, 24, 18) };
        panel.Children.Add(new TextBlock { Text = text, TextWrapping = TextWrapping.Wrap, Foreground = Ink, LineHeight = 21,
            TextAlignment = TextAlignment.Center, Margin = new Thickness(0, 0, 0, 14) });
        var row = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Center };
        var yes = new Button { Content = ok, MinWidth = 120, IsDefault = true, IsCancel = cancel is null, Margin = new Thickness(5, 0, 5, 0) };
        yes.Click += (_, _) => window.DialogResult = true;
        row.Children.Add(yes);
        if (cancel is not null) row.Children.Add(new Button { Content = cancel, MinWidth = 120, IsCancel = true, Margin = new Thickness(5, 0, 5, 0) });
        panel.Children.Add(row);
        window.Content = panel;
        Apply(window, title);
        return window;
    }
}
