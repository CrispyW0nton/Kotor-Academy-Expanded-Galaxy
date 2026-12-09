//  BHKIT57 G2 (apply_g2_v002): the whipcord, host side. Included inside namespace bhgear02_host, before
//  ordnance243_native_wrist_v001.inl, so it shares the launcher gate (devices[4], tag, feat) and grenade01_toast.
//  Row: Alt+G wheel "Whipcord" while the wrist launcher is worn and learned. Fire: G tap / G hold-release on that row
//  (ordnance243_runtime -> fireWhip57). Target: the current hostile target (kja_target02), alive, within range_m.
//   JKA (rt.in.action): kja_calo_host::grappleImpact361 = the grapnel's bind (stun 3 s with its save, DC 15; bosses,
//     scenes and held creatures refused), then a pull request to the JA peer (WhipRecord, needs the peer hook).
//   Classic: kja_form_native::run_feedback(target, classic_script) = kja_bhwhip (Fortitude DC 15: stunned 1 round,
//     yanked toward the party leader from 5 m or more) or kja_bhwhips (bind only).
//  Both: the cord (the grapnel's cable beam) from the left wrist to the target's chest, and kja_bh_wlfire on the body.
//   successful stun and show the cord around the  like in star wars bounth hunter". On a successful bind (JKA: the grapnel
//   bind landed; Classic: the target's applied-status byte is set after the script, i.e. the save failed) the TARGET plays
//   the SWBH snared-victim clips (sn1bound row on S_Male02 / s_female02: kja_bh_bound -> kja_bh_boundlp loop ->
//   kja_bh_boundfree at stun end, kja_bh_bounddie if it dies bound) and wears OUR OWN cord model (kja_bh_cord_m / _f, child
//   of torsoupr_g, identity mount, picked by gender; other bodies get the human fit and a log line naming the body).
//   The cord leaves 400 ms into the break-free; on death it stays 6 s. Bodies without the clips (droids, beasts) keep only
//   the cord; bodies without torsoupr_g keep only the clip. Credit: "Jetpack and gadget animations from Star Wars: Bounty
//   Hunter (LucasArts / Aspyr), used and adapted for KJA". Ini [bhkit57_whip]: tie=1, tie_ms=3000, tie_cord=1.
// The cord fit per body. Every Wookiee body chains to S_Female02 (N_WookieM, P_Hanharr.
//   kja_w2m_* direct; N_WookieF, kja_w2f_* via S_Female03; p_zaalbar, L_Wookie(F) via N_WookieM / N_WookieF), so it plays the
// bound clips; it wears kja_bh_cord_wm / kja_bh_cord_wf (picked by body, not by gender).

