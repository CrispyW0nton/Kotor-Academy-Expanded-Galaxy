#pragma once
// Brain=standoff label=Creature_Borhek model=c_borhek known=0 melee_ok=0 reason=model_not_in_table`, `ENEMYAI08
// uncovered template=kja_s2_borhek... Reason=no_melee_anim`; the [general] creature_owned_labels globs
// Creature_*_KJA*,KJA_Creature_* never matched "Creature_Borhek", and [override.c_kjabor] names the retired model). A
// label or a model alone is not enough. [kja] dm01_exact13m=1 (default); One log line per exempted id. K2 bridge side.
// Included by enemy_brain_ENEMYAI05_v003.h (before kja_eai05_k2) and used by enemy_runtime_ENEMY01_v002.h and
// bridge_v004.cpp. Game thread only. Pure decisions: protocol/kja_capability_DROIDMELEE01_v001.h. [kja]
// capability=<file> (relative = beside kja_bridge.ini). Absent, empty, missing, unreadable or a bad file = gate OFF.
// Rollback = remove the key. Owns.
//   * the verdict per body: model = appearance.2da 'race' (else 'modela') of row creature+0x1184 (the same 2DA read as
//     DROID01/APPEAR01), melee_ok(model) from the table, route = right-hand class / creature-weapon slots /
//     unarmed_route.
//   * G0 input: Facts.melee_live for kja_eai05_cfg::decide (ENEMYAI05) and the legacy profile refusal (ENEMYAI05 off).
//   * the grant capability bits (ENEMYAI05 extension word: cap, noanim, floor vs the player, standoff) + one log line
//     per grant.
//   * G3: refuse K2 QueueAttackActions / suppress the combat round of an unowned, non-party non-humanoid with
//     melee_ok_live=0 and no ranged hand (memo per id, 2 s; first refusal per id logged).
//   * G2: the ingest clamp of owned non-humanoid feet against the player and party members (hard guarantee).
// Native reads (all under SEH): appearance.2da cell 0x0071B1D0 on rules(0xA1B4D0)+0x130 -> +0x10 (C, DROID01 label).
//   inventory GetSlot 0x006D0620 on creature+0x1150 for 0x4000/0x8000/0x10000 (C, ENEMYAI05 items).
//   appearance.2da 'hitradius'.
#include "../../protocol/kja_capability_DROIDMELEE01_v001.h"
#include "../../protocol/kja_brain_ENEMYAI05_v002.h"
#include "../../protocol/kja_enemy_config_ENEMY01_v002.h"
#include "enemy_native_ENEMY01_v002.h"
#include "droid_native_DROID01_v001.h"
#include "playdroid_native_DROIDWHEEL01_v001.h" // the bridge never includes PLAYDROID01 beside it
#include "companion_native_COMP01a_v001.h"
#include <cstdio>

