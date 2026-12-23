using System.Diagnostics;
using System.Security.Cryptography;
using KPatchCore.Launcher;
using KPatchCore.Models;
var root = AppContext.BaseDirectory;
var exe = Path.Combine(root, "swkotor2.exe");
try {
    if (args.Contains("--self-test")) { Console.WriteLine("Basilisk launcher ready; game was not launched."); return 0; }
    if (!File.Exists(exe)) throw new Exception("Place BasiliskLauncher.exe in the installed KOTOR II game folder.");
    var sha = Convert.ToHexString(SHA256.HashData(File.ReadAllBytes(exe)));
    if (sha != "6A522E71631DCEE93467BD2010F3B23D9145326E1E2E89305F13AB104DBBFFEF" && sha != "306F3CF9C45B8D9A086AFE10964A3512FC202477D7F8398511B297550990AE51") throw new Exception("This executable is not qualified for the Basilisk runtime. Re-run installer compatibility check.");
    if (Process.GetProcessesByName("swkotor2").Length > 0) throw new Exception("KOTOR II is already running. Close it before launching with Basilisk runtime.");
    Directory.SetCurrentDirectory(root);
    var result = ProcessInjector.LaunchWithInjection(exe, Path.Combine(root, "KotorPatcher.dll"), null, Distribution.Steam);
    if (!result.Success) throw new Exception(result.Error);
    Console.WriteLine("Basilisk runtime loaded. You may close this launcher.");
    return 0;
} catch(Exception e) {
    Console.WriteLine("Basilisk launch stopped: " + e.Message);
    File.WriteAllText(Path.Combine(root,"Basilisk-launch-error.txt"),e.ToString());
    Console.WriteLine("Press Enter to close.");Console.ReadLine();return 1;
}