namespace whip57 {
bhkit57_whip::Config cfg{};
bhkit57_whip::Cord cord{};
kja_droid_native::Clip clip{};
char classicScript[17] = "kja_bhwhip";
char fireSound[17] = "kja_bhwhipf", wrapSound[17] = "kja_bhwhipw"; // SWBH Snare fire / wrap sounds (Override scripts)
bool soundOn = true;
uint64_t nextFire = 0;
uint32_t serial = 0;
unsigned lines = 0;

inline void readScript(const wchar_t* ini, const wchar_t* key, char (&out)[17]) {
    wchar_t w[17]{};
    GetPrivateProfileStringW(L"bhkit57_whip", key, L"", w, 17, ini);
    if (!w[0]) return;
    char tmp[17]{};
    for (int i = 0; i < 16 && w[i]; ++i) {
        const wchar_t c = w[i];
        if (!((c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'_')) return; // resref, else keep default
        tmp[i] = char(c);
    }
    for (int i = 0; i < 17; ++i) out[i] = tmp[i];
}


bool tieOn = true, tieCordOn = true;
uint32_t tieMs = 3000;
enum class TiePhase : uint8_t { none = 0, snap, loop, release, dead };
struct Tie {
    TiePhase phase = TiePhase::none;
    uint32_t id = 0, area = 0, epoch = 0, revision = 0;
    bool jka = false, cordOn = false;
    uint64_t start = 0, until = 0, phaseEnd = 0, cordOff = 0, nextAssert = 0;
    unsigned reasserts = 0;
    char cordModel[17]{};
    kja_droid_native::Clip clip{};
};
Tie tie{};
uint32_t tieRevision = 0;
kja_holster01_native::IO tieIO{};
kja_holster01::Registry<kja_holster01_native::IO> tieCord{tieIO};

inline uintptr_t tieGob(uint32_t id) {
    const auto c = kja_enemy_native::creature(id);
    return c ? kja_enemy_native::gob_of(kja_enemy_native::client_creature(c)) : 0;
}
inline bool hasNoCase(const char* s, const char* k) {
    for (; *s; ++s) { size_t i = 0; while (k[i] && s[i] && (s[i] | 0x20) == (k[i] | 0x20)) ++i; if (!k[i]) return true; }
    return false;
}
inline bool wookieeBody(const char* m) {
    return hasNoCase(m, "wookie") || !_strnicmp(m, "kja_w2", 6) || !_stricmp(m, "p_hanharr") || !_stricmp(m, "p_zaalbar");
}
inline bool wookieeFemale(const char* m) { return hasNoCase(m, "wookief") || !_strnicmp(m, "kja_w2f", 7); }
inline const char* phaseName(TiePhase p) {
    switch (p) { case TiePhase::snap: return "snap"; case TiePhase::loop: return "loop"; case TiePhase::release: return "release";
                 case TiePhase::dead: return "dead"; default: return "none"; }
}
} // namespace whip57

void configureWhip57(const wchar_t* ini) {
    whip57::cfg.enabled = GetPrivateProfileIntW(L"bhkit57_whip", L"enabled", 1, ini) != 0;
    whip57::cfg.clip = GetPrivateProfileIntW(L"bhkit57_whip", L"clip", 1, ini) != 0;
    whip57::cfg.pull = GetPrivateProfileIntW(L"bhkit57_whip", L"jka_pull", 1, ini) != 0;
    whip57::cfg.rangeM = float(std::clamp(int(GetPrivateProfileIntW(L"bhkit57_whip", L"range_m", 12, ini)), 4, 20));
    whip57::cfg.cooldownMs = uint32_t(std::clamp(int(GetPrivateProfileIntW(L"bhkit57_whip", L"cooldown_ms", 8000, ini)), 1000, 60000));
    whip57::readScript(ini, L"classic_script", whip57::classicScript);
    whip57::soundOn = GetPrivateProfileIntW(L"bhkit57_whip", L"sound", 1, ini) != 0;
    whip57::readScript(ini, L"fire_sound_script", whip57::fireSound);
    whip57::readScript(ini, L"wrap_sound_script", whip57::wrapSound);
    whip57::tieOn = GetPrivateProfileIntW(L"bhkit57_whip", L"tie", 1, ini) != 0;
    whip57::tieCordOn = GetPrivateProfileIntW(L"bhkit57_whip", L"tie_cord", 1, ini) != 0;
    whip57::tieMs = uint32_t(std::clamp(int(GetPrivateProfileIntW(L"bhkit57_whip", L"tie_ms", 3000, ini)), 1000, 6000));
    if (whip57::cfg.enabled && whip57::cfg.pull) bhkit57_whip::channel().open(true);
}

// Drop the tie. Native=true stops our clip run and disposes the cord through the current body (both only when the
// gob still lists them); native=false forgets the records without a native call (area change, load, lost gob).
void whip57TieEnd(const char* reason, bool native) {
    auto& t = whip57::tie;
    if (t.phase == whip57::TiePhase::none) return;
    __try {
        const auto gob = native ? whip57::tieGob(t.id) : 0;
        if (gob) {
            kja_droid_native::stop(gob, t.clip);
            whip57::tieCord.release_all(gob);
        } else {
            whip57::tieCord.forget_all();
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { whip57::tieCord.forget_all(); }
    if (whip57::lines < 200) {
        ++whip57::lines;
        log("BHKIT57 tie end target=%08x reason=%s phase=%s held_ms=%u reasserts=%u cord_faulted=%d",
            t.id, reason, whip57::phaseName(t.phase), unsigned(GetTickCount64() - t.start), t.reasserts, int(whip57::tieCord.faulted));
    }
    t = whip57::Tie{};
}

// The target was bound (JKA bind / Classic failed save): tied-up clip + our cord on torsoupr_g.
void whip57TieStart(uint32_t target, uintptr_t victim, bool jka, uint64_t now) {
    if (!whip57::tieOn || !target) return;
    if (whip57::tie.phase != whip57::TiePhase::none) whip57TieEnd("replaced", true);
    const auto& ctx = ordnance_host::context;
    auto& t = whip57::tie;
    bool played = false;
    int cordResult = -1;
    char model[33] = "?";
    uint8_t gender = 0;
    bool wook = false, wf = false;
    __try {
        const auto gob = whip57::tieGob(target);
        if (!gob) return;
        kja_holster01_native::model_name(gob, model);
        t.id = target; t.area = ctx.area; t.epoch = ctx.epoch; t.jka = jka; t.start = now; t.until = now + whip57::tieMs;
        played = kja_droid_native::play(gob, "kja_bh_bound", 0, now, t.clip);
        if (whip57::soundOn) kja_form_native::run_feedback(target, whip57::wrapSound); // The SWBH wrap at the bound target
        t.phase = whip57::TiePhase::snap;
        t.phaseEnd = played ? t.clip.until : now;
        const auto stats = victim ? kja_cb_native::field<uintptr_t>(victim, 0x1198) : 0;
        gender = stats ? kja_cb_native::field<uint8_t>(stats, 0x64) : 0;
        wook = whip57::wookieeBody(model); wf = wook && whip57::wookieeFemale(model);
        std::strncpy(t.cordModel, wook ? (wf ? "kja_bh_cord_wf" : "kja_bh_cord_wm") : (gender == 1 ? "kja_bh_cord_f" : "kja_bh_cord_m"), 16);
        if (whip57::tieCordOn && kja_holster01_native::guard() && kja_holster01_native::body_ok(gob)) {
            kja_holster01::Socket s{};
            s.ok = true; s.hook = "torsoupr_g"; s.trs = {{0.f, 0.f, 0.f}, {1.f, 0.f, 0.f, 0.f}};
            if (!++whip57::tieRevision) ++whip57::tieRevision;
            t.revision = whip57::tieRevision;
            const auto r = whip57::tieCord.ensure(0, target, gob, kja_holster01::Stow::back, t.cordModel, s, t.revision);
            cordResult = int(r);
            t.cordOn = r == kja_holster01::Result::ok || r == kja_holster01::Result::kept;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { whip57::tieCord.forget_all(); t = whip57::Tie{}; return; }
    if (whip57::lines < 200) {
        ++whip57::lines;
        const bool human = !_strnicmp(model, "p_", 2) || !_strnicmp(model, "n_", 2);
        const char* fit = wook ? (wf ? "wookiee_f" : "wookiee_m") : (gender == 1 ? "human_f" : "human_m");
        log("BHKIT57 tie start mode=%s target=%08x body=%s gender=%u clip=%d cord=%s cord_result=%s fit=%s%s",
            jka ? "jka" : "classic", target, model, unsigned(gender), int(played), t.cordModel,
            cordResult < 0 ? "off" : kja_holster01::result_name(kja_holster01::Result(cordResult)), fit,
            (human || wook) ? "" : " (scaled pick: no own fit for this body yet)");
    }
}

// Every frame - snap -> loop -> break free / die; the cord leaves with the break-free.
void whip57TieFrame(uint64_t now) {
    auto& t = whip57::tie;
    if (t.phase == whip57::TiePhase::none) return;
    const auto& ctx = ordnance_host::context;
    if (ctx.area != t.area || ctx.epoch != t.epoch) { whip57TieEnd("area_or_load", false); return; }
    bool lost = false;
    __try {
        const auto gob = whip57::tieGob(t.id);
        if (!gob) { lost = true; }
        else {
            const auto srv = kja_item_native::server();
            const auto victim = srv ? kja_item_native::resolve(srv, t.id) : 0;
            const bool dead = !victim || kja_cb_native::hp(victim) <= 0;
            if (dead && t.phase != whip57::TiePhase::dead && t.phase != whip57::TiePhase::release) {
                const bool played = kja_droid_native::play(gob, "kja_bh_bounddie", 0, now, t.clip);
                t.phase = whip57::TiePhase::dead;
                t.phaseEnd = played ? t.clip.until : now;
                t.cordOff = t.phaseEnd + 6000;
            }
            switch (t.phase) {
            case whip57::TiePhase::snap:
                if (now >= t.phaseEnd) {
                    kja_droid_native::play(gob, "kja_bh_boundlp", 0, now, t.clip);
                    t.phase = whip57::TiePhase::loop; t.nextAssert = now + 250;
                }
                break;
            case whip57::TiePhase::loop: {
                bool over = now >= t.until;
                if (!t.jka && now >= t.start + 400) { // Classic: the stun's own end (status byte cleared)
                    uint16_t st = 0;
                    const auto c = kja_enemy_native::creature(t.id);
                    if (c && kja_stun_native::status(c, st) && st == 0) over = true;
                }
                if (over) {
                    const bool played = kja_droid_native::play(gob, "kja_bh_boundfree", 0, now, t.clip);
                    t.phase = whip57::TiePhase::release;
                    t.phaseEnd = played ? t.clip.until : now;
                    t.cordOff = now + 400;
                } else if (now >= t.clip.until ||
                           (now >= t.nextAssert && !kja_droid_native::owned_run(gob, t.clip))) {
                    if (now < t.clip.until) ++t.reasserts; // the engine dropped our run: re-assert at most 4x/s
                    if (t.reasserts <= 40) kja_droid_native::play(gob, "kja_bh_boundlp", 0, now, t.clip);
                    t.nextAssert = now + 250;
                }
                break;
            }
            case whip57::TiePhase::release:
                if (now >= t.cordOff && whip57::tieCord.size()) whip57::tieCord.release_all(gob);
                if (now >= t.phaseEnd && now >= t.cordOff) { whip57TieEnd("broke_free", true); return; }
                break;
            case whip57::TiePhase::dead:
                if (now >= t.cordOff) { whip57TieEnd("died_bound", true); return; }
                break;
            default: break;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { lost = true; }
    if (lost) whip57TieEnd("lost_gob", false);
}

bool whip57Row(uintptr_t body) {
    __try {
        if (!whip57::cfg.enabled || !enabled || fault || !body) return false;
        const auto inv = kja_cb_native::field<uintptr_t>(body, 0x1150);
        const auto stats = kja_cb_native::field<uintptr_t>(body, 0x1198);
        const auto it = inv ? ordnance_host::worn(inv, 256) : 0;
        return it && stats && kja_cb_native::field<uint32_t>(it, 0x0c) == devices[4].base &&
            tag_matches(4, kja_cb_native::field<const char*>(it, 0x28)) && learned(stats, 4, true) &&
            g5Owns(stats, g5::whipFeat); // Its own feat
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

void fireWhip57(uintptr_t body) {
    uint32_t tieTarget = 0;
    uintptr_t tieVictim = 0;
    bool tieJka = false;
    uint64_t tieNow = 0;
    __try {
        if (!whip57Row(body) || !kja_item_runtime::authorized(body)) { grenade01_toast("Whipcord unavailable", 1600); return; }
        const uint64_t now = GetTickCount64();
        if (now < whip57::nextFire) { grenade01_toast("Whipcord rewinding", 1200); return; }
        const auto target = kja_target02::force_target();
        const auto enemy = kja_target02::resolve_hostile(kja_target02::client(), target);
        const auto victim = enemy ? kja_item_native::resolve(kja_item_native::server(), target) : 0;
        if (!victim || kja_cb_native::hp(victim) <= 0) { grenade01_toast("Aim at a hostile target", 1600); return; }
        const auto at = kja_item_native::field<kja_vec3>(victim, 0x94);
        const auto from = kja_item_native::field<kja_vec3>(body, 0x94);
        const float range = std::hypot(std::hypot(at.x - from.x, at.y - from.y), at.z - from.z);
        if (!(range <= whip57::cfg.rangeM)) { grenade01_toast("Whipcord out of range", 1600); return; }
        auto& rt = kja_enemy::runtime;
        const auto& ctx = ordnance_host::context;
        const bool jka = rt.live() && rt.in.action;
        bool bound = false, posted = false;
        int ran = 0;
        uint32_t generation = 0;
        if (jka) {
            generation = rt.generation(target);
            bound = kja_calo_host::grappleImpact361(ctx.actor, ctx.area, target, generation);
            if (bound && whip57::cfg.pull && bhkit57_whip::channel().open(true)) {
                if (!++whip57::serial) ++whip57::serial;
                bhkit57_whip::WhipRecord r{};
                r.host = GetCurrentProcessId(); r.area = ctx.area; r.epoch = ctx.epoch; r.serial = whip57::serial;
                r.id = target; r.generation = generation; r.until = now + 600;
                bhkit57_whip::channel().post(r);
                posted = true;
            }
        } else {
            ran = kja_form_native::run_feedback(target, whip57::classicScript);
            // The script's stun is applied at once; a set applied-status byte = the save failed (bound)
            uint16_t st = 0;
            const auto c = ran ? kja_enemy_native::creature(target) : 0;
            bound = c && kja_stun_native::status(c, st) && st != 0;
        }
        whip57::nextFire = now + whip57::cfg.cooldownMs;
        whip57::cord.cast(now, target, bound);
        const int fireSnd = whip57::soundOn ? kja_form_native::run_feedback(target, whip57::fireSound) : 0; // Hit or miss
        bool played = false;
        if (whip57::cfg.clip) {
            const auto c = kja_enemy_native::creature(ctx.actor);
            const auto gob = c ? kja_enemy_native::gob_of(kja_enemy_native::client_creature(c)) : 0;
            {
              // playerCordExit62 reports its exit); otherwise / refused = the old clip
                const uint32_t own62 = jka ? wristone62::launcher(body) : 0;
                const int cue62 = own62 ? kja_calo_host::playerOwnCue62(ctx.actor, ctx.area, ctx.epoch, own62, 1u) : -1;
                played = cue62 == 0 || cue62 == 1;
                if (!played) played = gob && kja_droid_native::play(gob, "kja_bh_wlfire", 0, now, whip57::clip);
            }
        }
        if (whip57::lines < 200) {
            ++whip57::lines;
            log("BHKIT57 whipcord mode=%s target=%08x gen=%u range=%.1f bound=%d pull_posted=%d classic_ran=%d script=%s clip=%d fire_sound=%d",
                jka ? "jka" : "classic", target, generation, double(range), int(bound), int(posted), ran,
                jka ? "-" : whip57::classicScript, int(played), fireSnd);
        }
        grenade01_toast(jka ? (bound ? "Whipcord: bound" : "Whipcord: no bind") : (ran ? "Whipcord" : "Whipcord unavailable"), 1200);
        if (bound) { tieTarget = target; tieVictim = victim; tieJka = jka; tieNow = now; }
    } __except (EXCEPTION_EXECUTE_HANDLER) { grenade01_toast("Whipcord unavailable", 1200); return; }
    if (tieTarget) whip57TieStart(tieTarget, tieVictim, tieJka, tieNow);
}

// Every bhgear02_host::frame: the tied-up target, then the cord while it is out (the grapnel's cable beam lives
// 0.12 s, redrawn every 40 ms).
void whip57Frame(bool usable, DWORD actor) {
    const uint64_t now = GetTickCount64();
    whip57TieFrame(now);
    if (!whip57::cord.active(now)) { if (whip57::cord.target) whip57::cord.clear(); return; }
    if (!usable) { whip57::cord.clear(); return; }
    if (!whip57::cord.drawDue(now)) return;
    __try {
        const auto srv = kja_item_native::server();
        const auto user = srv ? kja_item_native::resolve(srv, actor) : 0;
        const auto victim = srv ? kja_item_native::resolve(srv, whip57::cord.target) : 0;
        if (!user || !victim) { whip57::cord.clear(); return; }
        const auto u = kja_item_native::field<kja_vec3>(user, 0x94), t = kja_item_native::field<kja_vec3>(victim, 0x94);
        float exit62[3]{}; bool rightSleeve62 = false; // The cuff's cord exit while a Grapple cue plays
        const bool cuff62 = kja_calo_host::playerCordExit62(exit62, &rightSleeve62);
        const bhkit57_whip::V3 wrist = cuff62 ? bhkit57_whip::V3{exit62[0], exit62[1], exit62[2]}
                                              : bhkit57_whip::wristPoint({u.x, u.y, u.z}, {t.x, t.y, t.z});
        static uint64_t told62 = 0; static unsigned lines62 = 0;
        if (told62 != whip57::cord.start && lines62 < 200) {
            told62 = whip57::cord.start; ++lines62;
            log("BHKIT57 whipcord origin=%s right_sleeve=%d at=%.3f,%.3f,%.3f", cuff62 ? "cuff" : "fallback", int(rightSleeve62),
                double(wrist.x), double(wrist.y), double(wrist.z));
        }
        const bhkit57_whip::V3 tip = bhkit57_whip::along(wrist, bhkit57_whip::chestPoint({t.x, t.y, t.z}), whip57::cord.reach(now));
        const float a[3]{wrist.x, wrist.y, wrist.z}, b[3]{tip.x, tip.y, tip.z};
        blaster13n::grapnelCable361(a, b);
    } __except (EXCEPTION_EXECUTE_HANDLER) { whip57::cord.clear(); }
}