namespace kja_dm01_k2 {
namespace nat = kja_enemy_native;
using kja_cb_native::field;
inline unsigned hand_of(uint32_t weapon_class) {
    if (weapon_class == KJA_W_NONE) return kja_dm01::HAND_NONE;
    return weapon_class >= KJA_W_PISTOL && weapon_class <= KJA_W_HEAVY ? kja_dm01::HAND_RANGED : kja_dm01::HAND_MELEE;
}
inline uintptr_t appearance_table() {
    __try {
        const uintptr_t rules = *reinterpret_cast<uintptr_t*>(0xa1b4d0),
                        arrays = rules ? field<uintptr_t>(rules, 0x130) : 0;
        return arrays ? field<uintptr_t>(arrays, 0x10) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
inline int appearance_row(uintptr_t c) {
    __try {
        return c ? int(field<uint16_t>(c, 0x1184)) : -1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
inline bool cell(uintptr_t c, const char* column, char* out, size_t cap) {
    out[0] = 0;
    const uintptr_t t = appearance_table();
    const int row = appearance_row(c);
    if (!t || row < 0) return false;
    __try {
        return kja_playdroid_native::cell(t, row, column, out, cap);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out[0] = 0;
        return false;
    }
}
// The body's model resref (2DA 'race' for F/L/S model types, 'modela' for B types).
inline bool model_of(uintptr_t c, char (&out)[33]) {
    return cell(c, "race", out, sizeof out) || cell(c, "modela", out, sizeof out);
}
inline float hitradius(uintptr_t c) {
    char v[32]{};
    if (!cell(c, "hitradius", v, sizeof v)) return kja_dm01::DefaultHitRadiusM;
    return kja_dm01::sane_radius(float(atof(v)));
}
inline uint32_t slot_item(uintptr_t inv, uint32_t s) {
    using GetSlot = uintptr_t(__thiscall*)(void*, uint32_t);
    return reinterpret_cast<GetSlot>(0x006d0620)(reinterpret_cast<void*>(inv), s) != 0;
}
inline uint32_t id_of(uintptr_t c) {
    __try {
        return c ? *reinterpret_cast<uint32_t*>(c + 4) : KJA_ITEM_NONE;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return KJA_ITEM_NONE;
    }
}
inline bool natural_of(uintptr_t c) {
    __try {
        const uintptr_t inv = c ? field<uintptr_t>(c, 0x1150) : 0;
        if (!inv) return false;
        return slot_item(inv, 0x4000) || slot_item(inv, 0x8000) || slot_item(inv, 0x10000);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
struct Rt {
    bool on = false;
    kja_dm01::Config cfg{};
    void (*log)(const char*, ...) = nullptr;
    uint32_t native_refused = 0, rounds_suppressed = 0, contact_clamped = 0, legacy_refusals = 0, tagged = 0,
             noanim_grants = 0, standoff_grants = 0;
    uint32_t exempt_grants = 0; // v016final: grants of CREATURE02-owned bodies (gate not applied)
    bool exact13m = true;
    mutable uint32_t exact_seen[16]{};
    mutable int exact_next = 0;
    mutable uint32_t exact_hits = 0;
    // The exact CREATURE02 Borhek identity (label AND tag AND model). Values only, no pointer kept.
    bool exact_owned(uintptr_t c, const char* label, const char* model) const {
        if (!exact13m || !c || !label || !model || !kja_dm01::ieq(label, "Creature_Borhek") ||
            !kja_dm01::ieq(model, "c_borhek"))
            return false;
        const uint32_t id = id_of(c);
        if (id == KJA_ITEM_NONE) return false;
        char t[32]{};
        kja_companion_native::tag(id, t);
        if (!kja_dm01::ieq(t, "KJA_S2_OWNED")) return false;
        bool seen = false;
        for (uint32_t s : exact_seen) seen = seen || s == id;
        if (!seen) {
            exact_seen[exact_next] = id;
            exact_next = (exact_next + 1) % 16;
            ++exact_hits;
            if (log)
                log("DROIDMELEE01 exempt13m id=%08x label=%s tag=%s model=%s exempt=creature_owned_exact (CREATURE02 Borhek; no standoff kit)",
                    id, label, t, model);
        }
        return true;
    }
    struct Memo {
        uint32_t id = 0, right = 0, left = 0;
        uint64_t until = 0;
        bool refuse = false, logged = false;
    };
    Memo memo[32]{};
    int memo_next = 0;
    struct Seen {
        uint32_t id = 0;
    };
    Seen legacy_seen[16]{};
    int legacy_next = 0;
    struct SlotDm {
        uint32_t id = 0, epoch = 0, clamped = 0;
        bool nonhuman = false;
        float hr = kja_dm01::DefaultHitRadiusM;
        uint64_t log_ms = 0;
    };
    SlotDm slot[KJA_NPC_SLOTS]{};
    struct Hr {
        uint32_t id = 0;
        float r = 0.f;
        uint64_t until = 0;
    };
    Hr hr_cache[16]{};
    int hr_next = 0;
    static uint64_t ms() { return GetTickCount64(); }
    void configure(const wchar_t* ini, const wchar_t* dir, void (*logger)(const char*, ...)) {
        log = logger;
        on = false;
        cfg = kja_dm01::Config{};
        exact13m = GetPrivateProfileIntW(L"kja", L"dm01_exact13m", 1, ini) != 0;
        for (auto& s : exact_seen) s = 0;
        native_refused = rounds_suppressed = contact_clamped = legacy_refusals = tagged = noanim_grants =
            standoff_grants = exempt_grants = 0;
        for (auto& m : memo) m = Memo{};
        for (auto& s : slot) s = SlotDm{};
        for (auto& h : hr_cache) h = Hr{};
        for (auto& l : legacy_seen) l = Seen{};
        wchar_t name[MAX_PATH]{}, path[MAX_PATH]{};
        GetPrivateProfileStringW(L"kja", L"capability", L"", name, MAX_PATH, ini);
        const char* state = "off";
        if (name[0]) {
            const bool absolute = (name[0] && name[1] == L':') || (name[0] == L'\\' && name[1] == L'\\');
            if (absolute)
                wcsncpy_s(path, name, _TRUNCATE);
            else
                swprintf_s(path, L"%s\\%s", dir ? dir : L".", name);
            FILE* f = nullptr;
            if (_wfopen_s(&f, path, L"rb") || !f)
                state = "missing";
            else {
                static char text[65536];
                const size_t n = fread(text, 1, sizeof(text) - 1, f);
                fclose(f);
                text[n] = 0;
                const bool ok = kja_dm01::parse(text, cfg);
                state = ok ? (cfg.enabled ? "ok" : "disabled") : "bad";
                on = ok && cfg.enabled;
            }
        }
        int mo = 0;
        for (int k = 0; k < cfg.ncaps; ++k) mo += cfg.caps[k].melee_ok;
        if (log)
            log("DROIDMELEE01 config state=%s on=%d models=%d melee_ok_models=%d unarmed_route=%d margin=%.2f standoff_min=%.2f native_gate=%d clamp=%d legacy=%d ja_floor=%d unknown=%u bad=%u file=%ls%s%s",
                state, int(on), cfg.ncaps, mo, int(cfg.unarmed_route), double(cfg.contact_margin_m),
                double(cfg.standoff_min_m), int(cfg.native_melee_gate), int(cfg.contact_clamp), int(cfg.legacy_gate),
                int(cfg.ja_floor), cfg.unknown_keys, cfg.bad_values, path[0] ? path : L"none",
                cfg.diag[0] ? " diag: " : "", cfg.diag);
        if (log && on)
            log("DROIDMELEE01 creature_owned models=%d labels=%s exact13m=%d (Creature_Borhek+KJA_S2_OWNED+c_borhek) (v016final: CREATURE02 bodies are gate-exempt)",
                kja_dm01::creature_owned_models(cfg), cfg.creature_owned_labels[0] ? cfg.creature_owned_labels : "-",
                int(exact13m));
        if (!on) cfg.enabled = false;
    }
    // The verdict for one body (live facts; no cache: callers cache).
    kja_dm01::Verdict verdict(uintptr_t c, const char* label, const kja_loadout& load, char (&model)[33]) const {
        model[0] = 0;
        if (!on) return kja_dm01::Verdict{};
        const bool natural = natural_of(c);
        if (!kja_dm01::nonhumanoid(cfg, label, natural)) {
            kja_dm01::Verdict v;
            v.gate = true;
            return v;
        }
        model_of(c, model);
        if (exact_owned(c, label, model)) {
            kja_dm01::Verdict v;
            v.gate = true;
            v.exempt = true;
            return v;
        } // Same verdict as the glob exemption
        return kja_dm01::judge(cfg, label, model, hand_of(load.right.weapon_class), natural);
    }
    // G0 input for kja_eai05_cfg::Facts.melee_live: -1 gate off or humanoid, 0 not allowed, 1 allowed.
    int melee_live(uintptr_t c, const char* label, const kja_loadout& load) const {
        if (!on) return -1;
        char model[33];
        const kja_dm01::Verdict v = verdict(c, label, load, model);
        return !v.nonhumanoid ? -1 : v.live ? 1 : 0;
    }
    float hr_of(uint32_t id) {
        const uint64_t now = ms();
        for (const auto& h : hr_cache)
            if (h.id == id && h.id && now < h.until) return h.r; // 10 s: a body swap re-reads
        const float r = hitradius(nat::creature(id));
        for (auto& h : hr_cache)
            if (h.id == id) h = Hr{};
        hr_cache[hr_next] = {id, r, now + 10000};
        hr_next = (hr_next + 1) % 16;
        return r;
    }
    // Grant capability bits (non-humanoid hostile grants only; humanoids stay byte-identical). Returns the verdict.
    kja_dm01::Verdict tag(int i, kja_npc_grant& g, uint32_t id, const char* label, const kja_loadout& load,
                          uint32_t player, const char* path, int brain) {
        if (!on) return kja_dm01::Verdict{};
        const uintptr_t c = nat::creature(id);
        char model[33]{};
        const kja_dm01::Verdict v = verdict(c, label ? label : "", load, model);
        if (v.exempt) {
            ++exempt_grants; // v016final: CREATURE02 owns it; one line per grant, no capability bits (humanoid path)
            if (log)
                log("DROIDMELEE01 grant slot=%d id=%08x path=%s label=%s model=%s exempt=creature_owned (gate not applied)",
                    i, id, path, label ? label : "", model[0] ? model : "-");
        }
        if (!v.nonhumanoid) return v;
        const float hs = hitradius(c), hp = player != KJA_ITEM_NONE ? hr_of(player) : kja_dm01::DefaultHitRadiusM;
        const float floor = kja_dm01::floor_m(hs, hp, cfg.contact_margin_m),
                    smin = kja_dm01::standoff_min(floor, cfg.standoff_min_m);
        kja_eai05::Ext x = kja_eai05::ext_unpack(g.profile_id);
        if (!kja_eai05::ext_tagged(g.profile_id)) x.profile = g.profile_id & 255u;
        x.cap = true;
        x.noanim = !v.live;
        x.floor_q = cfg.ja_floor ? kja_dm01::floor_q(floor) : 0u;
        x.standoff_k = kja_dm01::standoff_k(cfg.standoff_min_m);
        g.profile_id = kja_eai05::ext_pack(x);
        ++tagged;
        if (x.noanim) ++noanim_grants;
        if (brain == int(kja_eai05::B_STANDOFF)) ++standoff_grants;
        if (i >= 0 && i < int(KJA_NPC_SLOTS)) {
            SlotDm& s = slot[i];
            s = SlotDm{};
            s.id = id;
            s.epoch = g.owner_epoch;
            s.nonhuman = true;
            s.hr = hs;
        }
        if (log) {
            char st[96];
            kja_dm01::strike_text(v.cap, st, sizeof st);
            log("DROIDMELEE01 grant slot=%d id=%08x path=%s brain=%s label=%s model=%s known=%d melee_ok=%d route=%d melee_live=%d strike=%s hitradius=%.2f floor=%.2f standoff_min=%.2f reason=%s",
                i, id, path, brain > 0 ? kja_eai05::brain_name(unsigned(brain)) : "-", label ? label : "",
                model[0] ? model : "-", int(v.known), int(v.melee_ok), int(v.route), int(v.live), st, double(hs),
                double(floor), double(smin),
                v.live        ? "melee_allowed"
                : !v.known    ? "model_not_in_table"
                : !v.melee_ok ? "no_melee_anim"
                              : "no_melee_route");
        }
        return v;
    }
    // G3 (L1/L2): an unowned, non-party non-humanoid with melee_ok_live=0 and no ranged hand never queues a K2
    // attack/round.
    bool native_melee_refused(uintptr_t c, uint32_t player, const kja_cb_k2* cb, bool round) {
        if (!on || !cfg.native_melee_gate || !c) return false;
        const uint32_t id = id_of(c);
        if (id == KJA_ITEM_NONE || id == player) return false;
        kja_loadout load{};
        if (!nat::loadout(id, load)) return false;
        const uint64_t now = ms();
        Memo* m = nullptr;
        for (auto& x : memo)
            if (x.id == id && x.right == load.right.object_id && x.left == load.left.object_id && now < x.until) {
                m = &x;
                break;
            }
        if (!m) {
            Memo fresh{};
            fresh.id = id;
            fresh.right = load.right.object_id;
            fresh.left = load.left.object_id;
            fresh.until = now + 2000;
            bool party = kja_companion_native::member(id);
            if (cb && !party)
                if (const kja_cb_entity* e = kja_npc_core::snapshot_entity(*cb, id))
                    party = (e->flags & 4u) != 0; // 4u = kja_companion::Party
            const bool ranged = hand_of(load.right.weapon_class) == kja_dm01::HAND_RANGED ||
                                hand_of(load.left.weapon_class) == kja_dm01::HAND_RANGED;
            char label[128]{}, model[33]{};
            kja_dm01::Verdict v{};
            if (!party && !ranged) {
                kja_droid_native::appearance_label(c, label);
                v = verdict(c, label, load, model);
            }
            fresh.refuse = kja_dm01::native_refuse(v, party, ranged);
            // keep the logged flag of an expired entry for the same id (first refusal per id only)
            for (auto& x : memo)
                if (x.id == id) {
                    fresh.logged = x.logged;
                    x = Memo{};
                }
            memo[memo_next] = fresh;
            m = &memo[memo_next];
            memo_next = (memo_next + 1) % 32;
            if (fresh.refuse && !fresh.logged && log) {
                m->logged = true;
                log("DROIDMELEE01 native_melee_refused id=%08x label=%s model=%s known=%d melee_ok=%d route=%d via=%s",
                    id, label, model[0] ? model : "-", int(v.known), int(v.melee_ok), int(v.route),
                    round ? "round" : "attack");
            }
        }
        if (m->refuse) {
            if (round)
                ++rounds_suppressed;
            else
                ++native_refused;
        }
        return m->refuse;
    }
    // Legacy selection (ENEMYAI05 off): a humanoid melee profile without appearance= never takes a non-humanoid
    // melee_ok_live=0 body (it then stays with K2, where G3 keeps it out of melee).
    bool legacy_refused(uint32_t id, const char* label, const kja_enemy_cfg::Profile& p, const kja_loadout& load) {
        if (!on || !cfg.legacy_gate || !p.melee || p.appearance[0]) return false;
        char model[33];
        const kja_dm01::Verdict v = verdict(nat::creature(id), label, load, model);
        if (!kja_dm01::legacy_refuse(v, p.melee, p.appearance[0] != 0)) return false;
        ++legacy_refusals;
        bool seen = false;
        for (const auto& s : legacy_seen) seen = seen || s.id == id;
        if (!seen) {
            legacy_seen[legacy_next].id = id;
            legacy_next = (legacy_next + 1) % 16;
            if (log)
                log("DROIDMELEE01 legacy_refused id=%08x label=%s model=%s profile=%s melee_ok=%d route=%d (K2 keeps it; native gate applies)",
                    id, label, model[0] ? model : "-", p.name, int(v.melee_ok), int(v.route));
        }
        return true;
    }
    // G2: owned non-humanoid feet that came closer and ended inside the floor around the player or a party member are
    // projected onto the floor circle. Returns true when nf changed.
    bool clamp(int i, uint32_t id, uint32_t epoch, const char* label, bool ally, const kja_vec3& old, kja_vec3& nf,
               const kja_cb_k2& cb, uint32_t player) {
        if (!on || !cfg.contact_clamp || ally || i < 0 || i >= int(KJA_NPC_SLOTS)) return false;
        SlotDm& s = slot[i];
        if (s.id != id || s.epoch != epoch) {
            s = SlotDm{};
            s.id = id;
            s.epoch = epoch;
            s.nonhuman = kja_dm01::nonhumanoid(cfg, label);
            if (s.nonhuman) {
                char model[33]{};
                model_of(nat::creature(id), model);
                if (kja_dm01::creature_owned(cfg, label, model) || exact_owned(nat::creature(id), label, model))
                    s.nonhuman = false;
            } // v016final: exempt (+DM13M exact)
            s.hr = s.nonhuman ? hitradius(nat::creature(id)) : 0.f;
        }
        if (!s.nonhuman) return false;
        bool changed = false, player_seen = false;
        float before = 0.f, after = 0.f, fl = 0.f;
        uint32_t who = KJA_ITEM_NONE;
        auto one = [&](uint32_t tid, const kja_vec3& t) {
            const float floor = kja_dm01::floor_m(s.hr, hr_of(tid), cfg.contact_margin_m);
            const float bx = nf.x - t.x, by = nf.y - t.y;
            float x = nf.x, y = nf.y;
            if (kja_dm01::radial_clamp(x, y, old.x, old.y, t.x, t.y, floor)) {
                before = std::sqrt(bx * bx + by * by);
                nf.x = x;
                nf.y = y;
                after = floor;
                fl = floor;
                who = tid;
                changed = true;
            }
        };
        const uint32_t n = std::min(cb.entity_count, uint32_t(KJA_CB_ENTITIES));
        for (uint32_t k = 0; k < n; ++k) {
            const kja_cb_entity& e = cb.entities[k];
            if (!kja_cb::valid(e) || e.hp <= 0 || e.object_id == id) continue;
            const bool pl = e.object_id == player;
            if (!pl && !(e.flags & 4u)) continue; // 4u = kja_companion::Party
            player_seen = player_seen || pl;
            one(e.object_id, e.feet);
        }
        if (!player_seen && player != KJA_ITEM_NONE) {
            nat::Facts pf{};
            if (nat::facts(player, pf, false) && pf.hp > 0) one(player, pf.feet);
        }
        if (changed) {
            ++contact_clamped;
            ++s.clamped;
            const uint64_t now = ms();
            if (log && (s.clamped == 1 || now - s.log_ms >= 5000)) {
                s.log_ms = now;
                log("DROIDMELEE01 contact_clamp slot=%d id=%08x target=%08x dist=%.2f->%.2f floor=%.2f count=%u", i, id,
                    who, double(before), double(after), double(fl), s.clamped);
            }
        }
        return changed;
    }
    void status() {
        if (!on || !log) return;
        log("DROIDMELEE01 status native_refused=%u rounds_suppressed=%u contact_clamped=%u legacy_refused=%u tagged=%u noanim_grants=%u standoff_grants=%u exempt_grants=%u",
            native_refused, rounds_suppressed, contact_clamped, legacy_refusals, tagged, noanim_grants, standoff_grants,
            exempt_grants);
    }
};
inline Rt rt;
} // namespace kja_dm01_k2
