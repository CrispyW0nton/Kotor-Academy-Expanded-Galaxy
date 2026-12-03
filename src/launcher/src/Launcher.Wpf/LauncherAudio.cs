using System.Media;

namespace KotorAcademy.Launcher;

internal sealed class LauncherAudio : IDisposable
{
    private readonly Stream hoverStream = Assets.Open("Thor110/hover.WAV"), clickStream = Assets.Open("Thor110/click.wav");
    private readonly SoundPlayer hover, click;
    public LauncherAudio() { hover = new(hoverStream); click = new(clickStream); }
    public void Hover() => Play(hover);
    public void Click() => Play(click);
    private static void Play(SoundPlayer sound)
    {
        try { sound.Play(); }
        catch (Exception e) when (e is IOException or InvalidOperationException or TimeoutException) { }
    }
    public void Stop() { hover.Stop(); click.Stop(); }
    public void Dispose() { Stop(); hover.Dispose(); click.Dispose(); hoverStream.Dispose(); clickStream.Dispose(); }
}
