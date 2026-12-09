// Own feats for the whipcord and the toxic darts + an own Toxic Darts row. Included inside namespace bhgear02_host
// before bhkit57_whip_host_v003.inl (shares devices[4], tag_matches, learned, grenade01_toast). Dart rows were BH13M
// rows that need the RETAIL wrist launcher (itemtype 48, feat 208) and dart ammo items, so KJA's own launcher
// (kja_bhrocket, base 117) never showed darts. G5: feat.2da rows KJA_BH_WHIPCORD / KJA_BH_TOXIC_DARTS ([bhkit57_feats]
// whip= / dart=; 0 = off, legacy gate). They come with Wrist Ordnance (274): a player who owns 274 is granted both once
// (CSWSCreatureStats::AddFeat_006b8280, the level-up add: valid row check + uses record), so existing saves get them at
// load and they save like picked feats. Whipcord row: + its own feat. Toxic Darts row: launcher worn on the right
// forearm + its own feat; a magazine of mag=6 darts, refilled reload_ms=15000 after it runs dry; one dart per G
// (cooldown_ms=900) at the current hostile target within range_m=15; the dart = kja_form_native::run_feedback(target,
// script=kja_bhdart): 1d4, Fortitude DC 15 vs poison -> poisoned + 30% slow 6 s.
namespace g5 {
uint16_t whipFeat = 0, dartFeat = 0;
bool grantOn = false, dartOn = true;     // Learnable at level-up, no grant by default
bool whipAuto = false, dartAuto = false; // Rows found by label
unsigned resolveTries = 0;
uint64_t nextResolve = 0;
uint16_t mag = 6, left = 6;
uint32_t reloadMs = 15000, cooldownMs = 900;
float rangeM = 15.f;
char dartScript[17] = "kja_bhdart";
uint64_t nextFire = 0, reloadAt = 0, nextGrant = 0;
uint32_t grantedFor = 0;
unsigned lines = 0;
kja_droid_native::Clip clip{};
}

inline bool g5Owns(uintptr_t stats, uint16_t feat) {
    return !feat || (stats && kja_blaster_native::has(stats, feat));
}

