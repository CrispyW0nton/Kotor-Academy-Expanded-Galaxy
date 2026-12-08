// Game-thread native adapter for the mechanical-family layer. Included by bridge_v004.cpp after
// dism_native_DISM04_v002.h. Every native read sits in a small SEH function without C++ objects; every visual still
// goes through kja_dism4_native::accept. K2-native presentation only (JA runs hidden): visualeffects.2da area VFX via
// 0x7a7ac0 (FX01 path), 3D sounds via
// 0x70ba90 (VFX01 path), scrap pieces as VFX01 client projectiles (the DISM04 create path, animation 0, no shadows).
#pragma once
#include "dism_droid_DISMDROID01_v001.h"
#include "dism_native_DISM04_v004.h"
#include <fstream>
#include <cstdio>
namespace kja_dismdroid_native {
using namespace kja_dismdroid;
using kja_vfx_native::at;
using kja_vfx_native::vf;
using kja_vfx_native::ptr;
inline void (*diag)(const char*, ...) = nullptr;
inline Config cfg;
inline Queue queue;
inline DWORD thread = 0;
inline bool faulted = false;
// Presentation faults never stop cuts: a faulting area VFX/sound call disables FX only, a faulting projectile call
// disables debris only.
inline bool fx_faulted = false, debris_faulted = false;
inline uint64_t last_tick = 0;
inline uint32_t scope_area = 0, scope_session = 0;
enum Skip : uint8_t {
    SK_ORGANIC_BLUNT,
    SK_UNLISTED,
    SK_STYLE_OFF,
    SK_NO_PART,
    SK_NO_TARGET,
    SK_PROTECTED,
    SK_HOST,
    SK_DISM04,
    SK_LEDGER,
    SK_COUNT
};
inline const char* skip_name(unsigned s) {
    static const char* n[] = {"organic_blunt", "unlisted_family", "style_off", "no_qualified_part",
                              "no_target",     "protected",       "host",      "dism04_refused",
                              "ledger"};
    return s < SK_COUNT ? n[s] : "?";
}
struct Stats {
    uint32_t ja = 0, k2 = 0, published = 0, fx = 0, sounds = 0, debris = 0, recycled = 0, emitters = 0, ja_first = 0,
             receipt_refused = 0, legacy = 0, skips[SK_COUNT]{};
};
inline Stats stats;
inline unsigned logged = 0;
inline uint32_t log_session = 0;
inline bool budget(uint32_t session) {
    if (session != log_session) {
        log_session = session;
        logged = 0;
    }
    return logged++ < 64;
}
inline void skip(uint32_t session, uint32_t target, Skip why, const char* style, const char* extra = "") {
    ++stats.skips[why];
    if (diag && budget(session))
        diag("DISMDROID01 skip target=%08x reason=%s style=%s%s", target, skip_name(why), style, extra);
}
// SEH readers (no C++ objects inside __try)
struct Target {
    uint32_t actor = 0;
    uintptr_t gob = 0;
    char model[33]{};
    char label[65]{};
    kja_vec3 origin{};
    float q[4]{1, 0, 0, 0};
    bool plot = true, immortal = true, party = true;
    kja_vec3 attacker{};
    bool attacker_ok = false;
    uint32_t chains = 0;
    char chain[48][33]{};
};
inline void copy_lower(char* out, size_t cap, const char* in) {
    size_t i = 0;
    for (; in && in[i] && i + 1 < cap; ++i) {
        char c = in[i];
        out[i] = c >= 'A' && c <= 'Z' ? char(c + 32) : c;
    }
    out[i] = 0;
}
inline bool read_target_seh(uint32_t target, uint32_t player, Target& t) {
    t.actor = player;
    __try {
        auto s = kja_cb_native::server();
        auto c = s ? kja_cb_native::creature(s, target) : 0;
        if (!c) return false;
        const auto object = vf<uintptr_t(__thiscall*)(uintptr_t)>(c, 0x10)(c);
        if (!object) return false;
        t.plot = at<uint32_t>(object, 0xfc) != 0;
        t.immortal = at<uint32_t>(object, 0x22c) != 0;
        t.party = target == player || kja_companion_native::member(target);
        kja_vfx_native::cell(ptr(kja_vfx_native::table(0x10)), at<uint16_t>(c, 0x1184), "label", t.label,
                             sizeof(t.label));
        copy_lower(t.label, sizeof(t.label), t.label);
        auto g = kja_dism4_native::body(target);
        if (!g) return false;
        t.gob = g;
        auto m = at<uintptr_t>(g, 0x84);
        if (!m) return false;
        const char* name = (const char*)(m + 8);
        if (strnlen(name, 33) > 32) return false;
        copy_lower(t.model, sizeof(t.model), name);
        t.origin = at<kja_vec3>(g, 0xa4);
        const float* q = (const float*)(g + 0xb0);
        for (int i = 0; i < 4; ++i) t.q[i] = q[i];
        if (auto p = kja_cb_native::creature(s, player)) {
            t.attacker = at<kja_vec3>(p, 0x94);
            t.attacker_ok = true;
        }
        // The same attached-item walk DISM04 attach uses (handler 0x5045e0, behaviour +0x14 source, part chain +0x3c).
        auto handlers = at<uintptr_t>(g, 0x1bc);
        int count = at<int>(g, 0x1c0);
        if (count < 0 || count > 512) return false;
        for (int i = 0; i < count; ++i) {
            auto h = at<uintptr_t>(handlers, i * 4);
            if (!h || at<uintptr_t>(h, 0x20) != 0x5045e0) continue;
            auto behavior = at<uintptr_t>(h, 0x24);
            if (!behavior || at<uintptr_t>(behavior, 0x14) != g) continue;
            auto part = at<uintptr_t>(behavior, 0x18);
            for (unsigned depth = 0; part && depth < 128; ++depth) {
                auto node = at<uintptr_t>(part, 4);
                auto nm = node ? reinterpret_cast<const char*(__thiscall*)(uintptr_t)>(0x44b350)(node) : nullptr;
                if (nm && strnlen(nm, 33) <= 32 && t.chains < 48) copy_lower(t.chain[t.chains++], 33, nm);
                part = at<uintptr_t>(part, 0x3c);
            }
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool model_seh(uint32_t target, char (&model)[33]) {
    __try {
        auto g = kja_dism4_native::body(target);
        auto m = g ? at<uintptr_t>(g, 0x84) : 0;
        if (!m) return false;
        const char* n = (const char*)(m + 8);
        if (strnlen(n, 33) > 32) return false;
        copy_lower(model, 33, n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool area_vfx_seh(uint32_t label, kja_vec3 p) {
    __try {
        auto cc = kja_vfx_native::creature(kja_vfx_native::client());
        auto area = cc ? at<uintptr_t>(cc, 0x20) : 0;
        return area && reinterpret_cast<int(__thiscall*)(void*, uint32_t, float, float, float)>(0x7a7ac0)(
                           ptr(area), label, p.x, p.y, p.z) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fx_faulted = true;
        return false;
    }
}
inline bool sound_seh(const char* name, kja_vec3 p) {
    __try {
        return kja_vfx_native::sound(name, p);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fx_faulted = true;
        return false;
    }
}
inline uint32_t make_seh(const char* model, kja_vec3 p, kja_vec3 d, uint16_t anim) {
    __try {
        return kja_vfx_native::make(model, p, d, anim, 250);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        debris_faulted = true;
        return 0;
    }
}
inline bool move_seh(uint32_t id, kja_vec3 p, kja_vec3 d, bool orient) {
    __try {
        auto o = kja_vfx_native::projectile(id);
        if (!o) return false;
        kja_vfx_native::position(o, p);
        if (orient) kja_vfx_native::direction(o, d);
        at<uint32_t>(o, 0x120) = 250;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        debris_faulted = true;
        return false;
    }
}
inline void destroy_seh(uint32_t id) {
    __try {
        kja_vfx_native::destroy(id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        debris_faulted = true;
    }
}
inline bool ground_seh(uint32_t actor, uint32_t area, kja_vec3 p, float& z) {
    kja_vert_native::Query q{thread, actor, area};
    kja_vert::Surface s{};
    if (!q.project(p, 0, s)) return false;
    z = s.point.z;
    return std::isfinite(z);
}
inline bool published_seh(uint32_t target, uint32_t generation) {
    for (auto& e : kja_dism4_native::runtime.entries)
        if (e.id.target == target && e.id.generation == generation) return true;
    return false;
}
// debris / emitters (client-only, no shadows)
struct Debris {
    uint32_t id = 0, area = 0, born = 0;
    Piece piece;
    bool fixed = false;
    float life = 0;
};
inline std::vector<Debris> debris;
inline uint32_t born_next = 0;
inline V vv(kja_vec3 v) {
    return {v.x, v.y, v.z};
}
inline kja_vec3 kv(V v) {
    return {v.x, v.y, v.z};
}
inline void forget_all() {
    debris.clear();
    queue.clear();
} // loading/teardown: the area owns and frees the objects; no native call
inline void add_debris(Debris d, uint32_t cap) {
    if (!cap) {
        destroy_seh(d.id);
        return;
    }
    const int old = recycle_index(debris, cap);
    if (old >= 0) {
        destroy_seh(debris[size_t(old)].id);
        debris.erase(debris.begin() + old);
        ++stats.recycled;
    }
    d.born = ++born_next;
    debris.push_back(d);
}
inline unsigned present(const Target& t, const Part& part, Style style, uint32_t area, uint32_t seed) {
    const Q rot{t.q[1], t.q[2], t.q[3], t.q[0]};
    const V origin = vv(t.origin);
    const V pivot = to_world(part.pivot, origin, rot);
    const uint32_t fx = style == Style::Cut ? cfg.fx_cut : style == Style::Break ? cfg.fx_break : cfg.fx_blast;
    unsigned effects = 0;
    if (fx && !fx_faulted && area_vfx_seh(fx, kv(pivot))) {
        ++effects;
        ++stats.fx;
    }
    const std::string& primary = style == Style::Cut     ? cfg.sound_cut
                                 : style == Style::Break ? cfg.sound_break
                                                         : cfg.sound_blast;
    unsigned sounds = 0;
    if (!fx_faulted && !primary.empty() && sound_seh(primary.c_str(), kv(pivot))) ++sounds;
    if (!fx_faulted && !cfg.sound_crackle.empty() && sound_seh(cfg.sound_crackle.c_str(), kv(pivot))) ++sounds;
    stats.sounds += sounds;
    const V outward = rotate(rot, {part.pivot.x, part.pivot.y, 0});
    const V push = t.attacker_ok ? origin - vv(t.attacker) : outward;
    unsigned made = 0;
    if (!cfg.scrap_models.empty() && !debris_faulted)
        for (uint32_t i = 0; i < cfg.debris_per_cut; ++i) {
            float gz = 0;
            if (!ground_seh(t.actor, area, kv(pivot), gz)) break; // no walkable face under the cut: no debris
            Piece p = spawn(pivot, outward, push, gz, mix(seed, i + 11), cfg);
            const auto& model = cfg.scrap_models[(seed + i) % cfg.scrap_models.size()];
            const uint32_t id = make_seh(model.c_str(), kv(p.pos), kv(facing(p)), 0);
            if (!id) continue;
            Debris d;
            d.id = id;
            d.area = area;
            d.piece = p;
            add_debris(d, cfg.debris_cap);
            ++made;
            ++stats.debris;
        }
    if (cfg.emitter && cfg.emitter_cap && !debris_faulted) {
        const uint32_t id = make_seh(cfg.emitter_model.c_str(), kv(pivot), {0, 0, 1}, uint16_t(cfg.emitter_anim));
        if (id) {
            unsigned live = 0;
            for (auto& d : debris) live += d.fixed ? 1u : 0u;
            if (live >= cfg.emitter_cap) {
                for (size_t i = 0; i < debris.size(); ++i)
                    if (debris[i].fixed) {
                        destroy_seh(debris[i].id);
                        debris.erase(debris.begin() + std::ptrdiff_t(i));
                        break;
                    }
            }
            Debris d;
            d.id = id;
            d.area = area;
            d.fixed = true;
            d.piece.pos = d.piece.spawn = pivot;
            d.piece.resting = true;
            d.born = ++born_next;
            debris.push_back(d);
            ++stats.emitters;
        }
    }
    if (diag)
        diag("DISMDROID01 fx target_pivot=%.2f,%.2f,%.2f fx=%u fx_ok=%u sounds=%u scrap=%u emitter=%d", pivot.x,
             pivot.y, pivot.z, fx, effects, sounds, made, int(cfg.emitter));
    return effects;
}
// Target pose and profile have already passed the DISM04 publish transaction.
inline bool droidrag53_log() {
    if (!diag) return false;
    static uint64_t window = 0;
    static unsigned count = 0;
    const auto now = GetTickCount64();
    if (now - window >= 1000) {
        window = now;
        count = 0;
    }
    if (count == 48) return false;
    ++count;
    return true;
}
inline bool droidrag53_style(const std::string& model, kja_dism4_native::DroidCause53 cause) {
    using Cause = kja_dism4_native::DroidCause53;
    if (!cfg.enabled || faulted) return false;
    const auto* style = family(cfg, model);
    if (style && style->saber_only && cause != Cause::saber) return false;
    return cause == Cause::saber || cause == Cause::explosion ||
           (cause == Cause::blaster ? cfg.ranged_break : cfg.blunt_break);
}
inline uint32_t droid_death_fx53(uint32_t target, uint32_t area) {
    __try {
        const auto server = kja_cb_native::server();
        const auto actor = server ? kja_cb_native::creature(server, target) : 0;
        char value[16]{};
        if (actor && at<uint32_t>(actor, 0x90) == area &&
            kja_vfx_native::cell(ptr(kja_vfx_native::table(0x10)), at<uint16_t>(actor, 0x1184), "deathvfx", value,
                                 sizeof(value)) &&
            strcmp(value, "4035") == 0)
            return 4035;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return 4034; // Also the staged default for models with no death explosion.
}
struct PartBoom53 {
    uint32_t area = 0, session = 0, target = 0, generation = 0, part_slot = 0, sequence = 0, fx = 0;
    kja_vec3 point{};
    kja_dism4_native::DroidCause53 cause{};
    uint64_t due = 0;
};
inline std::array<PartBoom53, kja_ragdism07::pieces> pending_booms53{};
inline void play_part_boom53(uint32_t target, const char* part, kja_dism4_native::DroidCause53 cause, kja_vec3 at,
                             uint32_t fx) {
    using Cause = kja_dism4_native::DroidCause53;
    if (fx_faulted) return;
    const bool second = fx == 4035;
    const bool boom = area_vfx_seh(fx, at);
    if (boom && !fx_faulted) sound_seh(second ? "v_drdexpld_02" : "v_drdexpld_01", at);
    if (boom && droidrag53_log())
        diag("DROIDRAG53 boom id=%08x part=%s cause=%s fx=%s", target, part, kja_dism4_native::cause53(cause),
             second ? "VFX_COM_DROID_EXPLOSION_2" : "VFX_COM_DROID_EXPLOSION_1");
    if (fx_faulted) return;
    if (cause == Cause::blaster || cause == Cause::explosion)
        area_vfx_seh(4033, at);
    else if (cause == Cause::saber)
        area_vfx_seh(4011, at);
    if (!fx_faulted && cause == Cause::melee && !cfg.sound_break.empty()) sound_seh(cfg.sound_break.c_str(), at);
}
inline void droidrag53_part(const kja_dism4::Entry& entry, kja_dism4_native::DroidCause53 cause, kja_vec3 at,
                            unsigned ordinal) {
    const char* part = entry.profile->joint.c_str();
    if (droidrag53_log())
        diag("DROIDRAG53 part_off id=%08x part=%s cause=%s", entry.id.target, part, kja_dism4_native::cause53(cause));
    if (fx_faulted) return;
    const auto fx = droid_death_fx53(entry.id.target, entry.id.area);
    if (!ordinal) {
        play_part_boom53(entry.id.target, part, cause, at, fx);
        return;
    }
    for (auto& cue : pending_booms53)
        if (!cue.fx) {
            cue = {entry.id.area,
                   entry.id.session,
                   entry.id.target,
                   entry.id.generation,
                   entry.id.part_slot,
                   entry.sequence,
                   fx,
                   at,
                   cause,
                   GetTickCount64() + 90u * ordinal};
            return;
        }
}
inline void step_part_booms53(uint32_t area, uint32_t session, bool paused) {
    auto* next = static_cast<PartBoom53*>(nullptr);
    const auto now = GetTickCount64();
    for (auto& cue : pending_booms53)
        if (cue.fx) {
            if (cue.area != area || cue.session != session) {
                cue = {};
                continue;
            }
            if (!paused && cue.due <= now && (!next || cue.due < next->due)) next = &cue;
        }
    if (!next) return;
    const auto cue = *next;
    *next = {}; // at most one follow-up per bridge tick, even after a hitch
    for (const auto& e : kja_dism4_native::runtime.entries)
        if (e.id.area == area && e.id.session == session && e.id.target == cue.target &&
            e.id.generation == cue.generation && e.id.part_slot == cue.part_slot && e.sequence == cue.sequence) {
            play_part_boom53(e.id.target, e.profile->joint.c_str(), cue.cause, cue.point, cue.fx);
            return;
        }
}
// configuration
// A part is offered only when its DISM04 assets are installed next to the game (Override, pinned byte counts; DISM04
// still checks the hashes at cut time). A staged INI installed without its assets reports assets_missing here instead
// of printing qualified=6 and refusing every cut with identity_or_assets.
inline bool file_bytes(const std::wstring& path, uint32_t bytes) {
    WIN32_FILE_ATTRIBUTE_DATA a{};
    return GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a) &&
           !(a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !a.nFileSizeHigh && a.nFileSizeLow == bytes;
}
inline bool asset_present(const std::wstring& override_dir, const kja_dism4::Asset& a) {
    if (a.name.empty() || !a.mdl_bytes || !a.mdx_bytes) return false;
    const std::wstring n(a.name.begin(), a.name.end());
    return file_bytes(override_dir + n + L".mdl", a.mdl_bytes) && file_bytes(override_dir + n + L".mdx", a.mdx_bytes);
}
inline bool legacy_model(const char* model) {
    return !kja_dism4_native::exact_route(model, "");
}
inline bool route_label(uint32_t target, char (&label)[129]) {
    __try {
        const auto c = kja_cb_native::creature(kja_cb_native::server(), target);
        if (!c) return false;
        kja_vfx_native::cell(kja_vfx_native::ptr(kja_vfx_native::table(0x10)), kja_vfx_native::at<uint16_t>(c, 0x1184),
                             "label", label, sizeof label);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool exact_target(uint32_t target) {
    if (!kja_ragdism07::legacyProfiles) return true;
    char model[33]{}, label[129]{};
    return model_seh(target, model) && route_label(target, label) && kja_dism4_native::exact_route(model, label);
}
inline unsigned require_assets(const std::wstring& override_dir) {
    unsigned n = 0;
    for (auto& f : cfg.families)
        for (auto& p : f.parts) {
            if (!p.qualified) continue;
            const auto& profiles = kja_dism4_native::runtime.config;
            const auto* pr = legacy_model(f.model.c_str()) ? kja_dism4::resolve_legacy(profiles, "", f.model, p.limb)
                                                           : kja_dism4::resolve(profiles, "", f.model, p.limb);
            const bool ok = pr && asset_present(override_dir, pr->part) &&
                            (pr->subtree ? (!pr->has_patch || asset_present(override_dir, pr->patch))
                                         : asset_present(override_dir, pr->body));
            if (ok)
                ++n;
            else {
                p.qualified = false;
                p.why = "assets_missing";
            }
        }
    return n;
}
inline bool exact_part_ready(const kja_dism4::Profile& profile) {
    if (!cfg.enabled || faulted || fx_faulted || !cfg.fx_cut) return false;
    const auto* model = family(cfg, profile.model);
    if (!model) return false;
    return std::any_of(model->parts.begin(), model->parts.end(), [&](const Part& p) {
        return p.qualified && p.limb == profile.limb && p.joint == profile.joint;
    });
}
inline void configure(const wchar_t* directory, DWORD game_thread, void (*log)(const char*, ...)) {
    diag = log;
    thread = game_thread;
    std::wstring path = std::wstring(directory) + L"\\kja_dismember_mech.ini";
    kja_dism4_native::mechanical_exact_ready = exact_part_ready;
    kja_dism4_native::droidrag53_part = droidrag53_part;
    std::ifstream file(path);
    std::string text((std::istreambuf_iterator<char>(file)), {}), why;
    if (text.empty()) {
        cfg = Config{};
        if (diag) diag("DISMDROID01 disabled reason=missing_ini (legacy saber-only visuals)");
        return;
    }
    if (!parse(text, cfg, why)) {
        cfg = Config{};
        if (diag) diag("DISMDROID01 disabled reason=%s (legacy saber-only visuals)", why.c_str());
        return;
    }
    if (!kja_ragdism07::legacyProfiles)
        cfg.enabled = kja_ragdism07::enabled(kja_ragdism07::dismemberFamilies, kja_ragdism07::droid);
    qualify(cfg, kja_dism4_native::runtime.config, legacy_model);
    const unsigned qualified = require_assets(std::wstring(directory) + L"\\..\\Override\\");
    unsigned parts = 0;
    for (auto& f : cfg.families)
        for (auto& p : f.parts) {
            ++parts;
            if (diag)
                diag("DISMDROID01 part family=%s part=%s limb=%u qualified=%d why=%s joint=%s", f.model.c_str(),
                     p.name.c_str(), p.limb, int(p.qualified), p.why.c_str(), p.joint.c_str());
        }
    if (diag)
        diag(
            "DISMDROID01 config enabled=%d families=%u parts=%u qualified=%u k2_origin=%d window=%ut/%ums blunt_break=%d ranged_break=%d fx=%u/%u/%u scrap=%u cap=%u emitter=%d version=DISMDROID01_v002",
            int(cfg.enabled), unsigned(cfg.families.size()), parts, qualified, int(cfg.k2_origin), cfg.window_ticks,
            cfg.window_ms, int(cfg.blunt_break), int(cfg.ranged_break), cfg.fx_cut, cfg.fx_break, cfg.fx_blast,
            cfg.scrap_models.empty() ? 0u : cfg.debris_per_cut, cfg.debris_cap, int(cfg.emitter));
}
// the visual entry (JA proposal or K2 origin)
inline bool any_mechanical(const char* model) {
    for (auto& p : kja_dism4_native::runtime.config.profiles)
        if (p.model == model && p.mechanical) return true;
    return false;
}
inline void accept_impl(uint32_t session, const kja_cb_k2& host, const kja_cut_event& proposal, uint32_t weapon,
                        bool k2_origin) {
    if (!kja_dism13l::saber(weapon)) return;
    char route_model[33]{};
    const bool have_model = model_seh(proposal.target, route_model);
    const bool strict = exact_target(proposal.target);
    auto no = [&](const char* why) {
        kja_dism4_native::route_log(strict, route_model, why, proposal.target, proposal.hit_sequence);
        kja_dism4_native::accept_generation = proposal.target_generation;
        kja_dism4_native::refused(session, proposal.target, proposal.limb, why);
    };
    if (strict) {
        if (!have_model) {
            no("no_model");
            return;
        }
        if (!kja_mdrag13s1::rag01_enabled || !kja_dism13l::saber(weapon)) {
            no("ragdism07_saber_and_rig_required");
            return;
        }
    }
    kja_cut_event c = proposal;
    if (strict) {
        kja_cb_event hit{};
        hit.sequence = c.hit_sequence;
        hit.host_epoch = c.host_epoch;
        hit.target_generation = c.target_generation;
        hit.attacker = c.attacker;
        hit.target = c.target;
        hit.qpc = c.qpc;
        hit.point = c.point;
        hit.weapon_class = weapon;
        if (!kja_dism4_native::propose_saber_kill(session, host, hit, c)) return;
    }
    const Style style = style_for(weapon);
    const char* sn = style_name(style);
    if (strict) {
        const auto& receipt = kja_dism4_native::chosenCuts[c.hit_sequence % kja_dism4_native::chosenCuts.size()];
        const auto* profile = receipt.key == kja_dism4_native::cut_key(session, host, c) ? receipt.profile : nullptr;
        if (!profile) {
            no("exact_profile_missing");
            return;
        }
        if (!profile->mechanical) {
            kja_dism4_native::accept(session, host, c);
            return;
        }
        Target target;
        if (!cfg.enabled || faulted || fx_faulted || !cfg.fx_cut || GetCurrentThreadId() != thread ||
            !read_target_seh(c.target, host.player_id, target)) {
            no("mechanical_layer_required");
            return;
        }
        if (kja_dism4_native::excluded(c.target, c.target_generation, target.model)) {
            no("protected_identity");
            return;
        }
        if (target.party || target.plot || target.immortal) {
            no("protected");
            return;
        }
        const auto* f = family(cfg, target.model);
        if (!f) {
            no("unlisted_family");
            return;
        }
        const auto part = std::find_if(f->parts.begin(), f->parts.end(), [&](const Part& p) {
            return p.qualified && p.limb == profile->limb && p.joint == profile->joint;
        });
        if (part == f->parts.end()) {
            no("no_qualified_part");
            return;
        }
        kja_dism13m::reset_result();
        kja_dism4_native::accept_route(session, host, c, true);
        const char* why = "-";
        if (kja_dism13m::result(c.target, c.target_generation, why) != kja_dism13m::Outcome::Cut) return;
        Part exact = *part;
        const Q rotation{target.q[1], target.q[2], target.q[3], target.q[0]};
        exact.pivot = to_model(vv(c.point), vv(target.origin), rotation);
        ++stats.published;
        if (present(target, exact, Style::Cut, host.area_id, mix(c.target, c.target_generation)) && diag)
            diag("RAGDISM07 cut_commit id=%08x generation=%u hit=%u joint=%s fx=metal", c.target, c.target_generation,
                 c.hit_sequence, exact.joint.c_str());
        return;
    }
    // A JA saber/staff/short cut always reaches DISM04 exactly as before DISMDROID01 when this layer cannot judge it
    // (disabled, faulted, off-thread, unreadable target, unlisted family). DISM04 runs its own thread/identity checks.
    const bool legacy = style == Style::Cut && !k2_origin;
    if (!cfg.enabled || faulted || GetCurrentThreadId() != thread) {
        if (legacy) {
            ++stats.legacy;
            kja_dism4_native::accept(session, host, c);
        } else
            skip(session, c.target, SK_HOST, sn);
        return;
    }
    Target t;
    if (!read_target_seh(c.target, host.player_id, t)) {
        if (legacy) {
            ++stats.legacy;
            kja_dism4_native::accept(session, host, c);
        } else
            skip(session, c.target, SK_NO_TARGET, sn);
        return;
    }
    const Family* f = family(cfg, t.model);
    if (!f) { // organics and unlisted families: saber cuts keep the DISM04 path exactly; blunt/ranged never sever them
        if (style == Style::Cut && !k2_origin) {
            ++stats.legacy;
            kja_dism4_native::accept(session, host, c);
            return;
        }
        skip(session, c.target, any_mechanical(t.model) ? SK_UNLISTED : SK_ORGANIC_BLUNT, sn);
        return;
    }
    if (style == Style::None || (f->saber_only && style != Style::Cut) || (style == Style::Break && !cfg.blunt_break) ||
        (style == Style::Blast && !cfg.ranged_break)) {
        skip(session, c.target, SK_STYLE_OFF, sn);
        no("style_off");
        return;
    }
    if (kja_dism4_native::excluded(c.target, c.target_generation, t.model)) {
        no("protected_identity");
        return;
    }
    if (t.party || t.plot || t.immortal) {
        skip(session, c.target, SK_PROTECTED, sn);
        no("protected");
        return;
    }
    const Q rot{t.q[1], t.q[2], t.q[3], t.q[0]};
    const V origin = vv(t.origin);
    const V local = to_model(vv(c.point), origin, rot);
    const V attacker = t.attacker_ok ? to_model(vv(t.attacker), origin, rot) : V{};
    std::set<std::string> blocked;
    for (uint32_t i = 0; i < t.chains; ++i) blocked.insert(t.chain[i]);
    const Pick pick = select(*f, local, attacker, !k2_origin ? c.limb : 0u, blocked, mix(c.target, c.sequence));
    if (!pick.part) {
        skip(session, c.target, SK_NO_PART, sn);
        no("no_qualified_part");
        if (diag && budget(session))
            diag("DISMDROID01 skip detail target=%08x model=%s blocked=%u candidates=%u", c.target, t.model,
                 pick.blocked, pick.candidates);
        return;
    }
    if (diag && budget(session))
        diag(
            "DISMDROID01 select target=%08x model=%s label=%s part=%s limb=%u style=%s origin=%s weapon=%s ja_limb=%u hint=%u score=%.2f local=%.2f,%.2f,%.2f blocked=%u",
            c.target, t.model, t.label, (f->model + "_" + pick.part->name).c_str(), pick.part->limb, sn,
            k2_origin ? "k2" : "ja", weapon_name(weapon), c.limb, pick.hint, pick.score, local.x, local.y, local.z,
            pick.blocked);
    kja_cut_event cut = c;
    cut.limb = pick.part->limb;
    kja_dism13m::reset_result();
    kja_dism4_native::accept_route(session, host, cut, true); // Logs DISM04 cut/refused
    const char* why = "-";
    const bool ok = kja_dism13m::result(c.target, c.target_generation, why) == kja_dism13m::Outcome::Cut;
    if (diag)
        diag("DISMDROID01 cut publish=%d target=%08x part=%s_%s style=%s origin=%s", int(ok), c.target,
             f->model.c_str(), pick.part->name.c_str(), sn, k2_origin ? "k2" : "ja");
    if (!ok) {
        skip(session, c.target, SK_DISM04, sn);
        return;
    }
    ++stats.published;
    present(t, *pick.part, style, host.area_id, mix(c.target, c.target_generation));
}
inline void accept_guard(uint32_t session, const kja_cb_k2& host, const kja_cut_event& c, uint32_t weapon,
                         bool k2_origin) {
    try {
        accept_impl(session, host, c, weapon, k2_origin);
    } catch (...) {
        faulted = true;
        if (diag) diag("DISMDROID01 exception; layer disabled");
    }
}
// CB01 visual_cut_weapon: an accepted JA proposal, any blade class.
inline void accept(uint32_t session, const kja_cb_k2& host, const kja_cut_event& c, uint32_t weapon) {
    ++stats.ja;
    accept_guard(session, host, c, weapon, false);
}
// CB01 receipt_observer: right after Gate::record.
inline void observe(uint32_t session, const kja_cb_event& e, const kja_dism::Gate::Receipt& r, const kja_cb_k2& host) {
    if (!cfg.enabled || !kja_dism4_native::runtime.config.enabled || faulted || GetCurrentThreadId() != thread) return;
    if (r.lethal && e.attacker == host.player_id && exact_target(e.target) &&
        (!kja_ragdism07::live || !kja_mdrag13s1::rag01_enabled ||
         !kja_ragdism07::enabled(kja_ragdism07::dismemberFamilies, kja_ragdism07::droid) ||
         !kja_dism13l::saber(e.weapon_class)))
        return;
    if (!kja_dism13l::saber(e.weapon_class)) return;
    queue.observe(cfg, session, e, r, host.player_id, host.area_id, kja_cb::now());
}
// Bridge, after combat_stream.tick: K2-origin receipts whose window closed, then debris.
template <class R> void tick(R& cb, bool paused, bool loading, bool no_world) {
    if (GetCurrentThreadId() != thread) return;
    const auto now = kja_cb::now(), freq = kja_cb::frequency();
    const float dt = last_tick ? float(double(now - last_tick) / double(freq)) : 0;
    last_tick = now;
    const auto& hs = cb.state;
    if (loading || no_world) {
        pending_booms53 = {};
        forget_all();
        return;
    }
    if (hs.area_id == KJA_ITEM_NONE || hs.area_id == 0x7f000000u)
        return; // snapshot gap: keep state, no native call this tick
    if (hs.area_id != scope_area || cb.cursor.session != scope_session) {
        forget_all();
        scope_area = hs.area_id;
        scope_session = cb.cursor.session;
    }
    if (!cfg.enabled || faulted) {
        if (faulted && !debris.empty()) forget_all();
        return;
    }
    step_part_booms53(hs.area_id, cb.cursor.session, paused);
    if (debris_faulted && !debris.empty())
        debris.clear(); // objects self-expire 250 ms after the last refresh; no native call after a fault
    queue.expire(now, freq, cfg, [&](const Pending& p) {
        if (exact_target(p.target) && kja_mdrag13s1::rag01_enabled && !kja_dism13l::saber(p.weapon)) return;
        if (cb.faulted || !(hs.flags & KJA_CB_ENABLED) || !(hs.flags & KJA_CB_DISMEMBER_CAPABLE) ||
            hs.combat_mode != KJA_COMBAT_ACTION || hs.player_id != p.attacker || hs.host_epoch != p.epoch ||
            hs.area_id != p.area || cb.cursor.session != p.session) {
            skip(p.session, p.target, SK_HOST, "-");
            return;
        }
        char model[33]{};
        if (!model_seh(p.target, model)) return;
        const auto* allowed = family(cfg, model);
        if (!allowed || (allowed->saber_only && !kja_dism13l::saber(p.weapon))) return;
        const uint8_t why = consume(cb.cut_gate, p);
        if (why == kja_dism::WHY_CONSUMED) {
            ++stats.ja_first;
            return;
        } // the JA proposal took this receipt
        if (why) {
            ++stats.receipt_refused;
            if (diag && budget(p.session))
                diag("DISMDROID01 receipt refused target=%08x seq=%u reason=%s", p.target, p.sequence,
                     kja_dism::reason_name(why));
            return;
        }
        V normal{0, 0, 1};
        float ax = 0, ay = 0;
        {
            Target t;
            if (read_target_seh(p.target, hs.player_id, t) && t.attacker_ok) {
                ax = t.origin.x - t.attacker.x;
                ay = t.origin.y - t.attacker.y;
                normal = normalize({ax, ay, 0}, {0, 0, 1});
            }
        }
        const auto cut = synth(p, normal);
        uint8_t ledger = 0;
        if (!cb.corpses.add(p.session, hs.area_id, cut, &ledger)) {
            ++cb.cuts_ledger_failed;
            skip(p.session, p.target, SK_LEDGER, "-");
            return;
        }
        ++stats.k2;
        if (diag)
            diag(
                "DISMDROID01 origin=k2 target=%08x gen=%u seq=%u weapon=%s ranged=%d window=%ut lethal_receipt=consumed",
                p.target, p.generation, p.sequence, weapon_name(p.weapon), int(p.ranged), p.ticks);
        accept_guard(p.session, hs, cut, p.weapon, true);
    });
    for (size_t i = 0; i < debris.size();) {
        auto& d = debris[i];
        bool keep = d.area == hs.area_id;
        if (keep && d.fixed) {
            if (!paused) d.life += dt;
            keep = d.life < cfg.emitter_life && move_seh(d.id, kv(d.piece.pos), {0, 0, 1}, false);
            if (!keep && d.life >= cfg.emitter_life) destroy_seh(d.id);
        } else if (keep) {
            float gz = d.piece.pos.z;
            bool ok = true;
            if (!d.piece.resting && !paused) {
                const V n = predict(d.piece, dt, cfg);
                kja_vec3 next{n.x, n.y, d.piece.pos.z + .5f}; // The clamped XY step uses
                ok = ground_seh(hs.player_id, hs.area_id, next, gz);
            }
            keep = step(d.piece, dt, ok, gz, cfg, paused);
            if (!keep)
                destroy_seh(d.id);
            else
                keep = move_seh(d.id, kv(d.piece.pos), kv(facing(d.piece)), true);
        }
        if (keep)
            ++i;
        else
            debris.erase(debris.begin() + std::ptrdiff_t(i));
    }
}
inline void status() {
    if (!diag || !cfg.enabled) return;
    if (!stats.ja && !stats.k2 && !stats.legacy && !queue.observed) return;
    char skips[256]{};
    size_t used = 0;
    for (unsigned i = 0; i < SK_COUNT && used < sizeof(skips); ++i)
        if (stats.skips[i]) {
            const int w = std::snprintf(skips + used, sizeof(skips) - used, "%s%s:%u", used ? "," : "", skip_name(i),
                                        stats.skips[i]);
            if (w < 0) break;
            used += size_t(w);
        }
    diag(
        "DISMDROID01 status ja=%u k2=%u observed=%u ja_first=%u receipt_refused=%u published=%u legacy=%u fx=%u sounds=%u debris=%u live=%u recycled=%u emitters=%u overflow=%u faulted=%d fx_faulted=%d debris_faulted=%d skips=%s",
        stats.ja, stats.k2, queue.observed, stats.ja_first, stats.receipt_refused, stats.published, stats.legacy,
        stats.fx, stats.sounds, stats.debris, unsigned(debris.size()), stats.recycled, stats.emitters, queue.overflow,
        int(faulted), int(fx_faulted), int(debris_faulted), used ? skips : "-");
}
}
