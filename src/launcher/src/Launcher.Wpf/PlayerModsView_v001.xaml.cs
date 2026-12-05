// SPDX-License-Identifier: GPL-2.0-or-later
using System.Diagnostics;
using System.Globalization;
using System.Windows;
using System.Windows.Controls;
using Kja.Reporter;
using KotorAcademy.Launcher.Core;
using Microsoft.Win32;

namespace KotorAcademy.Launcher;

public partial class PlayerModsView : UserControl
{
    private readonly MainWindow owner;
    private readonly ModsViewModel model;
    private ModRow? Selected => Entries.SelectedItem as ModRow;

    internal PlayerModsView(MainWindow owner, SetupModsClient setup)
    {
        this.owner = owner;
        model = new(setup);
        InitializeComponent();
        Feedback.Text = "Reading player mods…";
        RefreshSelection();
    }

    internal Task LoadAsync() => Run("list", "Reading player mods…", "");

    private Task Run(string verb, string progress, string finished, params string[] operands) =>
        Work(progress, () => model.RunAsync(verb, finished, operands), verb is not ("list" or "plan" or "scan"));

    private async Task Work(string progress, Func<Task> action, bool mutates)
    {
        string? selected = Selected?.Mod.Id;
        string? failure = await owner.RunModsWorker(progress, action, mutates, working =>
        {
            Controls.IsEnabled = !working;
            Download.IsEnabled = !working;
            if (working) Feedback.Text = progress;
        });
        Entries.ItemsSource = model.Rows;
        Entries.SelectedItem = model.Rows.FirstOrDefault(row => row.Mod.Id == selected) ?? model.Rows.FirstOrDefault();
        RefreshSelection();
        Sizes.Text = model.Summary;
        Feedback.Text = failure ?? (model.Status.Length > 0 ? model.Status :
            model.Rows.Count == 0 ? "No player mods added." : "");
        bool download = failure?.Contains(SetupModsClient.DownloadMessage, StringComparison.Ordinal) == true;
        Download.Visibility = download ? Visibility.Visible : Visibility.Collapsed;
        Controls.IsEnabled = !download;
        ForeignPanel.Visibility = model.Foreign.Count > 0 ? Visibility.Visible : Visibility.Collapsed;

        var notes = (model.Reply?.Blocked ?? []).Select(reason => "Blocked — " + reason)
            .Concat((model.Reply?.Conflicts ?? []).Select(reason => "Conflict — " + reason))
            .Concat(model.Foreign.Select(path => "Foreign file — " + path));
        var reasons = model.Rows.Where(row => !string.IsNullOrWhiteSpace(row.Mod.Reason))
            .Select(row => row.Mod.Name + " — " + row.Mod.Reason);
        Details.Text = string.Join(Environment.NewLine, notes.Concat(reasons));
        Details.Visibility = Details.Text.Length > 0 ? Visibility.Visible : Visibility.Collapsed;
    }

    private void SelectMod(object sender, SelectionChangedEventArgs e) => RefreshSelection();
    private void RefreshSelection()
    {
        // Initialization may raise selection events before all controls exist.
        if (OptionPanel is null) return;
        var row = Selected;
        RemoveButton.IsEnabled = ToggleButton.IsEnabled = row is not null;
        UpButton.IsEnabled = row?.Position > 1;
        DownButton.IsEnabled = row is not null && row.Position < model.Rows.Count;
        ToggleButton.Content = row?.Mod.Enabled == true ? "Disable" : "Enable";
        OptionPanel.Visibility = row?.Mod.Options.Count > 0 ? Visibility.Visible : Visibility.Collapsed;
        Options.ItemsSource = row?.Mod.Options;
        Options.SelectedItem = row?.Mod.Options.FirstOrDefault(option => option.Index == row.Mod.SelectedOption);
    }

    private async void Add(object sender, RoutedEventArgs e)
    {
        var picker = new OpenFileDialog { Title = "Add player mod", Filter = "Mod archives (*.zip;*.7z;*.rar)|*.zip;*.7z;*.rar", CheckFileExists = true };
        if (picker.ShowDialog(owner) == true)
            await Run("add", "Reading the mod archive…", "Archive added. Choose Apply to update the game files.", picker.FileName, "--campaign", owner.ModsCampaign);
    }

    private async void Remove(object sender, RoutedEventArgs e)
    {
        if (Selected is { } row)
            await Run("remove", "Removing the selected mod…", "Mod removed from the list. Choose Apply to update the game files.", row.Mod.Id);
    }
    private async void Toggle(object sender, RoutedEventArgs e)
    {
        if (Selected is { } row)
            await Run(row.Mod.Enabled ? "disable" : "enable", "Saving mod selection…",
                "Selection saved. Choose Apply to update the game files.", row.Mod.Id);
    }
    private async void MoveUp(object sender, RoutedEventArgs e)
    {
        if (Selected is { } row) await Work("Changing mod order…", () => model.MoveAsync(row, -1), true);
    }
    private async void MoveDown(object sender, RoutedEventArgs e)
    {
        if (Selected is { } row) await Work("Changing mod order…", () => model.MoveAsync(row, 1), true);
    }
    private async void SaveOption(object sender, RoutedEventArgs e)
    {
        if (Selected is { } row && Options.SelectedItem is ModOption option)
            await Run("option", "Saving install option…", "Option saved. Choose Apply to update the game files.",
                row.Mod.Id, option.Index.ToString(CultureInfo.InvariantCulture));
    }
    private async void Plan(object sender, RoutedEventArgs e) => await Run("plan", "Checking mod order and conflicts…", "Mod plan checked.");
    private async void Apply(object sender, RoutedEventArgs e) => await Run("apply", "Applying player mods…", "Player mods applied.");
    private async void Scan(object sender, RoutedEventArgs e) => await Run("scan", "Scanning the campaign folders…", "Scan finished.");
    private async void Aside(object sender, RoutedEventArgs e) => await Run("aside", "Moving foreign files aside…", "Foreign files moved aside.");
    private async void Adopt(object sender, RoutedEventArgs e)
    {
        string[] campaigns = model.Foreign.Select(path => path.Split('/')[0]).Distinct(StringComparer.OrdinalIgnoreCase).ToArray();
        if (campaigns.Length <= 1)
            await Run("adopt", "Adopting foreign files…", "Foreign files added as a player mod.");
        else
        {
            await Run("adopt", "Adopting files for the selected campaign…", "Files for the selected campaign added as a mod.",
                "--campaign", owner.ModsCampaign);
            if (model.Reply?.Ok == true) await ScanAgain();
        }
    }
    private Task ScanAgain() => Run("scan", "Checking remaining foreign files…", "Adoption complete. Scan refreshed.");

    private void OpenRelease(object sender, RoutedEventArgs e)
    {
        string url = $"https://github.com/{IssueUrl.Repository}/releases/latest";
        try { Process.Start(new ProcessStartInfo(url) { UseShellExecute = true })?.Dispose(); }
        catch (System.ComponentModel.Win32Exception) { Feedback.Text = SetupModsClient.DownloadMessage + ". " + url; }
    }
}
