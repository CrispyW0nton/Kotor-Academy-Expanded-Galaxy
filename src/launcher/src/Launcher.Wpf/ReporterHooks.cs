using System.Windows;
using Kja.Reporter;
using Kja.Reporter.Wpf;
namespace KotorAcademy.Launcher;
public partial class MainWindow
{
    private void CheckUpdates(object sender, RoutedEventArgs e)
    {
        if (busy) return;
        if (!review && DeltaEnabled)
        {
            try { OpenDeltaWindow(); }
            catch (Exception error) when (DeltaUiError(error)) { ShowMessage("Check for Updates", new PrivacyScrubber().Scrub(error.Message)); }
            return;
        }
        if (review) { ShowMessage("Check for Updates", UpdateWindow.PrivateMessage); return; }
        new UpdateWindow(new(options.Game, "", "", "", "", "", _ => throw new InvalidOperationException("Updates are not set up for this installation."), PrivateRepository: true)) { Owner = this }.ShowDialog();
    }
    private void BugReport(object sender, RoutedEventArgs e)
    {
        if (busy || review) return;
        try
        {
            // Force the supplied no-server workflow even if a stale install has relay settings.
            var host = ReporterHostOptions.ForGame(options.Game, new(selected.Id == "k1" ? "K1" : "K2"), forceBrowser: true);
            host = host with { Delivery = new ReporterSettings(DeliveryMode.Browser) };
            new ReporterWindow(host) { Owner = this }.ShowDialog();
        }
        catch (Exception error) when (Expected(error) || error is System.Text.Json.JsonException or FormatException)
        { ShowMessage("Bug Report", error.Message); }
    }
}
