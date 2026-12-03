using System.Windows;

namespace KotorAcademy.Launcher;

internal static class Assets
{
    public static Stream Open(string path) => Application.GetResourceStream(
        new Uri("pack://application:,,,/KotorAcademyExpandedGalaxy;component/Assets/" + path, UriKind.Absolute))?.Stream
        ?? throw new InvalidDataException("Missing launcher asset: " + path);
}
