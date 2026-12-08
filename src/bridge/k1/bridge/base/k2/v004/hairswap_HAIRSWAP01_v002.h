#pragma once
// Cause (13l log + source): the character creator's preview model is a client-only GUI creature whose object id is
// 0x7F000000 (every CCCAM02 frame line: actor=2130706432).
//  - store: a Hairstyle step writes the record and re-runs C4's own attach (no variant: C4 registry release +
//    after_update, no native update) or asks CHARGEN05 for a forced transactional head rebuild (baked/beard variant
//    rows: the C4 resolver swaps the head).
//  - persist: Accept commits the record, Back/cancel reverts it; re-opening Portrait restores the committed style for
//    the same creature; the main creation-screen model keeps it (same creature, or exactly recognised: GUI id,
//    committed row, sex).
//  - hand-off: FinishCharacterGeneration arms {style, exported row, sex}; the first in-world PC server creature with
//    that row and sex (GetIsPC) receives it through the unchanged store (KJA_HS1 + C4 refresh). A save load before that
//    drops it.
//  - diagnostics: one line per creator hair event (store / attach with the failing step / commit / revert / restore /
//    refuse with reason), in-game GUI copies that are 0x7F000000 creatures without a record are named (open question of
//    the investigation).
// Switches ([kja], all default 1, all need hairswap01=1): hairswap01_creator, hairswap01_handoff, hairswap01_diag,
// hairswap01_resource_filter.
//
// Per-head-family hair styles WITHOUT new catalog rows (the CHARGEN05 catalog holds 16,315 of 16,384 appearance rows).
// The saved Appearance_Type keeps selecting the base head (C4 binding). The style is one native CSWSScriptVarTable
// integer "KJA_HS1" on the server creature - the HEADROW01 KJA_HR3 mechanism: it is saved with the creature and copied
// by the HEADROW01 duplicate hook. Routes (hairswap_table): A / AD = a separate hair Gob at kja_hairhook through the
// existing C4 registry (AD models carry a DANGLYMESH that the cloth DLL constrains with head + body capsules); B = the
// C4 resolver loads the baked head variant instead of the base head; C = beard head variant + attached hair. Long
// styles are hidden on shoulder-gear bodies (attached routes). DEFAULT OFF: [kja] hairswap01=1. No VM call, no global,
// no catalog/appearance write.
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdarg>
#include <string>
#include <vector>
#include "headrow01_native_v003.h"
#include "head_attachment_native_v019.h"
#include "chargen_choices_RACE01UI_v001.h"
#include "hairswap_table_HAIRSWAP01_v001.h"
namespace kja_hairswap {
inline bool enabled = false;
inline unsigned refused = 0;
inline constexpr char key[] = "KJA_HS1"; // short private name (as KJA_HR3: avoids SetInt's journal path)
constexpr int version = 0x48000000; // high byte 'H'; low byte = style value 1..63 (0 / absent = the head's own look)
inline int encode(int v) {
    return v > 0 && v < 64 ? version | v : 0;
}
inline int decode(int x) {
    return (x & ~0xff) == version && (x & 0xff) > 0 && (x & 0xff) < 64 ? (x & 0xff) : 0;
}
inline int cmp(const char* a, const char* b) {
    return _stricmp(a, b);
}
inline const Style* find(const char* head, int value) {
    if (!head || !*head || value <= 0) return nullptr;
    unsigned lo = 0, hi = unsigned(sizeof(styles) / sizeof(*styles));
    while (lo < hi) {
        const unsigned mid = (lo + hi) / 2;
        const int c = cmp(styles[mid].head, head);
        if (c < 0 || (c == 0 && styles[mid].value < value))
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < unsigned(sizeof(styles) / sizeof(*styles)) && !cmp(styles[lo].head, head) && styles[lo].value == value
               ? &styles[lo]
               : nullptr;
}
inline std::vector<const Style*> list(const char* head) {
    std::vector<const Style*> out;
    if (!head || !*head) return out;
    for (const auto& s : styles)
        if (!cmp(s.head, head)) out.push_back(&s);
    return out;
}
inline bool gear_body(const char* body) {
    if (!body || !*body) return false;
    for (const auto* g : gear_bodies)
        if (!cmp(g, body)) return true;
    return false;
}
inline bool creator_enabled = true, handoff_enabled = true, diag_enabled = true, resource_filter = true;
using Log = void (*)(const char*);
inline Log report = nullptr;
inline void notef(const char* fmt, ...) {
    if (!report) return;
    char b[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    report(b);
}
inline const char* label_of(const char* head, int v) {
    const Style* s = find(head, v);
    return s ? s->label : (v ? "?" : "Default");
}
inline bool has_styles(const char* head) {
    if (!head || !*head) return false;
    for (const auto& s : styles)
        if (!cmp(s.head, head)) return true;
    return false;
} // POD (SEH callers)
} // namespace kja_hairswap

namespace kja_hairswap_native {
namespace hr = kja_headrow01_native;
namespace gob = kja_head_attachment_native::offline_seam;
inline hr::Exo field{kja_hairswap::key, sizeof(kja_hairswap::key) - 1};
// client (or server) creature -> server creature, exactly as HEADROW01 client_row_raw
inline uintptr_t server_of_raw(uintptr_t who) {
    const auto id = kja_headrow03::server_id(*reinterpret_cast<uint32_t*>(who + 4));
    if (id == 0x7f000000) return 0;
    const auto app = *reinterpret_cast<uintptr_t*>(hr::api.app_slot);
    const auto server = app ? *reinterpret_cast<uintptr_t*>(app + 8) : 0;
    return server ? hr::api.creature(server, id) : 0;
}

// The creator's preview creature (CSWGuiPortraitCharGen +0x68, the CSWGuiMainCharGen creature +0x68) is a client-only
// CSWCCreature with object id 0x7F000000: no server twin, no VarTable. Offsets below are the CHARGEN05 creator-client
// layout (chargen_native namespace creature / stats: +4 id, +0x224 appearance descriptor object, +0x310 stats, stats
// +0x94 Appearance_Type, stats +0x31 gender).
constexpr uint32_t creator_id = 0x7f000000u;
constexpr unsigned cc_id = 4, cc_descriptor = 0x224, cc_stats = 0x310, st_appearance = 0x94, st_sex = 0x31,
                   main_creature = 0x68;
struct Bound {
    uintptr_t creature = 0, stats = 0, descriptor = 0;
    uintptr_t verified_head = 0, tried_head = 0;
};
struct CreatorRecord {
    Bound
        bound[2]{}; // [0] the portrait preview creature, [1] a main-screen model recognised after Accept (if different)
    bool alive = false, has_commit = false, main_noted = false;
    uint8_t sex = 0xff;
    uint16_t committed_row = 0xffff;
    int live = 0, committed = 0; // live = shown now (portrait session); committed = the value of the last Accept
    char head[17]{};             // base head model of the last store
    uint32_t attach_key = 0;
    ULONGLONG next_head_check = 0;
};
inline CreatorRecord creator{};
struct GuiRead {
    uintptr_t creature = 0, stats = 0, descriptor = 0;
    uint32_t id = 0;
    uint16_t row = 0;
    uint8_t sex = 0xff;
    bool ok = false;
};
inline GuiRead read_gui(uintptr_t who) {
    GuiRead g;
    if (!who) return g;
    __try {
        g.creature = who;
        g.id = *reinterpret_cast<uint32_t*>(who + cc_id);
        g.stats = *reinterpret_cast<uintptr_t*>(who + cc_stats);
        g.descriptor = *reinterpret_cast<uintptr_t*>(who + cc_descriptor);
        if (g.stats) {
            g.row = *reinterpret_cast<uint16_t*>(g.stats + st_appearance);
            g.sex = *reinterpret_cast<uint8_t*>(g.stats + st_sex);
        }
        g.ok = g.stats && g.descriptor;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g.ok = false;
    }
    return g;
}
// exact identity: the same object set that was bound (pointer, stats, descriptor) and still the creator GUI id
inline int bound_slot(uintptr_t who) {
    if (!creator.alive || !who) return -1;
    for (int i = 0; i < 2; ++i) {
        const auto& b = creator.bound[i];
        if (!b.creature || b.creature != who) continue;
        const GuiRead g = read_gui(who);
        if (g.ok && g.id == creator_id && g.stats == b.stats && g.descriptor == b.descriptor) return i;
    }
    return -1;
}
inline bool creator_on() {
    return kja_hairswap::enabled && kja_hairswap::creator_enabled;
}
inline void creator_drop(const char* reason) {
    if (!creator.alive) return;
    kja_hairswap::notef("HAIRSWAP01 creator record dropped reason=%s value=%d committed=%d", reason, creator.live,
                        creator.committed);
    creator = CreatorRecord{};
}
// value asks this first: the record answers ONLY for the bound creator creature; everything else takes the unchanged
// server path.
inline bool creator_value(uintptr_t who, int& v) {
    if (!creator_on() || bound_slot(who) < 0) return false;
    v = creator.live;
    return true;
}

inline int value(uintptr_t who) {
    if (!kja_hairswap::enabled || !who) return 0;
    {
        int v = 0;
        if (creator_value(who, v)) return v;
    } // Creator GUI creature (0x7F000000) -> its client-side record
    __try {
        const auto sc = server_of_raw(who);
        return sc ? kja_hairswap::decode(hr::api.get(sc + 0x104, &field)) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++kja_hairswap::refused;
        return 0;
    }
}
// server creature write (chargen preview / finish); refresh = C4's ONE update wrapper (HEADROW01 subscriber), head bit
// only
inline bool store(uintptr_t sc, int v, bool refresh) {
    if (!kja_hairswap::enabled || !sc) return false;
    __try {
        const int want = kja_hairswap::encode(v), now = hr::api.get(sc + 0x104, &field);
        if (now == want) return true;
        if (want)
            hr::api.set(sc + 0x104, &field, want, 0);
        else
            hr::api.erase(sc + 0x104, &field, 1);
        if (hr::api.get(sc + 0x104, &field) != want) {
            ++kja_hairswap::refused;
            return false;
        }
        if (refresh && hr::refresh_subscriber) hr::refresh_subscriber(sc);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++kja_hairswap::refused;
        return false;
    }
}
// HEADROW01 duplicate(target, source): the style travels with the head identity it was chosen for
inline void __cdecl copy(uintptr_t target, uintptr_t source) {
    if (!kja_hairswap::enabled || !target || !source || target == source) return;
    __try {
        const int v = kja_hairswap::decode(hr::api.get(source + 0x104, &field));
        if (v)
            hr::api.set(target + 0x104, &field, kja_hairswap::encode(v), 0);
        else if (kja_hairswap::decode(hr::api.get(target + 0x104, &field)))
            hr::api.erase(target + 0x104, &field, 1);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++kja_hairswap::refused;
    }
}
// body model of the head's attach parent (CAurBehaviorAttach at gob+0x1b4: +0x10 child, +0x14 parent)
inline bool shoulder_gear(uintptr_t head) {
    if (!head) return false;
    __try {
        const auto attach = *reinterpret_cast<uintptr_t*>(head + 0x1b4);
        if (!attach || *reinterpret_cast<uintptr_t*>(attach + 0x10) != head) return false;
        const auto body = *reinterpret_cast<uintptr_t*>(attach + 0x14);
        if (!body || body == head) return false;
        return kja_hairswap::gear_body(gob::model(body));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// C4 resolver: baked style / beard variant replacing the base head model (nullptr = keep the base head)
inline const char* head_variant(uintptr_t who, const char* base) {
    const auto* s = kja_hairswap::find(base, value(who));
    return s && s->variant && *s->variant ? s->variant : nullptr;
}
// C4 after_update: the separate hair Gob for the base head (nullptr = none; long styles hidden on shoulder-gear bodies)
inline const char* attached(uintptr_t who, uintptr_t head, const char* base) {
    const auto* s = kja_hairswap::find(base, value(who));
    if (!s || !s->attach || !*s->attach) return nullptr;
    if (s->variant && *s->variant) {
        const char* actual = gob::model(head);
        if (!actual || _stricmp(actual, s->variant)) return nullptr;
    }
    if (s->long_style && shoulder_gear(head)) return nullptr;
    return s->attach;
}

// reattach = C4's own registry release + after_update on the current head (no native appearance update).
inline void (*reattach)(uintptr_t) = nullptr;
inline bool (*save_loaded)() = nullptr; // FORM02 save-load flag (bridge root); unreadable = loaded
inline bool in_world = false;           // a controlled in-world player exists (handoff_tick)
// The child's attach behaviour links it to the head (read-only proof that the engine accepted the parent).
inline bool linked(uintptr_t child, uintptr_t head) {
    if (!child || !head) return false;
    __try {
        const auto a = *reinterpret_cast<uintptr_t*>(child + 0x1b4);
        return a && *reinterpret_cast<uintptr_t*>(a + 0x10) == child && *reinterpret_cast<uintptr_t*>(a + 0x14) == head;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline uint32_t mix(uint32_t h, uintptr_t v) {
    return (h ^ uint32_t(v)) * 16777619u;
}
inline uint32_t mix_text(uint32_t h, const char* s) {
    if (s)
        for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}
inline const char* safe_model(uintptr_t g) {
    const char* m = g ? gob::model(g) : nullptr;
    return m ? m : "-";
}
inline unsigned game_attach_lines = 0, gui_refuse_lines = 0;
inline uintptr_t gui_refused[16]{};
// Called by C4 after_update whenever a HAIRSWAP01 style decided the hair of this update (carrier = the Gob it tried,
// nullptr = suppressed).
inline void observe(uintptr_t who, uintptr_t head, const char* base, int style, const char* carrier, const char* hook,
                    bool ok, const char* step, uintptr_t child) {
    if (!kja_hairswap::enabled) return;
    const bool link = ok && linked(child, head);
    const int slot = bound_slot(who);
    if (slot >= 0) {
        if (ok) creator.bound[slot].verified_head = head;
        uint32_t k = mix(mix(mix(2166136261u, who), head), uintptr_t(ok) * 2 + link);
        k = mix_text(mix_text(k, carrier), step);
        if (k == creator.attach_key) return;
        creator.attach_key = k;
        const char* why = step;
        if (!carrier) {
            const auto* s = kja_hairswap::find(base, style);
            why = s && s->variant && *s->variant && _stricmp(safe_model(head), s->variant)
                      ? "variant_head_not_loaded"
                      : (s && s->long_style ? "long_style_on_gear_body" : "no_carrier");
        }
        kja_hairswap::notef(
            "HAIRSWAP01 creator attach ok=%d step=%s cc=%08x model=%s head=%s(%08x) style=%d \"%s\" carrier=%s hook=%s linked=%d child_model=%s",
            int(ok), why, unsigned(who), slot ? "main" : "portrait", safe_model(head), unsigned(head), style,
            kja_hairswap::label_of(base, style), carrier ? carrier : "-", hook ? hook : "-", int(link),
            ok ? safe_model(child) : "-");
        return;
    }
    if (!kja_hairswap::diag_enabled || game_attach_lines >= 32) return;
    ++game_attach_lines;
    uint32_t id = 0;
    __try {
        id = *reinterpret_cast<uint32_t*>(who + 4);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        id = 0;
    }
    kja_hairswap::notef("HAIRSWAP01 attach who=%s cc=%08x id=%08x head=%s style=%d carrier=%s ok=%d step=%s linked=%d",
                        id == creator_id ? "gui" : "game", unsigned(who), id, safe_model(head), style,
                        carrier ? carrier : "-", int(ok), step ? step : "-", int(link));
}
// C4 after_update found no HAIRSWAP01 style. In game, name a client-only GUI copy (id 0x7F000000, no record) of a head
// that has styles: it cannot reach the PC's KJA_HS1 and stays bald (once per creature pointer, at most 16 lines).
inline void unstyled(uintptr_t who, const char* base) {
    if (!kja_hairswap::enabled || !kja_hairswap::diag_enabled || !in_world || !who || gui_refuse_lines >= 16) return;
    uint32_t id = 0;
    __try {
        id = *reinterpret_cast<uint32_t*>(who + 4);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    if (id != creator_id || bound_slot(who) >= 0 || !kja_hairswap::has_styles(base)) return;
    for (auto p : gui_refused)
        if (p == who) return;
    gui_refused[gui_refuse_lines++] = who;
    kja_hairswap::notef(
        "HAIRSWAP01 refuse who=gui cc=%08x head=%s reason=client_only_gui_copy_no_record (the PC's KJA_HS1 is not reachable from it)",
        unsigned(who), base ? base : "-");
}

struct Handoff {
    bool armed = false;
    int value = 0;
    uint16_t row = 0xffff;
    uint8_t sex = 0xff;
    char head[17]{};
    uint32_t waited_player = 0;
    const char* waited = nullptr;
};
inline Handoff handoff{};
inline void handoff_wait(const char* reason, uint32_t player) {
    if (handoff.waited == reason && handoff.waited_player == player) return;
    handoff.waited = reason;
    handoff.waited_player = player;
    kja_hairswap::notef("HAIRSWAP01 handoff waiting reason=%s player=%08x value=%d row=%u", reason, player,
                        handoff.value, unsigned(handoff.row));
}
struct PcRead {
    uintptr_t creature = 0;
    uint16_t row = 0xffff;
    uint8_t sex = 0xff;
    bool pc = false, ok = false;
    int existing = 0;
};
// Server creature of the controlled player (server layout: +8 object type 5, +0x14 id, +0x1198 stats; stats +0x6c
// GetIsPC, +0x194 Appearance_Type, +0x64 gender - the RACEBUFF01 retro_grant reads).
inline PcRead read_pc(uint32_t player) {
    PcRead r;
    __try {
        const auto app = *reinterpret_cast<uintptr_t*>(hr::api.app_slot);
        const auto server = app ? *reinterpret_cast<uintptr_t*>(app + 8) : 0;
        const auto c = server ? hr::api.creature(server, player) : 0;
        if (!c || *reinterpret_cast<uint8_t*>(c + 8) != 5 || *reinterpret_cast<uint32_t*>(c + 0x14) != player) return r;
        const auto st = *reinterpret_cast<uintptr_t*>(c + 0x1198);
        if (!st) return r;
        r.creature = c;
        r.pc = *reinterpret_cast<uint32_t*>(st + 0x6c) != 0;
        r.row = *reinterpret_cast<uint16_t*>(st + 0x194);
        r.sex = *reinterpret_cast<uint8_t*>(st + 0x64);
        r.existing = kja_hairswap::decode(hr::api.get(c + 0x104, &field));
        r.ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        r.ok = false;
    }
    return r;
}
inline bool loaded_now() {
    if (!save_loaded) return false;
    bool v = true;
    __try {
        v = save_loaded();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        v = true;
    }
    return v;
}
// Every KjaFrame (game thread): player = the controlled creature's server id, protagonist = an in-world player that is
// not the PLAYDROID01 droid, safe = no GUI / pause / scripted scene.
inline void handoff_tick(uint32_t player, bool protagonist, bool safe, const char* module) {
    if (!kja_hairswap::enabled) return;
    in_world = protagonist;
    if (protagonist && creator.alive)
        creator_drop("world"); // the creator is over (a save was loaded, or finish was not seen)
    if (!handoff.armed) return;
    if (!kja_hairswap::handoff_enabled) {
        handoff = Handoff{};
        return;
    }
    if (loaded_now()) {
        kja_hairswap::notef("HAIRSWAP01 handoff dropped reason=save_load value=%d row=%u (nothing written)",
                            handoff.value, unsigned(handoff.row));
        handoff = Handoff{};
        return;
    }
    if (!protagonist || !safe || !player || player == creator_id) {
        handoff_wait("not_ready", player);
        return;
    }
    const PcRead pc = read_pc(player);
    if (!pc.ok) {
        handoff_wait("no_server_creature", player);
        return;
    }
    if (!pc.pc) {
        handoff_wait("not_pc", player);
        return;
    }
    if (pc.row != handoff.row || pc.sex != handoff.sex) {
        handoff_wait("not_the_new_protagonist", player);
        return;
    }
    if (pc.existing) {
        kja_hairswap::notef("HAIRSWAP01 handoff skipped player=%08x existing=%d value=%d (already styled)", player,
                            pc.existing, handoff.value);
        handoff = Handoff{};
        return;
    }
    const bool ok = store(pc.creature, handoff.value, true); // unchanged in-game writer: KJA_HS1 + C4 head refresh
    const PcRead after = read_pc(player);
    kja_hairswap::notef(
        "HAIRSWAP01 handoff stored player=%08x value=%d style=\"%s\" row=%u module=%s ok=%d readback=%d", player,
        handoff.value, kja_hairswap::label_of(handoff.head, handoff.value), unsigned(handoff.row),
        module && *module ? module : "-", int(ok), after.existing);
    handoff = Handoff{};
}
} // namespace kja_hairswap_native

namespace kja_hairswap_cg {
namespace hn = kja_hairswap_native;
// UI extra axis "Hairstyle": value 0 = the head's own look, 1..n = the table styles of the previewed base head. The
// chargen native supplies the adapters (re-resolved on every call, no engine pointer kept): the previewed base head
// model, the preview creature, the exact preview predicate (preview_creature_matches), the committed phase, a forced
// transactional head rebuild and the resource check. on_preview stores the style (creator record, or KJA_HS1 on a
// server creature) and lets C4 attach / rebuild.
using HeadOf = std::string (*)(const kja_chargen_choices::RowChoice&);
using Creature = uintptr_t (*)();
inline HeadOf head_of = nullptr;
inline Creature preview_creature = nullptr;
inline bool (*is_preview)(uintptr_t) = nullptr;
inline bool (*phase_committed)() = nullptr;
inline bool (*rebuild)(uintptr_t) = nullptr;
inline bool (*resource_ok)(const char*) = nullptr;
// Write the creator record for the previewed GUI creature and refresh its hair (POD only: SEH-safe).
inline void creator_store(uintptr_t cc, int v, const char* head) {
    using kja_hairswap::notef;
    if (!is_preview || !is_preview(cc)) {
        notef("HAIRSWAP01 creator refuse reason=not_the_preview_creature cc=%08x value=%d", unsigned(cc), v);
        return;
    }
    const hn::GuiRead g = hn::read_gui(cc);
    if (!g.ok || g.id != hn::creator_id) {
        notef("HAIRSWAP01 creator refuse reason=creature_unreadable cc=%08x value=%d", unsigned(cc), v);
        return;
    }
    auto& r = hn::creator;
    // reset already adopted a legitimate new creature of the same character; an unbound creature here starts a fresh
    // record.
    if (r.alive && hn::bound_slot(cc) < 0)
        hn::creator_drop(r.bound[0].creature == cc || r.bound[1].creature == cc ? "identity_changed"
                                                                                : "new_preview_creature");
    if (!r.alive) {
        r = hn::CreatorRecord{};
        r.alive = true;
        r.bound[0] = {cc, g.stats, g.descriptor};
        r.sex = g.sex;
    }
    const char* base = head && *head ? head : "";
    if (r.live == v && !_stricmp(r.head, base)) return; // log on change only
    const auto* was = kja_hairswap::find(r.head, r.live);
    const auto* now = kja_hairswap::find(base, v);
    const bool variant = (was && was->variant && *was->variant) || (now && now->variant && *now->variant);
    const int old = r.live;
    r.live = v;
    strncpy_s(r.head, base, _TRUNCATE);
    const char* how = variant ? "head_rebuild" : "c4_reattach";
    notef("HAIRSWAP01 creator store cc=%08x head=%s value=%d->%d style=\"%s\" carrier=%s variant=%s refresh=%s",
          unsigned(cc), base, old, v, kja_hairswap::label_of(base, v),
          now && now->attach && *now->attach ? now->attach : "-",
          now && now->variant && *now->variant ? now->variant : "-", how);
    bool ok = false; // the attach line (C4 observer) follows this store line
    if (variant)
        ok = rebuild && rebuild(cc);
    else if (hn::reattach) {
        hn::reattach(cc);
        ok = true;
    }
    if (!ok)
        notef(
            "HAIRSWAP01 creator refuse reason=%s cc=%08x value=%d (record kept; the next appearance update attaches it)",
            variant ? "rebuild_unavailable" : "c4_inactive", unsigned(cc), v);
}
// Portrait closed: Accept commits the record, anything else reverts it to the last Accept (and re-syncs the model).
inline void creator_leave(uintptr_t cc) {
    using kja_hairswap::notef;
    auto& r = hn::creator;
    if (!r.alive) return;
    if (phase_committed && phase_committed()) {
        const int slot = hn::bound_slot(cc);
        const hn::GuiRead g = hn::read_gui(slot >= 0 ? cc : r.bound[0].creature);
        r.committed = r.live;
        r.has_commit = true;
        r.committed_row = g.ok ? g.row : uint16_t(0xffff);
        r.main_noted = false;
        notef("HAIRSWAP01 creator commit value=%d style=\"%s\" head=%s row=%u", r.committed,
              kja_hairswap::label_of(r.head, r.committed), r.head, unsigned(r.committed_row));
        return;
    }
    if (r.live == r.committed) return;
    notef("HAIRSWAP01 creator revert value=%d->%d (portrait closed without Accept)", r.live, r.committed);
    r.live = r.committed;
    const uintptr_t who = r.bound[0].creature;
    if (hn::bound_slot(who) == 0 && hn::reattach) hn::reattach(who);
}
// Portrait (re-)opened on cc: the committed style of the same creature comes back; a changed identity drops the record.
inline int creator_restore(uintptr_t cc) {
    using kja_hairswap::notef;
    auto& r = hn::creator;
    if (!hn::creator_on() || !r.alive || !cc) return 0;
    int slot = hn::bound_slot(cc);
    const hn::GuiRead g = hn::read_gui(cc);
    if (slot < 0) {
        // A new GUI creature for the same character (exact: GUI id, committed row, sex) is adopted; anything else ends
        // the record (e.g. a new character creation after backing out to the menu).
        const bool same_pointer = r.bound[0].creature == cc || r.bound[1].creature == cc;
        if (same_pointer || !r.has_commit || !g.ok || g.id != hn::creator_id || g.row != r.committed_row ||
            g.sex != r.sex) {
            hn::creator_drop(same_pointer ? "identity_changed" : "new_preview_creature");
            return 0;
        }
        r.bound[0] = {cc, g.stats, g.descriptor};
        slot = 0;
        notef("HAIRSWAP01 creator restore adopted=1 cc=%08x row=%u (new GUI creature of the same character)",
              unsigned(cc), unsigned(g.row));
    }
    if (!g.ok || g.sex != r.sex || (r.has_commit && g.row != r.committed_row)) {
        notef("HAIRSWAP01 creator refuse reason=identity_changed cc=%08x row=%u committed_row=%u sex=%u/%u",
              unsigned(cc), unsigned(g.row), unsigned(r.committed_row), unsigned(g.sex), unsigned(r.sex));
        hn::creator_drop("identity_changed");
        return 0;
    }
    if (slot == 1) {
        r.bound[0] = r.bound[1];
        r.bound[1] = hn::Bound{};
    } // the main-screen model is now previewed: it is the portrait slot
    r.live = r.committed;
    if (r.committed)
        notef("HAIRSWAP01 creator restore cc=%08x value=%d style=\"%s\" head=%s", unsigned(cc), r.committed,
              kja_hairswap::label_of(r.head, r.committed), r.head);
    return r.committed;
}
// CSWGuiMainCharGen draw (every frame on the main creation screen, game thread): the main model keeps the committed
// style.
inline void main_model(uintptr_t main) {
    using kja_hairswap::notef;
    auto& r = hn::creator;
    if (!hn::creator_on() || !r.alive || !r.has_commit || !main) return;
    uintptr_t cc = 0;
    __try {
        cc = *reinterpret_cast<uintptr_t*>(main + hn::main_creature);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    if (!cc || (is_preview && is_preview(cc))) return; // a portrait session owns its creature
    int slot = hn::bound_slot(cc);
    if (slot < 0) {
        const hn::GuiRead g = hn::read_gui(cc);
        if (!g.ok || g.id != hn::creator_id || g.sex != r.sex || g.row != r.committed_row) {
            if (!r.main_noted) {
                r.main_noted = true;
                notef(
                    "HAIRSWAP01 creator refuse reason=main_model_not_recognised cc=%08x id=%08x row=%u committed_row=%u",
                    unsigned(cc), g.id, unsigned(g.row), unsigned(r.committed_row));
            }
            return;
        }
        r.bound[1] = {cc, g.stats, g.descriptor};
        slot = 1;
        r.main_noted = true;
        notef(
            "HAIRSWAP01 creator main_model adopted cc=%08x row=%u value=%d (a different creature from the portrait model)",
            unsigned(cc), unsigned(g.row), r.committed);
        if (r.committed && hn::reattach) hn::reattach(cc);
        return;
    }
    if (!r.main_noted) {
        r.main_noted = true;
        notef("HAIRSWAP01 creator main_model same=%d cc=%08x value=%d row=%u", int(slot == 0), unsigned(cc),
              r.committed, unsigned(r.committed_row));
    }
    // Once a second: if the main screen rebuilt the head outside C4's update wrapper, attach again (once per head
    // object).
    const ULONGLONG now = GetTickCount64();
    if (!r.committed || now < r.next_head_check || !hn::reattach) return;
    r.next_head_check = now + 1000;
    uintptr_t head = 0;
    __try {
        const auto vt = *reinterpret_cast<uintptr_t*>(cc);
        head = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t, int)>(
            *reinterpret_cast<uintptr_t*>(vt + 0x98))(cc, 0xfe, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    auto& b = r.bound[slot];
    if (!head || head == b.verified_head || head == b.tried_head) return;
    b.tried_head = head;
    notef("HAIRSWAP01 creator main_model reattach reason=head_changed cc=%08x head=%08x value=%d", unsigned(cc),
          unsigned(head), r.committed);
    hn::reattach(cc);
}
// FinishCharacterGeneration (after CHARGEN05's finish decision wrote the exported row): arm the new-game hand-off, end
// the record.
inline void creator_finish(uintptr_t main) {
    using kja_hairswap::notef;
    auto& r = hn::creator;
    if (!kja_hairswap::enabled || !r.alive) return;
    uintptr_t cc = 0;
    __try {
        cc = *reinterpret_cast<uintptr_t*>(main + hn::main_creature);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        cc = 0;
    }
    const int slot = hn::bound_slot(cc);
    const hn::GuiRead g = hn::read_gui(cc);
    const int v = r.has_commit ? r.committed : 0;
    if (slot < 0) {
        notef("HAIRSWAP01 handoff refuse reason=finish_creature_not_recognised cc=%08x value=%d", unsigned(cc), v);
        hn::creator_drop("finish");
        return;
    }
    if (!v) {
        hn::creator_drop("finish_no_style");
        return;
    }
    if (!kja_hairswap::handoff_enabled) {
        notef("HAIRSWAP01 handoff refuse reason=switch_off value=%d", v);
        hn::creator_drop("finish");
        return;
    }
    if (!g.ok || g.row != r.committed_row || g.sex != r.sex) {
        notef("HAIRSWAP01 handoff refuse reason=row_changed exported=%u committed=%u sex=%u/%u value=%d",
              unsigned(g.row), unsigned(r.committed_row), unsigned(g.sex), unsigned(r.sex), v);
        hn::creator_drop("finish");
        return;
    }
    auto& h = hn::handoff;
    h = hn::Handoff{};
    h.armed = true;
    h.value = v;
    h.row = g.row;
    h.sex = g.sex;
    strncpy_s(h.head, r.head, _TRUNCATE);
    notef(
        "HAIRSWAP01 handoff armed value=%d style=\"%s\" head=%s row=%u sex=%u (applied once to the new game's protagonist)",
        v, kja_hairswap::label_of(h.head, v), h.head, unsigned(h.row), unsigned(h.sex));
    r = hn::CreatorRecord{};
}
struct HairAxis final : kja_chargen_choices::ExtraAxisProvider {
    std::string head;
    std::vector<const kja_hairswap::Style*> styles;
    int cur = 0;
    int last_value = 0;
    int restore = 0;
    const char* key() const override { return "hairswap"; }
    const char* label() const override { return "Hairstyle"; }
    // A style is listed only when its carrier (and baked variant) resolve as MDL+MDX ([kja]
    // hairswap01_resource_filter).
    std::vector<const kja_hairswap::Style*> listed(const std::string& h) {
        auto all = kja_hairswap::list(h.c_str());
        if (!kja_hairswap::resource_filter || !resource_ok) return all;
        std::vector<const kja_hairswap::Style*> out;
        unsigned hidden = 0;
        for (const auto* s : all) {
            const bool ok = (!s->attach || !*s->attach || resource_ok(s->attach)) &&
                            (!s->variant || !*s->variant || resource_ok(s->variant));
            if (ok)
                out.push_back(s);
            else
                ++hidden;
        }
        if (hidden)
            kja_hairswap::notef(
                "HAIRSWAP01 creator styles head=%s listed=%u hidden=%u (carrier or variant MDL/MDX missing)", h.c_str(),
                unsigned(out.size()), hidden);
        return out;
    }
    int count(const kja_chargen_choices::RowChoice& rc) override {
        const std::string h = head_of ? head_of(rc) : std::string();
        if (h != head) {
            const int keep = cur > 0 && cur <= int(styles.size()) ? styles[size_t(cur - 1)]->value : restore;
            head = h;
            styles = listed(h);
            cur = 0;
            if (!styles.empty()) restore = 0;
            for (size_t i = 0; i < styles.size(); ++i)
                if (styles[i]->value == keep) cur = int(i) + 1;
        } // same style kept across heads of a family set
        return styles.empty() ? 0 : int(styles.size()) + 1;
    }
    std::string name(int v) const override {
        return v <= 0 || v > int(styles.size()) ? std::string("Default") : std::string(styles[size_t(v - 1)]->label);
    }
    int current() const override { return cur; }
    bool set(int v) override {
        if (v < 0 || v > int(styles.size())) return false;
        cur = v;
        return true;
    }
    void on_preview(const kja_chargen_choices::PreviewContext& ctx) override {
        if (ctx.event == kja_chargen_choices::PreviewEvent::leave) {
            if (hn::creator_on()) creator_leave(preview_creature ? preview_creature() : 0);
            return;
        }
        if (ctx.event != kja_chargen_choices::PreviewEvent::update || !preview_creature) return;
        const int v = cur > 0 && cur <= int(styles.size()) ? styles[size_t(cur - 1)]->value : 0;
        const uintptr_t cc = preview_creature();
        if (hn::creator_on() && cc && hn::read_gui(cc).id == hn::creator_id) {
            creator_store(cc, v, head.c_str());
            last_value = v;
            return;
        }
        __try {
            const auto sc = kja_hairswap_native::server_of_raw(cc);
            if (sc && kja_hairswap_native::store(sc, v, true)) last_value = v;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            ++kja_hairswap::refused;
        }
    }
    void reset() override {
        const int r = hn::creator_on() && preview_creature ? creator_restore(preview_creature()) : 0;
        head.clear();
        styles.clear();
        cur = 0;
        last_value = 0;
        restore = r;
    }
    bool commit(kja_chargen_choices::ChargenChoices&) const override {
        return true;
    } // creator: the record (committed at leave); game: KJA_HS1
};
inline HairAxis axis;
} // namespace kja_hairswap_cg
