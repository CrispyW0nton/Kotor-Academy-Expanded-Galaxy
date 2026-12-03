using System.Windows;
using KotorAcademy.Launcher.Core;

namespace KotorAcademy.Launcher;

public partial class App : Application
{
    private void ButtonHover(object sender, System.Windows.Input.MouseEventArgs e)
    { if (sender is DependencyObject element && Window.GetWindow(element) is MainWindow launcher) launcher.HoverSound(); }
    private LauncherInstance? single;
    protected override async void OnStartup(StartupEventArgs e)
    {
        base.OnStartup(e);
        ShutdownMode = ShutdownMode.OnExplicitShutdown;
        try
        {
            var profile = PortableProfile.Open();
            if (e.Args is ["--portable-readback", string receipt])
            {
                var observed = await profile.Probe(deep: true);
                using var output = new FileStream(LaunchPlan.Absolute(receipt), FileMode.CreateNew, FileAccess.Write);
                System.Text.Json.JsonSerializer.Serialize(output, observed);
                Shutdown();
                return;
            }
            var args = e.Args.Contains("--game") ? e.Args : e.Args.Concat(["--game", profile.Game]).ToArray();
            (args, string? preview) = PreviewEntry.ReadArguments(args);
            int rootIndex = Array.IndexOf(args, "--game");
            if (rootIndex < 0 || rootIndex + 1 >= args.Length ||
                !LaunchPlan.Absolute(args[rootIndex + 1]).Equals(profile.Game, StringComparison.OrdinalIgnoreCase))
                throw new IOException("This shortcut belongs to another Kotor Academy installation. Start the game from its own shortcut.");
            if (Kja.Reporter.Wpf.ReporterLauncher.TryOpenFromArgs(args, out var reporter))
            { MainWindow = reporter; ShutdownMode = ShutdownMode.OnMainWindowClose; reporter!.Show(); return; }
            var (playerArgs, draft) = SetupStartup.ReadArguments(args);
            var options = LauncherOptions.Parse(playerArgs, AppContext.BaseDirectory);
            if (options.Mode != "player" || options.Swtor != null)
                throw new ArgumentException("Setup owns the player profile and external game selection.");
            single = new LauncherInstance(options.Game);
            if (!single.IsOwner) { Kja.Reporter.Wpf.Brand.Message(null, "Kotor Academy", "The launcher is already open for this installation."); Shutdown(); return; }
            if (
#if LAUNCHSETUP48_FIXTURE
                !SetupFixtureHooks.Active &&
#endif
                SessionHandoff.ActiveSessionMessage(options.Game) is { } active)
            {
                Kja.Reporter.Wpf.Brand.Message(null, "Kotor Academy", active);
                Shutdown();
                return;
            }
            var initial = await profile.Probe(deep: false);
            options = options with { Swtor = initial.swtor, Ja = initial.jka };
            string? setupStatus = preview is null ? await SetupStartup.Check(options, draft) : null;
#if LAUNCHSETUP48_FIXTURE
            if (SetupFixtureHooks.Record(setupStatus)) { Shutdown(); return; }
#endif
            var latest = await profile.Probe(deep: false);
            options = options with { Swtor = latest.swtor, Ja = latest.jka };
            var launcher = new MainWindow(options, false, latest.Campaigns(profile.Game)) { PrivatePreviewDirectory = preview };
            if (setupStatus is not null) launcher.StatusText.Text = setupStatus;
            MainWindow = launcher;
            ShutdownMode = ShutdownMode.OnMainWindowClose;
            launcher.Show();
        }
        catch (Exception error) when (error is ArgumentException or IOException or UnauthorizedAccessException or System.ComponentModel.Win32Exception or System.Text.Json.JsonException)
        {
            if (e.Args.Length == 2 && e.Args[0] == "--portable-readback")
            {
                using var failure = new FileStream(LaunchPlan.Absolute(e.Args[1]), FileMode.CreateNew, FileAccess.Write);
                System.Text.Json.JsonSerializer.Serialize(failure, new { status = "REFUSED", reason = error.Message });
            }
            else Kja.Reporter.Wpf.Brand.Message(null, "Kotor Academy could not start", error.Message);
            Shutdown(1);
        }
    }
    protected override void OnExit(ExitEventArgs e)
    {
        single?.Dispose(); base.OnExit(e);
    }
}
