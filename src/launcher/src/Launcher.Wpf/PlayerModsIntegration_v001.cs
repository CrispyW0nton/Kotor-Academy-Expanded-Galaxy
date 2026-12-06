// SPDX-License-Identifier: GPL-2.0-or-later
using System.Diagnostics;
using System.Reflection;
using System.Text.Json;
using System.Windows;
using Kja.Reporter;
using KotorAcademy.Launcher.Core;

namespace KotorAcademy.Launcher;

public partial class MainWindow
{
    private SetupModsClient? modsSetup;
    private string? modsMarkerWarning;
    private Task? storageMaintenance;
    private SetupModsClient ModsSetup => modsSetup ??= new(Path.GetDirectoryName(LaunchPlan.Absolute(options.Game))
        ?? throw new IOException("The paired install folder is missing."), null, ResolveModsSetup);
    // v025m: the verified Setup of the installed release, resolved once per launcher start (Retry forgets it)
    private readonly object modsHelperLock = new();
    private Task<VerifiedSetup?>? modsHelper;
    internal bool ModsSetupReady { get { lock (modsHelperLock) return modsHelper is { IsCompletedSuccessfully: true, Result: not null }; } }
    internal void ForgetModsSetup() { lock (modsHelperLock) modsHelper = null; }
    private Task<VerifiedSetup?> ResolveModsSetup()
    {
        string game = options.Game;
        lock (modsHelperLock)
        {
            if (modsHelper is null || modsHelper.IsFaulted || modsHelper.IsCanceled || modsHelper is { IsCompletedSuccessfully: true, Result: null })
                modsHelper = Task.Run(() => ModsSetupSource.Resolve(game));
            return modsHelper;
        }
    }
    private ModsMaintenance ModMaintenance => new(ModsSetup);
    internal string ModsCampaign => selected.Id;

    private async Task MarkModsAware()
    {
        string version = typeof(MainWindow).Assembly.GetCustomAttribute<AssemblyInformationalVersionAttribute>()?.InformationalVersion
            ?? typeof(MainWindow).Assembly.GetName().Version?.ToString() ?? "0.0.0";
        try { await PlayerModState.WriteMarkerAsync(options.Game, version); }
        catch (Exception error) when (Expected(error))
        {
            modsMarkerWarning = "The launcher could not register player mod support. " + error.Message;
            StatusText.Text = modsMarkerWarning;
        }
    }

    private async void OpenMods(object sender, RoutedEventArgs e)
    {
        if (busy) return;
        if (review) { ShowMessage("Mods", "Player mod controls are unavailable in review mode."); return; }
        ShowPage("Mods");
        if (modsMarkerWarning is not null) PageContent.Children.Add(Paragraph(modsMarkerWarning));
        var view = new PlayerModsView(this, ModsSetup);
        PageContent.Children.Add(view);
        await view.LoadAsync();
    }

    internal async Task<string?> RunModsWorker(string progress, Func<Task> action, bool mutates, Action<bool> setWorking)
    {
        if (busy || review) return "Another launcher operation is active.";
        SetModsBusy(true);
        SetCloseMessage("Wait for Setup to finish before closing the launcher.");
        setWorking(true);
        try
        {
            if (mutates)
            {
                await StopStorageForMods();
                if (SessionHandoff.ActiveSessionMessage(options.Game) is { } active) throw new IOException(active);
                if (!NativeUpdateIdle()) throw new IOException("Finish recovering the interrupted update before changing mods.");
            }
            StatusText.Text = progress;
            await action();
            return null;
        }
        catch (Exception error) when (ModsError(error)) { return new PrivacyScrubber().Scrub(error.Message); }
        finally
        {
            setWorking(false);
            SetCloseMessage("");
            SetModsBusy(false);
            if (StatusText.Text == progress) StatusText.Text = "";   // v025m: the status line ends with the action
        }
    }

    private void SetModsBusy(bool value)
    {
        busy = value;
        BackButton.IsEnabled = PlayButton.IsEnabled = VerifyButton.IsEnabled = !value;
    }

