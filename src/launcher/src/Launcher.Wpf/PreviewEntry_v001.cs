using KotorAcademy.Launcher.Core;

namespace KotorAcademy.Launcher;

internal static class PreviewEntry
{
    internal static (string[] Args, string? Policy) ReadArguments(string[] args)
    {
        int marker = Array.IndexOf(args, "--private-preview");
        if (marker < 0) return (args, null);
        if (marker + 1 >= args.Length || !Path.IsPathFullyQualified(args[marker + 1]) ||
            Array.LastIndexOf(args, "--private-preview") != marker || args.Contains("--setup-draft"))
            throw new ArgumentException("Use --private-preview with the approved policy folder and no other tester route.");
        return (args.Take(marker).Concat(args.Skip(marker + 2)).ToArray(), LaunchPlan.Absolute(args[marker + 1]));
    }
}
