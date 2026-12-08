//  SPDX-License-Identifier: GPL-2.0-or-later
using System.Globalization;

namespace KotorAcademy.Launcher.Core;

public sealed record ModRow(PlayerMod Mod, int Position)
{
    public string Label => $"{Position}. {Mod.Name}  ·  {Mod.Campaign}  ·  {Kind}  ·  {(Mod.Enabled ? "Enabled" : "Disabled")}  ·  {ModsViewModel.Size(Mod.ArchiveBytes)}";
    private string Kind => Mod.Kind switch { "tslpatcher" => "TSLPatcher", "loose" => "Loose files", _ => "Unknown package" };
}

public sealed class ModsViewModel(SetupModsClient setup)
{
    public IReadOnlyList<ModRow> Rows { get; private set; } = [];
    public ModsReply? Reply { get; private set; }
    public string Status { get; private set; } = "Reading player mods…";
    public string Summary => Reply is null ? "" :
        $"Mod archives: {Size(RegisteredArchiveBytes() ?? Reply.TotalBytes)}  ·  " +
        $"Free on install drive: {Size(Reply.FreeBytes)}" +
        (Reply.InstalledDelta is long delta ? $"  ·  Installed size change: {(delta < 0 ? "−" : "+")}{Size(Math.Abs((decimal)delta))}" : "");
    public IReadOnlyList<string> Foreign { get; private set; } = [];

    private decimal? RegisteredArchiveBytes() =>
        Rows.All(row => row.Mod.ArchiveBytes.HasValue)
            ? Rows.GroupBy(row => row.Mod.ArchiveSha ?? row.Mod.Id, StringComparer.OrdinalIgnoreCase)
                .Sum(group => (decimal)group.First().Mod.ArchiveBytes!.Value)
            : null;

    public async Task RunAsync(string verb, string finished, params string[] operands)
    {
        var result = await setup.RunAsync(verb, operands);
        var list = result;
        if (!result.HasModList && result.Ok && verb is ("add" or "remove" or "enable" or "disable" or "move" or "option" or "aside" or "adopt"))
            list = await setup.RunAsync("list");
        if (list.HasModList)
            Rows = list.Mods.Select((mod, position) => new ModRow(mod, position + 1)).ToArray();
        bool changedOrder = verb is "add" or "remove" or "enable" or "disable" or "move" or "option" or "adopt";
        Reply = result with
        {
            FreeBytes = result.FreeBytes ?? list.FreeBytes ?? Reply?.FreeBytes,
            TotalBytes = result.TotalBytes ?? list.TotalBytes ?? (changedOrder ? null : Reply?.TotalBytes),
            InstalledDelta = result.InstalledDelta ?? (changedOrder || verb is "apply" or "plan" ? null : Reply?.InstalledDelta)
        };
        if (result.Ok && verb is ("scan" or "aside" or "adopt")) Foreign = result.Foreign;
        Status = result.Ok && list.Ok ? finished : result.Error ?? list.Error ?? "Setup could not complete this action.";
    }

    public Task MoveAsync(ModRow row, int direction)
    {
        int target = row.Position + direction;
        if (target < 1 || target > Rows.Count) return Task.CompletedTask;
        return RunAsync("move", "Mod order saved. Choose Apply to update the game files.",
            row.Mod.Id, target.ToString(CultureInfo.InvariantCulture));
    }

    public static string Size(decimal? bytes)
    {
        if (bytes is null) return "unknown";
        decimal value = bytes.Value;
        string[] units = ["B", "KiB", "MiB", "GiB", "TiB"];
        int unit = 0;
        while (value >= 1024m && unit < units.Length - 1) { value /= 1024m; unit++; }
        return value.ToString(unit == 0 ? "N0" : "0.##", CultureInfo.CurrentCulture) + " " + units[unit];
    }
}

public sealed class ModsMaintenance(SetupModsClient setup)
{
    private async Task Require(string verb, string failure)
    {
        var result = await setup.RunAsync(verb);
        if (!result.Ok) throw new IOException(failure + " " + (result.Error ?? string.Join(" ", result.Blocked)));
    }

    public Task SuspendAsync() => Require("unapply-all", "Could not unapply player mods.");
    public Task RestoreAsync() => Require("reapply", "Could not reapply player mods. Open Mods to see what needs attention.");

    public async Task RunAsync(bool hasMods, Func<Task> maintain, Func<bool> safeToRestore,
        Action<string> progress)
    {
        if (!hasMods) { await maintain(); return; }
        progress("Unapplying player mods…");
        await SuspendAsync();
        try
        {
            await maintain();
        }
        catch (Exception error)
        {
            try
            {
                if (safeToRestore())
                {
                    progress("Restoring player mods…");
                    await RestoreAsync();
                }
            }
            catch (Exception restore)
            {
                throw new IOException(error.Message + Environment.NewLine + restore.Message, error);
            }
            throw;
        }
        if (!safeToRestore())
            throw new IOException("Player mods are unapplied while Setup finishes recovering the installation.");
        progress("Reapplying player mods…");
        await RestoreAsync();
    }
}