    private Task<bool> HasPlayerMods() => Task.Run(() => PlayerModState.HasMods(ModsSetup.InstallRoot));
    // Use the currently committed install and the Setup-owned transaction marker.
    private bool NativeUpdateIdle()
    {
        string marker = LocalFiles.Under(options.Game, ".kja/update.json");
        return !File.Exists(marker) && !Directory.Exists(marker);
    }

    private async Task StopStorageForMods()
    {
        storageCancel?.Cancel();
        if (storageMaintenance is not null) await storageMaintenance;
    }

    private async Task<bool> UseStorageMaintenance()
    {
        try { return !await HasPlayerMods(); }
        catch (Exception error) when (ModsError(error)) { StatusText.Text = error.Message; return false; }
    }

    private async Task RunModAwareMaintenance(bool hasMods, Func<Task> operation, Func<bool> canRestore)
    {
        if (hasMods) await StopStorageForMods();
        await ModMaintenance.RunAsync(hasMods, operation, canRestore, ModsProgress);
    }

    private void ModsProgress(string message)
    {
        StatusText.Text = message;
        SetCloseMessage(message);
    }

    private async Task RepairWithPlayerMods()
    {
        string executable = ModsSetup.FindSetup() ?? throw new IOException(SetupModsClient.DownloadMessage + ".");
        if (!NativeUpdateIdle() || PendingPlayerModTrial() is not null)
            throw new IOException("Finish the update and its first KOTOR II launch before repairing the installation.");
        if (SessionHandoff.ActiveSessionMessage(options.Game) is { } active) throw new IOException(active);
        await RunModAwareMaintenance(true, async () =>
        {
            ShowMessage("Repair in Setup", "Choose Install / Repair in Setup for this folder. Close Setup when finished." +
                Environment.NewLine + Environment.NewLine + ModsSetup.InstallRoot);
            SetCloseMessage("Wait for Setup to finish before closing the launcher.");
            var start = new ProcessStartInfo(executable) { WorkingDirectory = ModsSetup.InstallRoot, UseShellExecute = false };
            start.Environment["KJA_INSTALL_ROOT"] = ModsSetup.InstallRoot;
            using var process = Process.Start(start) ?? throw new IOException("Setup could not start.");
            await process.WaitForExitAsync();
            if (process.ExitCode != 0) throw new IOException($"Setup exited with code {process.ExitCode}.");
        }, NativeUpdateIdle);
    }

    private InstalledRelease? PendingPlayerModTrial()
    {
        var release = InstalledRelease.Read(options.Game);
        if (!release.DeltaTrial) return null;
        string path = LocalFiles.Under(options.Game, $".kja/transactions/{release.TransactionId}/first-launch-v2.json");
        if (!File.Exists(path)) return release;
        using var receipt = JsonDocument.Parse(LocalFiles.ReadBounded(path, 8192));
        return receipt.RootElement.TryGetProperty("phase", out var phase) && phase.GetString() == "accepted" &&
            receipt.RootElement.TryGetProperty("index", out var index) && index.GetString() == release.IndexSha256
            ? null : release;
    }

    private async Task FinishPlayerModTrial(InstalledRelease trial, BackendResult result)
    {
        if (!NativeUpdateIdle()) throw new IOException("Setup must finish update recovery before restoring player mods.");
        var current = InstalledRelease.Read(options.Game);
        bool accepted = result.ExitCode == 0 && current.IndexSha256 == trial.IndexSha256 && PendingPlayerModTrial() is null;
        bool rolledBack = result.ExitCode == 24 && current.IndexSha256 != trial.IndexSha256 && PendingPlayerModTrial() is null;
        if (accepted || rolledBack)
        {
            ModsProgress("Reapplying player mods…");
            await ModMaintenance.RestoreAsync();
        }
        else throw new IOException((string.IsNullOrWhiteSpace(result.Output) ? "The first launch is still pending." : result.Output) +
            Environment.NewLine + "Player mods stay unapplied until Setup accepts or rolls back the trial.");
    }

    private static bool ModsError(Exception error) =>
        Expected(error) || error is JsonException or KeyNotFoundException or FormatException or OverflowException;
}