void configureG5(const wchar_t* ini) {
    // Absent = find the row by label (g5Resolve); a number wins; 0 = off.
    const int w5 = int(GetPrivateProfileIntW(L"bhkit57_feats", L"whip", 0xFFFFFFFFu, ini));
    const int d5 = int(GetPrivateProfileIntW(L"bhkit57_feats", L"dart", 0xFFFFFFFFu, ini));
    g5::whipAuto = w5 < 0;
    g5::dartAuto = d5 < 0;
    g5::resolveTries = 0;
    g5::nextResolve = 0;
    g5::whipFeat = w5 < 0 ? 0 : uint16_t(std::clamp(w5, 0, 65534));
    g5::dartFeat = d5 < 0 ? 0 : uint16_t(std::clamp(d5, 0, 65534));
    g5::grantOn = GetPrivateProfileIntW(L"bhkit57_feats", L"grant_with_rocket", 0, ini) != 0;
    g5::dartOn = GetPrivateProfileIntW(L"bhkit57_darts", L"enabled", 1, ini) != 0;
    g5::mag = uint16_t(std::clamp(int(GetPrivateProfileIntW(L"bhkit57_darts", L"mag", 6, ini)), 1, 30));
    g5::left = g5::mag;
    g5::reloadMs =
        uint32_t(std::clamp(int(GetPrivateProfileIntW(L"bhkit57_darts", L"reload_ms", 15000, ini)), 2000, 120000));
    g5::cooldownMs =
        uint32_t(std::clamp(int(GetPrivateProfileIntW(L"bhkit57_darts", L"cooldown_ms", 900, ini)), 300, 10000));
    g5::rangeM = float(std::clamp(int(GetPrivateProfileIntW(L"bhkit57_darts", L"range_m", 15, ini)), 4, 25));
    wchar_t w[17]{};
    GetPrivateProfileStringW(L"bhkit57_darts", L"script", L"", w, 17, ini);
    if (w[0]) {
        char tmp[17]{};
        bool ok = true;
        for (int i = 0; i < 16 && w[i]; ++i) {
            const wchar_t c = w[i];
            if (!((c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'_')) {
                ok = false;
                break;
            }
            tmp[i] = char(c);
        }
        if (ok)
            for (int i = 0; i < 17; ++i) g5::dartScript[i] = tmp[i];
    }
    log("BHKIT57 G5 config whip_feat=%u dart_feat=%u by_label=%d/%d grant=%d darts=%d mag=%u reload_ms=%u script=%s",
        g5::whipFeat, g5::dartFeat, int(g5::whipAuto), int(g5::dartAuto), int(g5::grantOn), int(g5::dartOn), g5::mag,
        g5::reloadMs, g5::dartScript);
}

// The two rows by label, on the game thread (std::string inside: no __try here; table_read_raw has its own).
inline void g5Resolve() {
    if ((!g5::whipAuto && !g5::dartAuto) || g5::resolveTries >= 30) return;
    const uint64_t now = GetTickCount64();
    if (now < g5::nextResolve) return;
    g5::nextResolve = now + 2000;
    ++g5::resolveTries;
    const kja_race_native::Gate gate{GetCurrentThreadId(), true, true};
    int id = -1;
    if (g5::whipAuto && kja_race_native::label_id(gate, "feat", "KJA_BH_WHIPCORD", id) && id > 0 && id < 65535) {
        g5::whipFeat = uint16_t(id);
        g5::whipAuto = false;
    }
    id = -1;
    if (g5::dartAuto && kja_race_native::label_id(gate, "feat", "KJA_BH_TOXIC_DARTS", id) && id > 0 && id < 65535) {
        g5::dartFeat = uint16_t(id);
        g5::dartAuto = false;
    }
    if ((!g5::whipAuto && !g5::dartAuto) || g5::resolveTries >= 30)
        log("BHKIT57 G5 feats by label whip=%u dart=%u tries=%u%s", g5::whipFeat, g5::dartFeat, g5::resolveTries,
            (g5::whipAuto || g5::dartAuto) ? " (label missing: that feat stays off)" : "");
}

// Every frame (throttled 2 s): the player who owns Wrist Ordnance gets the two feats once.
void g5Frame(DWORD actor) {
    if (enabled && !fault) g5Resolve();
    __try {
        if (!enabled || fault || !g5::grantOn || (!g5::whipFeat && !g5::dartFeat) || !actor) return;
        const uint64_t now = GetTickCount64();
        if (now < g5::nextGrant && g5::grantedFor == actor) return;
        g5::nextGrant = now + 2000;
        const auto body = kja_item_native::resolve(kja_item_native::server(), actor);
        const auto stats = body ? kja_cb_native::field<uintptr_t>(body, 0x1198) : 0;
        if (!stats || !kja_blaster_native::has(stats, uint16_t(devices[4].feat))) {
            g5::grantedFor = actor;
            return;
        }
        int added = 0;
        for (const uint16_t f : {g5::whipFeat, g5::dartFeat}) {
            if (!f || kja_blaster_native::has(stats, f)) continue;
            reinterpret_cast<void(__thiscall*)(uintptr_t, short)>(0x6b8280)(stats, short(f));
            added += kja_blaster_native::has(stats, f) ? 1 : 0;
            if (g5::lines < 200) {
                ++g5::lines;
                log("BHKIT57 G5 grant actor=%08x feat=%u owned=%d (with Wrist Ordnance %u)", actor, f,
                    int(kja_blaster_native::has(stats, f)), devices[4].feat);
            }
        }
        g5::grantedFor = actor;
        (void)added;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

bool dart57Row(uintptr_t body, uint16_t& count) {
    __try {
        if (!g5::dartOn || !enabled || fault || !body) return false;
        const auto inv = kja_cb_native::field<uintptr_t>(body, 0x1150);
        const auto stats = kja_cb_native::field<uintptr_t>(body, 0x1198);
        const auto it = inv ? ordnance_host::worn(inv, 256) : 0;
        if (!(it && stats && kja_cb_native::field<uint32_t>(it, 0x0c) == devices[4].base &&
              tag_matches(4, kja_cb_native::field<const char*>(it, 0x28)) && learned(stats, 4, true) && g5::dartFeat &&
              kja_blaster_native::has(stats, g5::dartFeat)))
            return false;
        if (!g5::left && g5::reloadAt && GetTickCount64() >= g5::reloadAt) {
            g5::left = g5::mag;
            g5::reloadAt = 0;
        }
        count = g5::left;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void fireDart57(uintptr_t body) {
    __try {
        uint16_t count = 0;
        if (!dart57Row(body, count) || !kja_item_runtime::authorized(body)) {
            grenade01_toast("Toxic Darts unavailable", 1600);
            return;
        }
        const uint64_t now = GetTickCount64();
        if (!count) {
            grenade01_toast("Reloading darts", 1200);
            return;
        }
        if (now < g5::nextFire) return;
        const auto target = kja_target02::force_target();
        const auto enemy = kja_target02::resolve_hostile(kja_target02::client(), target);
        const auto victim = enemy ? kja_item_native::resolve(kja_item_native::server(), target) : 0;
        if (!victim || kja_cb_native::hp(victim) <= 0) {
            grenade01_toast("Aim at a hostile target", 1600);
            return;
        }
        const auto at = kja_item_native::field<kja_vec3>(victim, 0x94);
        const auto from = kja_item_native::field<kja_vec3>(body, 0x94);
        const float range = std::hypot(std::hypot(at.x - from.x, at.y - from.y), at.z - from.z);
        if (!(range <= g5::rangeM)) {
            grenade01_toast("Darts out of range", 1600);
            return;
        }
        const int ran = kja_form_native::run_feedback(target, g5::dartScript);
        g5::nextFire = now + g5::cooldownMs;
        if (ran) {
            --g5::left;
            if (!g5::left) g5::reloadAt = now + g5::reloadMs;
        }
        bool played = false;
        const auto c = kja_enemy_native::creature(ordnance_host::context.actor);
        const auto gob = c ? kja_enemy_native::gob_of(kja_enemy_native::client_creature(c)) : 0;
        { // Otherwise / refused = the old clip
            auto& rt62 = kja_enemy::runtime;
            const auto& ctx62 = ordnance_host::context;
            const uint32_t own62 = rt62.live() && rt62.in.action ? wristone62::launcher(body) : 0;
            const int cue62 =
                own62 ? kja_calo_host::playerOwnCue62(ctx62.actor, ctx62.area, ctx62.epoch, own62, 0u) : -1;
            played = cue62 == 0 || cue62 == 1;
            if (!played) played = gob && kja_droid_native::play(gob, "kja_bh_wlfire", 0, now, g5::clip);
        }
        if (g5::lines < 200) {
            ++g5::lines;
            log("BHKIT57 G5 dart target=%08x range=%.1f ran=%d left=%u script=%s clip=%d", target, double(range), ran,
                g5::left, g5::dartScript, int(played));
        }
        grenade01_toast(ran ? "Toxic dart" : "Toxic Darts unavailable", 900);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        grenade01_toast("Toxic Darts unavailable", 1200);
    }
}
