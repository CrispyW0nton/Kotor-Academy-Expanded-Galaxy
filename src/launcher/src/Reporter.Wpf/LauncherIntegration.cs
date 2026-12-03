using System.Diagnostics;
using System.Windows;
using Kja.Reporter;

namespace Kja.Reporter.Wpf;
public static class LauncherIntegration
{
    public static void OpenReport(Window owner, string game, string campaign)
    {
        var window = new ReporterWindow(ReporterHostOptions.ForGame(game, new(campaign)));
        window.Owner = owner; window.ShowDialog();
    }
    public static void OpenUpdates(Window owner, string game, string? swtor)
    {
        string local = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "KotorAcademy", "Reporter");
        var window = new UpdateWindow(new(game, InstalledManifest.Resolve(game), Path.Combine(local, "UpdateCache"),
            Path.Combine(local, "Updates"), "", swtor ?? "", plan => {
                _ = Process.Start(plan.StartInfo()) ?? throw new IOException("Installer could not be started.");
                // Let the click finish and release the modal window's busy guard before shutdown.
                Application.Current.Dispatcher.BeginInvoke(new Action(() => Application.Current.Shutdown()));
            }));
        window.Owner = owner; window.ShowDialog();
    }
}
