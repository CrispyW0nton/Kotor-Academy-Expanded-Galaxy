// Included by the existing blaster presentation owner after its particle helpers.
using FeelSurface = kja_blastfeel02::Surface;
struct FeelStyle {
    const char* name;
    const char* sound;
    bp::Rgb color;
    double radius;
    unsigned sparks, tails, plumes;
};
inline constexpr FeelStyle feel_styles[] = {
    {"flesh", "kb2_flesh", {1.f, .34f, .12f}, .18, 5, 2, 1},
    {"armour", "kb2_armour", {1.f, .70f, .29f}, .27, 11, 5, 1},
    {"droid", "kb2_droid", {.44f, .72f, 1.f}, .26, 12, 7, 1},
    {"shield", "kb2_shield", {.19f, 1.f, .91f}, .36, 6, 0, 0},
    {"saber", "kb2_saber", {1.f, .87f, .48f}, .28, 11, 4, 0},
    {"stone", "kb2_stone", {.86f, .63f, .38f}, .21, 6, 3, 3},
    {"metal", "kb2_metal", {1.f, .62f, .20f}, .22, 11, 6, 1},
    {"dirt", "kb2_dirt", {.74f, .52f, .32f}, .23, 3, 0, 5},
    {"critical", "kb2_crit", {1.f, .69f, .24f}, .34, 15, 6, 1},
    {"kill", "kb2_kill", {1.f, .40f, .12f}, .41, 13, 8, 3},
};

inline void feel_contact(bp::V3 point, bp::V3 normal, bp::Bolt bolt, FeelSurface surface, int result, int damage,
                         uint32_t owner, uint32_t target, uint32_t projectile, uint32_t seed,
                         kja_blastfeel02::Mode mode, bool killed, bool allow_marker) {
    if (!cfg.impacts || !cfg.impact_pct || !bp::finite(point)) return;
    const auto visible = kja_blastfeel02::contact_surface(surface, result, damage, killed);
    // Keep a mechanical response on a critical or lethal body verdict.
    const auto& style = feel_styles[unsigned(surface == FeelSurface::Droid ? surface : visible)];
    const auto setting = kja_blastfeel02::tuning(mode);
    const double scale = cfg.impact_pct / 100. * setting.size;
    const bool shield = surface == FeelSurface::Shield;
    const bool dust = surface == FeelSurface::Dirt;
    if (kja_blaster13n_hook::b63_contact) { // Hit model on bodies / droids, cooling hole on stone / metal
        const unsigned b63 = surface == FeelSurface::Flesh || surface == FeelSurface::Armor   ? 1u
                             : surface == FeelSurface::Droid                                  ? 2u
                             : surface == FeelSurface::Stone || surface == FeelSurface::Metal ? 3u
                                                                                              : 0u;
        if (b63)
            kja_blaster13n_hook::b63_contact(kja_vec3{float(point.x), float(point.y), float(point.z)},
                                             kja_vec3{float(normal.x), float(normal.y), float(normal.z)}, b63);
    }
    const bool world = surface == FeelSurface::Stone || surface == FeelSurface::Metal || dust;
    const double life = (shield ? .24 : visible == FeelSurface::Kill ? .29 : .18) * (setting.impact_seconds / .30);
    const uint32_t marker_result = visible == FeelSurface::Kill ? 3u : visible == FeelSurface::Critical ? 2u : 1u;

    flash(point, bolt, style.radius * scale * (dust ? .60 : 1.), life * .42, seed);
    sparks(point, normal, bolt, seed, scale, style.sparks, style.tails);
    if (style.plumes) smoke(point, normal, style.plumes, seed, scale, dust ? .29 : .17);
    if (Fx* linger = spawn()) {
        linger->kind = K_SPRITE;
        linger->tex = ba::T_WHITE_GLOW;
        linger->variant = V_SHAPE;
        linger->p = point;
        linger->life = life;
        linger->s0 = (shield ? .16 : style.radius * .55) * scale;
        linger->s1 = (shield ? .45 : style.radius * .25) * scale;
        linger->a0 = shield ? .58 : .43;
        linger->c = style.color;
    }
    if (world && !dust) scorch(point, normal, seed, scale);
    const bool marker = allow_marker && !world && !shield && damage > 0 && owner == combat_stream.state.player_id;
    if (marker) {
        const bool cue = sim >= feel_confirm_at;
        feel_mark(marker_result);
        if (cue && feel_audio_pct) {
            feel_confirm_at = sim + .066;
            kja_vfx_native::sound_gain("kb2_confirm", k3(point), 13, float(feel_audio_pct) * .0045f);
        }
    }
    bool sound = false;
    if (feel_audio_pct)
        sound = kja_vfx_native::sound_gain(style.sound, k3(point), 14, float(feel_audio_pct) * .0065f);
    else {
        const char* legacy = surface == FeelSurface::Flesh   ? "kbf_flesh"
                             : surface == FeelSurface::Armor ? "kbf_armor"
                             : surface == FeelSurface::Droid ? "kbf_droid"
                             : shield                        ? "kbf_shield"
                             : world                         ? "kbf_wall"
                                                             : nullptr;
        sound = legacy && kja_vfx_native::sound(legacy, k3(point), 14);
    }
    if (trace_budget < 512) {
        ++trace_budget;
        log("BLASTFEEL02 impact projectile=%u target=%08x surface=%s result=%d damage=%d killed=%d marker=%d sound=%d actor=%08x",
            projectile, target, style.name, result, damage, int(killed), int(marker), int(sound), owner);
    }
}
