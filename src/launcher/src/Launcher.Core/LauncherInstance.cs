namespace KotorAcademy.Launcher.Core;

public sealed class LauncherInstance : IDisposable
{
    private readonly Mutex mutex;
    public bool IsOwner { get; }
    public LauncherInstance(string game)
    {
        mutex = new Mutex(false, "Local\\KotorAcademyLauncher-" + InstallationLease.Identity(game));
        try { IsOwner = mutex.WaitOne(0); }
        catch (AbandonedMutexException) { IsOwner = true; }
        catch { mutex.Dispose(); throw; }
    }
    public void Dispose() { if (IsOwner) mutex.ReleaseMutex(); mutex.Dispose(); }
}
