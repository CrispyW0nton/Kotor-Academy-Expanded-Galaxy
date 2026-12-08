// Included globally in the actual bridge root, after all native adapters.
#include "vibrosfx13r_policy_v001.h"
#include "vibrosfx13r_ready_v002.h"
namespace vibrosfx13r {
using namespace kja_vibro13r;
bool enabled = true, assets = false, faulted = false, live = false, retail = true;
float gain = 1; // Retail = the installed weaponsounds.2da parry sounds
Selector selector;
Contacts contacts;
kja_vibro13r_wire::Mapping mapping;
uint32_t epoch = 0, area = 0, cb_session = 0;
uint64_t voices[4]{}, window = 0;
unsigned in_window = 0;
bool authorized() {
    if (!enabled || !assets || faulted || !live || GetCurrentThreadId() != game_thread || !mapping.data) return false;
    kja_vibro13r_wire::State s{};
    const auto q = kja::now(), f = kja::frequency();
    return kja_vibro13r_wire::read(mapping.data->ja, s) && s.on && s.epoch == epoch && s.area == area && s.qpc &&
           s.qpc <= q && f && (q - s.qpc) * 1000 / f <= 100;
}
void frame(bool on) {
    live = on && native_enabled && vfx01.enabled && !vfx01.faulted && combat_stream.enabled && !combat_stream.faulted &&
           control.active && control.requested && host.foreground && !host.paused && !host.gui &&
           !kja_script_blocked(&output) && output.player_owner == KJA_OWNER_JA &&
           control.combat_mode == KJA_COMBAT_ACTION;
    const auto e = combat_stream.state.host_epoch, a = combat_stream.state.area_id;
    if (!live || epoch != e || area != a || cb_session != combat_stream.cursor.session) {
        contacts.clear();
        for (auto& v : voices) v = 0;
        selector.reset();
        in_window = 0;
        window = 0;
    }
    epoch = e;
    area = a;
    cb_session = combat_stream.cursor.session;
    if (mapping.data || (enabled && assets && !faulted && mapping.open(true))) {
        kja_vibro13r_wire::State s{};
        s.on = enabled && assets && !faulted && live;
        s.qpc = kja::now();
        s.epoch = epoch;
        s.area = area;
        kja_vibro13r_wire::write(mapping.data->bridge, s);
    }
}
bool load(uint32_t id, kja_loadout& eq) {
    const auto srv = kja_cb_native::server(), c = srv ? kja_cb_native::creature(srv, id) : 0;
    return c && kja_cb_native::field<uint32_t>(c, 0x90) == area && kja_equip::read(c, id, eq) && kja_valid_loadout(&eq);
}
bool guarded(uint32_t id) {
    return kja_stunblock13o::cfg.enabled && kja_stunblock13o::cfg.quiet_miss && kja_stunblock13o::effects_of &&
           (kja_stunblock13o::effects_of(id) & kja_stunblock13o::GuardMask);
}
bool play_body(uint32_t a, uint32_t b, unsigned ah, unsigned bh, unsigned type, kja_vec3 p, uint32_t token,
               uint32_t expected_a = 0, uint32_t expected_b = 0) {
    if (!authorized() || a == b || ah > 1 || bh > 2 || type >= Types || !kja_vfx_finite(p)) return false;
    if (guarded(a) || guarded(b)) return false; // STUNBLOCK13O quiet misses stay silent.
    kja_loadout A{}, B{};
    if (!load(a, A) || !load(b, B)) return false;
    auto mixed = [](const kja_loadout& q) {
        return kja_blade_class(q.right.weapon_class) && kja_blade_class(q.left.weapon_class) &&
               (q.right.base_item != q.left.base_item || q.right.weapon_class != q.left.weapon_class);
    };
    if (mixed(A) || mixed(B)) return false; // Both bridge and JA retain 13q for an ambiguous mixed dual pair.
    const auto& wa = ah ? A.left : A.right;
    if (bh == 2) {
        const bool r = kja_blade_class(B.right.weapon_class), l = kja_blade_class(B.left.weapon_class);
        if (r && l && (B.right.base_item != B.left.base_item || B.right.weapon_class != B.left.weapon_class))
            return false;
        bh = r ? 0u : 1u;
    }
    const auto& wb = bh ? B.left : B.right;
    if ((expected_a && expected_a != wa.object_id) || (expected_b && expected_b != wb.object_id)) return false;
    const Weapon pa = weapon(wa.base_item, wa.weapon_class), pb = weapon(wb.base_item, wb.weapon_class);
    const auto bank = pair(pa.material, pb.material);
    if (bank == Unsupported) return false;
    const unsigned size = (std::max)(pa.size, pb.size);
    Stamp stamp{};
    stamp.a = (std::min)(a, b);
    stamp.b = (std::max)(a, b);
    stamp.token = token;
    stamp.epoch = epoch;
    stamp.ms = GetTickCount64();
    stamp.x = p.x;
    stamp.y = p.y;
    stamp.z = p.z;
    stamp.type = type;
    if (contacts.duplicate(stamp)) return true;
    if (!window || stamp.ms - window >= 1000) {
        window = stamp.ms;
        in_window = 0;
    }
    unsigned voice = 4;
    for (unsigned i = 0; i < 4; ++i)
        if (voices[i] <= stamp.ms) {
            voice = i;
            break;
        }
    if (voice == 4 || in_window >= 16) return true; // consume without starting extra legacy voices
    if (retail) { // Each weapon answers with its own retail parry sound (weaponsounds.2da rows Blade, Large_Blade, Lightsaber)
        const auto own = [](const Weapon& w) {
            return w.material == Saber ? "cb_pa_saber1" : w.size >= 2 ? "cb_pa_bldlrg1" : "cb_pa_blade1";
        };
        const char* fa = own(pa);
        const char* fb = own(pb);
        const float volume = type == Grind || type == Glance ? .55f * gain : gain;
        const bool one = kja_vfx_native::sound_gain(fa, p, 15, volume);
        if (strcmp(fa, fb) != 0) kja_vfx_native::sound_gain(fb, p, 15, volume * .8f);
        if (one) {
            contacts.commit(stamp);
            ++in_window;
            voices[voice] = stamp.ms + 200u;
            log("VIBRO355 play type=%s pair=%s files=%s,%s token=%u", type_name(type), pair_name(bank), fa, fb, token);
        }
        return one;
    }
    Selector candidate = selector;
    const unsigned take = candidate.choose(bank, size, type);
    char file[17];
    filename(file, bank, size, type, take);
    // Pitch offsets are baked in each authored take; native pitch units are unqualified.
    const float volume = gain * (.92f + .08f * float(candidate.random() % 1001u) / 1000.f);
    const bool ok = kja_vfx_native::sound_gain(file, p, 15, volume);
    if (ok) {
        selector = candidate;
        contacts.commit(stamp);
        ++in_window;
        voices[voice] = stamp.ms + (type == Heavy ? 380u : type == Glance ? 120u : type == Grind ? 180u : 280u);
        log("VIBROSFX13R play type=%s pair=%s file=%s size=%u at=%.3f,%.3f,%.3f token=%u gain=%.3f pitch=baked owner=bridge",
            type_name(type), pair_name(bank), file, size, p.x, p.y, p.z, token, volume);
    }
    return ok;
}
bool play(uint32_t a, uint32_t b, unsigned ah, unsigned bh, unsigned type, kja_vec3 p, uint32_t token, uint32_t ea = 0,
          uint32_t eb = 0) {
    __try {
        return play_body(a, b, ah, bh, type, p, token, ea, eb);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        live = false;
        if (mapping.data) {
            kja_vibro13r_wire::State s{};
            s.qpc = kja::now();
            kja_vibro13r_wire::write(mapping.data->bridge, s);
        }
        log("VIBROSFX13R fault latched_off=1 fallback=13q");
        return false;
    }
}
bool parry(const kja_fb::Contact& c) {
    return play(c.attacker, c.target, c.hand, 2, Parry, c.point, c.audio_token, c.item_id);
}
bool event(const kja_vfx_event& e, const kja_loadout& gear) {
    (void)gear;
    if (!tagged(e.reserved2)) return false;
    // Always consume our namespace before FP swing input, including when disabled.
    const unsigned type = e.reserved2 & 255u;
    const auto q = kja::now(), f = kja::frequency();
    if (type >= Types || e.kind != KJA_VFX_SWING || !e.qpc || e.qpc > q || !f || (q - e.qpc) * 1000 / f > 100 ||
        e.epoch != vfx01.epoch)
        return true;
    if (e.endpoint.x < 0 || e.endpoint.x > 1 || e.endpoint.y < 0 || e.endpoint.y > 65535 || e.endpoint.z < 0 ||
        e.endpoint.z > 65535 || e.velocity.x < 0 || e.velocity.x > 65535 || e.velocity.y < 0 || e.velocity.y > 65535)
        return true;
    const uint32_t token = uint32_t(e.endpoint.y) | (uint32_t(e.endpoint.z) << 16),
                   target_item = uint32_t(e.velocity.x) | (uint32_t(e.velocity.y) << 16);
    play(e.owner, e.projectile, (e.flags & KJA_VFX_LEFT) ? 1u : 0u, unsigned(e.endpoint.x), type, e.position, token,
         e.item_id, target_item);
    return true;
}
void configure(const wchar_t* ini) {
    enabled = GetPrivateProfileIntW(L"kja", L"vibrosfx13r", 1, ini) != 0;
    assets = false;
    faulted = false;
    live = false;
    wchar_t manifest[MAX_PATH];
    path(manifest, L"vibrosfx13r_ready.ini");
    if (enabled && GetPrivateProfileIntW(L"vibrosfx13r", L"complete", 0, manifest) == 1 &&
        GetPrivateProfileIntW(L"vibrosfx13r", L"loudness_matched", 0, manifest) == 1) {
        assets = true;
        for (unsigned p = 0; p < Pairs; ++p)
            for (unsigned s = 0; s < 3; ++s)
                for (unsigned t = 0; t < Types; ++t)
                    for (unsigned v = 0; v < 8; ++v) {
                        char n[17];
                        filename(n, p, s, t, v);
                        wchar_t file[MAX_PATH];
                        swprintf_s(file, L"%s\\..\\Override\\%S.wav", directory, n);
                        WIN32_FILE_ATTRIBUTE_DATA data{};
                        if (!GetFileAttributesExW(file, GetFileExInfoStandard, &data) ||
                            (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || data.nFileSizeHigh ||
                            data.nFileSizeLow <= 44)
                            assets = false;
                    }
    }
    retail = GetPrivateProfileIntW(L"kja", L"vibrosfx_retail", 1, ini) != 0;
    if (enabled && retail) assets = true;
    wchar_t value[32]{};
    GetPrivateProfileStringW(L"kja", L"vibrosfx13r_gain", L"1", value, 32, ini);
    const double g = wcstod(value, nullptr);
    gain = std::isfinite(g) ? float(std::clamp(g, 0., 1.5)) : 1;
    kja_fb::runtime.parry_audio = parry;
    vfx01.vibro_event = event;
    log("VIBRO355 config retail=%d", retail);
    log("VIBROSFX13R config on=%d assets=%d banks=75 takes=600 pitch=baked duck=unqualified fallback=13q", enabled,
        assets);
}
}
