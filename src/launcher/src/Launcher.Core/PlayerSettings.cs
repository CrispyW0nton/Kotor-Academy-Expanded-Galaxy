using System.Globalization;

namespace KotorAcademy.Launcher.Core;

public sealed record PlayerSettings(int Width, int Height, bool Fullscreen, bool LiveCombat,
    bool ActionHud, bool InteractionPrompts, int FirstPersonFov)
{
    public static PlayerSettings Read(IniDocument game, IniDocument bridge) => new(
        game.Integer("Graphics Options", "Width", game.Integer("Display Options", "Width", 1920, 640, 7680), 640, 7680),
        game.Integer("Graphics Options", "Height", game.Integer("Display Options", "Height", 1080, 480, 4320), 480, 4320),
        game.Boolean("Graphics Options", "Fullscreen", true),
        game.Boolean("Kotor Academy", "LiveCombat", true),
        bridge.Boolean("kja", "action_hud", true),
        bridge.Boolean("kja", "interact_prompt", true),
        bridge.Integer("kja", "first_person_hfov", 90, 60, 120));

    public void Apply(IniDocument game, IniDocument bridge)
    {
        if (Width < 640 || Width > 7680 || Height < 480 || Height > 4320 || FirstPersonFov < 60 || FirstPersonFov > 120)
            throw new ArgumentOutOfRangeException(nameof(Width), "Resolution or field of view is out of range.");
        static string Flag(bool value) => value ? "1" : "0";
        game.Set("Graphics Options", "Width", Width.ToString(CultureInfo.InvariantCulture));
        game.Set("Graphics Options", "Height", Height.ToString(CultureInfo.InvariantCulture));
        game.Set("Display Options", "Width", Width.ToString(CultureInfo.InvariantCulture));
        game.Set("Display Options", "Height", Height.ToString(CultureInfo.InvariantCulture));
        game.Set("Graphics Options", "Fullscreen", Flag(Fullscreen));
        game.Set("Display Options", "Fullscreen", Flag(Fullscreen));
        game.Set("Graphics Options", "AllowWindowedMode", Flag(!Fullscreen));
        game.Set("Kotor Academy", "LiveCombat", Flag(LiveCombat));
        bridge.Set("kja", "action_hud", Flag(ActionHud));
        bridge.Set("kja", "interact_prompt", Flag(InteractionPrompts));
        bridge.Set("kja", "first_person_hfov", FirstPersonFov.ToString(CultureInfo.InvariantCulture));
    }
}
