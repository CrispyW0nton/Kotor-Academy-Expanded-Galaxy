#pragma once
// Versioned copy of playdroid_native_PLAYDROID01_v001.h (supersedes it in the bridge; never include both).
// Body/pose/movement code is byte-identical. The droid ability list is now read as FACTS and chosen by the pure
// kja_droidwheel::enumerate (droidwheel_core_DROIDWHEEL01_v001.h), which keeps PLAYDROID01's item rule exactly and adds
// the native feat abilities ([kja] droidwheel_feats, default 1): Droid Trick / Scramble Droid (0x0077A030) and the
// feat-201 stealth toggle (CanActivateStealth 0x0077FE50). Execution goes through
// droidwheel_dispatch_DROIDWHEEL01_v001.h.
#include "../../protocol/kja_playdroid_win_PLAYDROID01_v001.h"
#include "combat_native_CB01_v001.h"
#include "appearance_map_APPEAR01_v001.h"
#include "droidwheel_dispatch_DROIDWHEEL01_v001.h"
#include <cwchar>
#include <cstdlib>
// All public native reads/dispatch are game-thread pinned and SEH guarded. No native pointer is retained. Caller is the
// bridge's existing exact-EXE gate.
namespace kja_playdroid_native {
using kja_cb_native::field;
using namespace kja_playdroid;
inline bool feats = true; // [kja] droidwheel_feats
inline bool enabled = false, faulted = false;
inline DWORD thread = 0;
inline Profile profiles[5]{};
inline Packet sample{};
inline Channel channel;
inline uint32_t epoch = 0, last_player = KJA_ITEM_NONE, last_area = KJA_ITEM_NONE;
struct Exo {
    char* text;
    uint32_t length;
};
inline bool cell(uintptr_t table, int row, const char* column, char* out, size_t cap) {
    out[0] = 0;
    Exo key{const_cast<char*>(column), uint32_t(strlen(column))}, value{};
    bool ok = false;
    __try {
        if (reinterpret_cast<bool(__thiscall*)(uintptr_t, int, const Exo*, Exo*)>(0x71b1d0)(table, row, &key, &value) &&
            value.text) {
            const auto n = strnlen(value.text, cap);
            if (n && n < cap && strcmp(value.text, "****")) {
                memcpy(out, value.text, n);
                out[n] = 0;
                ok = true;
            }
        }
    } __finally {
        reinterpret_cast<void(__thiscall*)(Exo*)>(0x733780)(&value);
    }
    return ok;
}
inline void text_config(const wchar_t* file, const wchar_t* section, const wchar_t* key, char* out, int cap) {
    wchar_t w[256]{};
    GetPrivateProfileStringW(section, key, L"", w, 256, file);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, out, cap, nullptr, nullptr);
}
inline float number(const wchar_t* file, const wchar_t* section, const wchar_t* key) {
    wchar_t w[64]{};
    GetPrivateProfileStringW(section, key, L"", w, 64, file);
    wchar_t* end = nullptr;
    const float v = wcstof(w, &end);
    return end != w && !*end && std::isfinite(v) ? v : 0.f;
}
inline void configure(const wchar_t* ini, const wchar_t* dir, DWORD owner_thread) {
    thread = owner_thread;
    enabled = GetPrivateProfileIntW(L"kja", L"playdroid01", 0, ini) != 0;
    feats = GetPrivateProfileIntW(L"kja", L"droidwheel_feats", 1, ini) != 0;
    wchar_t path[MAX_PATH];
    swprintf_s(path, L"%s\\kja_playdroid_PLAYDROID01_v001.ini", dir);
    const wchar_t* sections[] = {L"droid_utility", L"droid_assassin", L"droid_protocol", L"droid_mining", L"droid"};
    for (unsigned i = 0; i < 5; ++i) {
        auto& p = profiles[i];
        p.family = i + 1;
        text_config(path, sections[i], L"models", p.models, sizeof(p.models));
        text_config(path, sections[i], L"labels", p.labels, sizeof(p.labels));
        p.height = number(path, sections[i], L"height");
        p.eye = number(path, sections[i], L"eye");
        p.back = number(path, sections[i], L"back");
        p.side = number(path, sections[i], L"side");
        p.turn_deg = number(path, sections[i], L"turn_deg");
    }
}
inline bool ready() {
    return enabled && !faulted && thread && GetCurrentThreadId() == thread;
}
inline bool controlled() {
    return ready() && sample.family != organic && (sample.caps & valid_body);
}
inline void read_unsafe(const kja_loadout& gear, const char* module, uint64_t qpc, bool world) {
    Packet p;
    p.player = gear.player_id;
    p.revision = gear.revision;
    p.qpc = qpc;
    strncpy_s(p.module, module, 31);
    const auto s = kja_cb_native::server(), c = world && s ? kja_cb_native::creature(s, gear.player_id) : 0;
    if (c && kja_valid_loadout(&gear)) {
        p.area = field<uint32_t>(c, 0x90);
        if (p.area != last_area || p.player != last_player) {
            ++epoch;
            if (!epoch) ++epoch;
            last_area = p.area;
            last_player = p.player;
        }
        p.epoch = epoch;
        const auto rules = *reinterpret_cast<uintptr_t*>(0xa1b4d0), arrays = rules ? field<uintptr_t>(rules, 0x130) : 0;
        const auto table = arrays ? field<uintptr_t>(arrays, 0x10) : 0;
        const unsigned row = field<uint16_t>(c, 0x1184);
        char model[128]{}, label[128]{}, type[16]{};
        if (table) {
            cell(table, row, "label", label, sizeof(label));
            cell(table, row, "modeltype", type, sizeof(type));
            cell(table, row, type[0] == 'B' || type[0] == 'b' ? "modela" : "race", model, sizeof(model));
        }
        if (kja_appear::active()) {
            const auto cc = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x58ae90)(c);
            const auto visual = cc ? field<uintptr_t>(cc, 0x68) : 0, gob = visual ? field<uintptr_t>(visual, 0xb8) : 0;
            kja_appear::NativeFacts facts{};
            if (!kja_appear::native_facts(c, gob, facts)) {
                sample = p;
                return;
            }
            strcpy_s(model, facts.model); // actual body; P_AttonH is never this Gob
        }
        p.family = classify(profiles, 5, model, label);
        if (p.family) {
            const auto& cfg = profiles[p.family - 1];
            const auto path = field<uintptr_t>(c, 0x380);
            p.radius = path ? field<float>(path, 8) : 0;
            p.height = cfg.height;
            p.eye = cfg.eye;
            p.back = cfg.back;
            p.side = cfg.side;
            // GetWalkRate/GetRunRate already include GetMovementRateFactor(c,1); do not multiply twice in JA.
            p.walk = reinterpret_cast<float(__thiscall*)(uintptr_t)>(0x575df0)(c) * .001f;
            p.run = reinterpret_cast<float(__thiscall*)(uintptr_t)>(0x576100)(c) * .001f;
            const auto stats = field<uintptr_t>(c, 0x1198);
            if (field<uint8_t>(c, 0x511) && stats &&
                !reinterpret_cast<int(__thiscall*)(uintptr_t, uint16_t)>(0x6b83f0)(stats, 197))
                p.run = p.walk;
            const float factor = reinterpret_cast<float(__thiscall*)(uintptr_t, int)>(0x576610)(c, 1);
            p.turn = cfg.turn_deg * (3.14159265358979323846f / 180.f) * factor;
            p.caps = capabilities(p.family); // No verified native droid jump ability exists; grant none by inference.
            if (!valid(p, qpc, 1000, gear, module)) p.caps = 0;
        }
    } else {
        last_area = last_player = KJA_ITEM_NONE;
        ++epoch;
    }
    sample = p;
}
inline void tick(const kja_loadout& gear, const char* module, uint64_t qpc, bool world) {
    if (!ready()) {
        sample = {};
        return;
    }
    __try {
        read_unsafe(gear, module, qpc, world);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        sample = {};
    }
    if (channel.open(true, GetTickCount64())) channel.write(sample);
}
inline bool label_of(uint32_t spell, char* label, size_t cap) {
    const auto rules = *reinterpret_cast<uintptr_t*>(0xa1b4d0), arrays = rules ? field<uintptr_t>(rules, 0x130) : 0;
    const auto table = arrays ? field<uintptr_t>(arrays, 0xf8) : 0;
    return table && cell(table, int(spell), "label", label, cap);
}
inline bool item_row(uint32_t spell, char* label, size_t cap) {
    // Native inventory usability still decides entitlement. Do not include unrelated plot/mod tools.
    return label_of(spell, label, cap) && kja_droidwheel::admitted(label);
}
inline uintptr_t spell_row(uint32_t spell) {
    const auto rules = *reinterpret_cast<uintptr_t*>(0xa1b4d0), spells = rules ? field<uintptr_t>(rules, 0x104) : 0;
    return spells ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x6c1450)(spells, spell) : 0;
}
inline uintptr_t base_of(uintptr_t it) {
    return it ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x6d6e30)(it) : 0;
}
inline void item_icon(uintptr_t it, char (&icon)[16]) {
    char tmp[32]{};
    reinterpret_cast<void*(__thiscall*)(uintptr_t, char*)>(0x615cc0)(it, tmp);
    kja_droidwheel::set_icon(icon, tmp);
}
// One item's facts. Native getters are called only where PLAYDROID01 called them: uses/row only for an admitted
// CastSpell property, CanUse (0x5D2F80) and GetIcon (0x615CC0) only when an admitted property needs them.
inline void read_item_fact(uintptr_t c, uintptr_t it, kja_droidwheel::ItemFact& f) {
    f.id = field<uint32_t>(it, 0x14);
    const auto base = base_of(it);
    f.itemtype = base ? field<uint8_t>(base, 0xac) : 0;
    f.base_slots = base ? field<uint32_t>(base, 4) : 0;
    f.upgrades = field<uint32_t>(it, 0x2d4);
    bool needs_use = false, needs_icon = false;
    for (unsigned p = 0; p < 256; ++p) {
        const auto prop = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x604260)(it, int(p));
        if (!prop) break;
        kja_droidwheel::PropertyFact pf;
        pf.type = field<uint16_t>(prop, 0);
        if (pf.type == 10) {
            pf.spell = field<uint16_t>(prop, 2);
            const auto row = item_row(pf.spell, pf.label, sizeof(pf.label)) ? spell_row(pf.spell) : 0;
            if (row) {
                pf.row = true;
                pf.charged = field<uint8_t>(prop, 12) != 0;
                pf.subtype = field<uint8_t>(prop, 17);
                pf.cost_kind = field<uint16_t>(prop, 6);
                pf.hostile = field<int>(row, 0x154);
                memcpy(pf.spell_icon, reinterpret_cast<const void*>(row + 0x14), 16);
                pf.uses = reinterpret_cast<uint16_t(__thiscall*)(uintptr_t, uint8_t)>(0x603b50)(it, uint8_t(p));
                needs_use |= pf.charged && (pf.subtype == 255 || (f.upgrades & (1u << (pf.subtype & 31))));
                needs_icon |= !pf.spell_icon[0];
            }
        }
        f.props.push_back(pf);
    }
    if (needs_use)
        f.can_use = reinterpret_cast<bool(__thiscall*)(uintptr_t, uintptr_t, int, int)>(0x5d2f80)(c, it, 0, 0) != 0;
    if (needs_icon) item_icon(it, f.icon);
}
// feat.2da record via CSWRules::GetValidFeatRecord 0x006A20F0 (ret 4); icon ResRef at +0x18.
inline uintptr_t feat_record(uint16_t feat) {
    const auto rules = *reinterpret_cast<uintptr_t*>(0xa1b4d0);
    return rules ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x6a20f0)(rules, feat) : 0;
}
inline void read_feat(uintptr_t stats, uint16_t feat, kja_droidwheel::FeatFact& f) {
    f.has = reinterpret_cast<int(__thiscall*)(uintptr_t, uint16_t)>(0x6b83f0)(stats, feat) != 0;
    if (f.has) {
        const auto rec = feat_record(feat);
        if (rec)
            kja_droidwheel::set_icon(f.icon, reinterpret_cast<const char*>(rec + 0x18));
        else
            f.has = false;
    }
}
// Native feat name, as the native menu labels the confusion action
// 0x0077A150..0x0077A157: ECX = feat record). Feat 234 is "Droid Trick" although its spell row 201 reads "Scramble Droid".
inline bool feat_name(uint16_t feat, char* dst, size_t cap) {
    dst[0] = 0;
    struct Exo2 {
        char* p;
        uint32_t n;
    };
    Exo2 s{};
    __try {
        __try {
            const auto rec = feat_record(feat);
            if (rec) {
                reinterpret_cast<Exo2*(__thiscall*)(uintptr_t, Exo2*)>(0x6d6fe0)(rec, &s);
                if (s.p) {
                    const size_t n = strnlen(s.p, cap - 1);
                    memcpy(dst, s.p, n);
                    dst[n] = 0;
                }
            }
        } __finally {
            reinterpret_cast<void(__thiscall*)(Exo2*)>(0x733780)(&s);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        dst[0] = 0;
        return false;
    }
    return dst[0] != 0;
}
// Global 000_Droid_Conf_Active exactly as 0x0077A06F..0x0077A0A1 reads it: CExoString 0x733570, table = server app
// 0x0051C890 (ret 0), CSWGlobalVariableTable::GetValueNumber 0x00654860 (ret 8: name, out byte).
inline bool droid_confusion_active() {
    Exo name{};
    int value = 0;
    __try {
        reinterpret_cast<void(__thiscall*)(Exo*, const char*)>(0x733570)(&name, "000_Droid_Conf_Active");
        const auto app = kja_cb_native::server();
        const auto table = app ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x51c890)(app) : 0;
        if (table) reinterpret_cast<int(__thiscall*)(uintptr_t, Exo*, int*)>(0x654860)(table, &name, &value);
    } __finally {
        reinterpret_cast<void(__thiscall*)(Exo*)>(0x733780)(&name);
    }
    return int8_t(value & 0xff) != 0;
}
inline bool facts_unsafe(uint32_t pid, kja_droidwheel::Facts& f) {
    const auto s = kja_cb_native::server(), c = s ? kja_cb_native::creature(s, pid) : 0;
    if (!c || field<uint32_t>(c, 0x90) != sample.area || pid != sample.player) return false;
    const auto inv = field<uintptr_t>(c, 0x1150);
    using Slot = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
    for (unsigned i = 0; inv && i < 20; ++i) {
        const auto it = reinterpret_cast<Slot>(0x6d0620)(inv, 1u << i);
        if (it) {
            kja_droidwheel::ItemFact x;
            read_item_fact(c, it, x);
            f.equipped.push_back(std::move(x));
        }
    }
    const auto cc = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x58ae90)(c);
    f.client = cc != 0;
    bool stealth_item = false;
    for (const uint32_t slot : {0x400u, 0x20000u}) {
        const auto it = inv ? reinterpret_cast<Slot>(0x6d0620)(inv, slot) : 0;
        const auto base = base_of(it);
        if (!base || field<uint8_t>(base, 0xac) != 44) continue; // native CanActivateStealth category
        kja_droidwheel::ItemFact x;
        x.id = field<uint32_t>(it, 0x14);
        x.itemtype = 44;
        x.base_slots = field<uint32_t>(base, 4);
        item_icon(it, x.icon);
        f.stealth_slots.push_back(std::move(x));
        stealth_item = true;
    }
    const auto stats = field<uintptr_t>(c, 0x1198);
    if (feats && stats) {
        read_feat(stats, kja_droidwheel::feat_cloak, f.cloak);
        read_feat(stats, kja_droidwheel::feat_droid_trick, f.droid_trick);
        read_feat(stats, kja_droidwheel::feat_scramble, f.scramble);
        if (f.scramble.has) f.confusion_active = droid_confusion_active();
    }
    f.stealth_on = field<uint8_t>(c, 0x511) == 1;
    f.stealth_blocked = field<int>(c, 0x520) != 0;
    if (cc && !f.stealth_on && (stealth_item || f.cloak.has))
        f.can_stealth = reinterpret_cast<int(__thiscall*)(uintptr_t)>(0x77fe50)(cc) != 0;
    const auto repo = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x58a2c0)(c, 1);
    const int count = repo ? field<int>(repo, 0x10) : 0;
    if (count < 0 || count > 4096) return false;
    for (int i = 0; i < count && f.repository.size() < 256; ++i) {
        const auto it = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x606100)(repo, i);
        const auto base = base_of(it);
        if (base && field<uint32_t>(base, 4) == 0) {
            kja_droidwheel::ItemFact x;
            read_item_fact(c, it, x);
            f.repository.push_back(std::move(x));
        }
    }
    return true;
}
inline bool collect_unsafe(uint32_t pid, std::vector<Item>& out) {
    kja_droidwheel::Facts f;
    if (!facts_unsafe(pid, f)) return false;
    kja_droidwheel::Options o;
    o.feats = feats;
    out = kja_droidwheel::enumerate(f, o);
    return true;
}
inline bool collect(uint32_t pid, std::vector<Item>& out) {
    if (!controlled()) return true;
    __try {
        return collect_unsafe(pid, out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool current(uint32_t pid, const Item& wanted, Item& fresh) {
    // Walk the current equipped/shared inventories; a removed/transferred/replaced item cannot cast.
    std::vector<Item> candidates;
    if (!collect(pid, candidates)) return false;
    for (const auto& i : candidates)
        if (same_source(wanted, i)) {
            fresh = i;
            fresh.key = wanted.key;
            return true;
        }
    return false;
}
inline bool dispatch(uint32_t pid, uint32_t aid, const Item& item, uint32_t target) {
    if (!controlled() || pid != sample.player || aid != sample.area) return false;
    __try {
        const auto s = kja_cb_native::server(), c = s ? kja_cb_native::creature(s, pid) : 0;
        if (!c || field<uint32_t>(c, 0x90) != aid) return false;
        if (reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(s) != pid) return false;
        // Direct native action chains (round-queue action 0x3f is blocked by Live combat); see the dispatch header.
        return kja_droidwheel_exec::execute(c, item, target);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}
inline void animate(const kja_ja_block& j, bool active, bool pose_mapped, bool busy) {
    if (!controlled() || !active || pose_mapped || busy) return;
    __try {
        const auto s = kja_cb_native::server(), c = s ? kja_cb_native::creature(s, sample.player) : 0;
        if (!c || field<uint32_t>(c, 0x90) != sample.area) return;
        const uint32_t old = field<uint32_t>(c, 0xd8);
        if (old != 10000 && old != 10001 && old != 10002 && old != 10003 && old != 10004)
            return; // native casts/death/hit reactions keep their owner
        const float speed = std::sqrt(j.velocity_k2.x * j.velocity_k2.x + j.velocity_k2.y * j.velocity_k2.y);
        const uint32_t next = speed < .05f ? reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x56d6a0)(c)
                              : speed <= sample.walk * 1.1f ? 10002u
                                                            : 10004u;
        if (old != next) reinterpret_cast<void(__thiscall*)(uintptr_t, uint32_t)>(0x56d350)(c, next);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
}
}
