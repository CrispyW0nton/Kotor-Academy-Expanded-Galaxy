#pragma once
// C4 production candidate: saved appearance identity + a separately owned hair Gob. No merged hairstyle models, global
// hair value, VM actions or save hooks.
#include "headrow01_native_v003.h"
#include "c4_bindings_generated_v001.h"
#include "c4_attachment_core_v001.h"
#include "hairsys_stub_HAIRSYS01_v001.h"
#include "head_attachment_native_v019.h"
#include "chargen_wholebody_native_CHARGEN08_v001.h"
#include "hairswap_HAIRSWAP01_v002.h" // Per-family styles (KJA_HS1) + creator record
#include <cstdio>
namespace kja_c4_native {
namespace cg = kja_chargen5;
namespace hs = kja_hairsys_stub;
namespace gob = kja_head_attachment_native::offline_seam;
inline DWORD owner_thread = 0;
inline bool active = false, faulted = false;
using Log = void (*)(const char*);
inline Log report = nullptr;
inline bool on_thread() {
    if (faulted) {
        kja_c4::runtime_available = false;
        return false;
    }
    return active && GetCurrentThreadId() == owner_thread;
}
struct IO {
    const char* fail = nullptr;
    uintptr_t last_child = 0;
    bool exists(const char* model) {
        const bool mdl = cg::raw_exists(model, 2002) == 1;
        const bool ok = mdl && cg::raw_exists(model, 3008) == 1;
        if (!ok) fail = mdl ? "carrier_mdx_missing" : "carrier_mdl_missing";
        return ok;
    }
    bool part(uintptr_t head, const char* hook) {
        const bool ok = gob::find_part(head, hook) != 0;
        if (!ok) fail = "hook_part_missing";
        return ok;
    }
    uintptr_t create(const char* model) {
        const auto c =
            gob::new_gob(reinterpret_cast<kja_head_attachment_native::NewGob>(0x462320), model, "kja_c4_hair");
        last_child = c;
        if (!c) fail = "create_failed";
        return c;
    }
    bool attach(uintptr_t child, uintptr_t head, const char* hook) {
        const bool ok = gob::attach(child, head, hook);
        if (!ok) fail = "attach_fault";
        return ok;
    }
    bool animate(uintptr_t child) {
        const bool ok = gob::animate(child);
        if (!ok) fail = "animate_fault";
        return ok;
    }
    bool dispose(uintptr_t child) {
        // Stop on a native fault: never retry a destructor or dereference a parent that may already have left its
        // scene.
        return gob::attach(child, 0, nullptr) && gob::clear_scene(child) && gob::destroy(child);
    }
};
inline IO io;
inline kja_c4_attach::Registry<IO> registry(io);
// The body's saved Appearance_Type remains unchanged. An extended duplicate selects only the source head/hair binding;
// the engine integer seam supplies every heads.2da texture column before this existing resolver runs.
inline void duplicate_identity(uintptr_t who, unsigned& row, unsigned& sex) {
    const int head = kja_headrow01_native::client_row(who);
    if (head < 255) return;
    row = ~0u; // A duplicate changes the head/hair only, never the body row.
    for (const auto& r : cg::recipes.rows) {
        const auto* b = kja_c4::binding(r.row);
        if (r.head == head && r.headmode == 1 && b && b->ready) {
            row = r.row;
            sex = r.sex;
            return;
        }
    }
}
struct Capture {
    unsigned row = 0, sex = 2;
    char native[17]{};
    uintptr_t who = 0;
    const char* why = nullptr;
    unsigned seen = ~0u, byte = 0;
}; // The refusing check, the appearance row seen, its head byte
// One log line whenever a head update of a creator appearance row is NOT given its creator head, naming the check that
// refused it. Logging only: no decision changes. Capped; the same refusal is not repeated within 1.5 s.
inline unsigned diag53_lines = 0, diag53_oks = 0;
inline bool diag53_pending = false, diag53_fault_told = false;
struct Diag53Seen {
    uint32_t key = 0;
    DWORD at = 0;
};
inline Diag53Seen diag53_seen[4];
inline void diag53(const Capture& q, const char* why, const char* text) {
    if (!report || !why || diag53_lines >= 64 || q.seen == ~0u) return;
    const auto* b = kja_c4::binding(q.seen);
    if (!b || b->fullbody) return; // not a creator head row: the native head is the right one
    const uint32_t key = (uint32_t(q.seen) << 16) ^ uint32_t(reinterpret_cast<uintptr_t>(why)) ^ uint32_t(q.who);
    const DWORD now = GetTickCount();
    for (const auto& s : diag53_seen)
        if (s.key == key && now - s.at < 1500) return;
    diag53_seen[diag53_lines % 4] = {key, now};
    ++diag53_lines;
    diag53_pending = true;
    char line[240];
    _snprintf_s(line, sizeof line, _TRUNCATE,
                "C4DIAG53 head refused row=%u why=%s who=%08x head_byte=%02x sex=%u want=%s got=%.40s", q.seen, why,
                unsigned(q.who), q.byte, q.sex, b->native ? b->native : "", text ? text : "");
    report(line);
}
// A creator appearance row is single-sex and bound to its own body, so the ROW decides the head. The client gender
// (stats+0x31) still reads 0 at the first head build of a module that opens with a cutscene, which refused every female
// row (C4DIAG53 why=sex) and left the native heads.2da head on until the appearance was rebuilt. It is no longer a
// gate; this line tells when the old gate would have refused.
inline unsigned sex53_lines = 0;
inline void sex53(const Capture& q, unsigned row_sex) {
    if (!report || sex53_lines >= 8) return;
    ++sex53_lines;
    char line[160];
    _snprintf_s(line, sizeof line, _TRUNCATE, "C4SEX53 head kept row=%u who=%08x stats_sex=%u row_sex=%u", q.row,
                unsigned(q.who), q.sex, row_sex);
    report(line);
}
inline void diag53_ok(const Capture& q, const char* model) {
    if (!report || diag53_oks >= 40 || (diag53_oks >= 3 && !diag53_pending)) return;
    ++diag53_oks;
    diag53_pending = false;
    char line[160];
    _snprintf_s(line, sizeof line, _TRUNCATE, "C4DIAG53 head ok row=%u who=%08x model=%.40s", q.row, unsigned(q.who),
                model ? model : "");
    report(line);
}
inline bool capture(hs::Frame* f, Capture& q) {
    if (!on_thread() || !f) return false;
    __try {
        if (f->args[1] != 0xfe || f->args[2] > 255) return false;
        const auto who = uintptr_t(f->ecx);
        const auto owner = *reinterpret_cast<uintptr_t*>(f->ebp - 0x21c);
        const auto desired = *reinterpret_cast<uintptr_t*>(f->ebp + 0x0c);
        // The same checks in the same order, each one named for the log.
        if (!who || !owner || !desired) return false;
        if (*reinterpret_cast<uintptr_t*>(owner + 0x3c) != who)
            return false; // not this creature's record: not a head of ours
        q.who = who;
        q.seen = *reinterpret_cast<uint16_t*>(owner + 0x18); // the record read above: its appearance row
        if (*reinterpret_cast<uintptr_t*>(who + 0x224) != owner) {
            q.why = "creature_owner";
            return false;
        }
        q.seen = *reinterpret_cast<uint16_t*>(desired + 0x18);
        q.byte = *reinterpret_cast<uint8_t*>(desired + 0x34);
        if (q.byte != 0xff) {
            q.why = "head_byte";
            return false;
        }
        if (*reinterpret_cast<uint8_t*>(f->ebp + 8) != f->args[2]) {
            q.why = "arg_byte";
            return false;
        }
        const auto stats = *reinterpret_cast<uintptr_t*>(who + 0x310);
        if (!stats) {
            q.why = "stats";
            return false;
        }
        q.row = *reinterpret_cast<uint16_t*>(desired + 0x18);
        q.who = who;
        q.sex = *reinterpret_cast<uint8_t*>(stats + 0x31);
        duplicate_identity(who, q.row, q.sex);
        memcpy(q.native, reinterpret_cast<const void*>(f->original_args[0]), 16);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        kja_c4::runtime_available = false;
        return false;
    }
}
inline void __cdecl resolve(hs::Frame* f) noexcept {
    try {
        Capture q;
        if (!capture(f, q)) {
            if (q.why)
                diag53(q, q.why, nullptr);
            else if (faulted && !diag53_fault_told && report) {
                diag53_fault_told = true;
                report("C4DIAG53 fault: creator heads are OFF until the game restarts");
            }
            return;
        }
        const auto* b = kja_c4::binding(q.row);
        if (!b || b->fullbody || !b->ready || !kja_c4::catalog_matches(cg::recipes.digest) ||
            _stricmp(q.native, b->native)) { // No gender gate
            if (b && !b->fullbody) {
                q.seen = q.row;
                diag53(q,
                       !b->ready                       ? "binding_not_ready"
                       : _stricmp(q.native, b->native) ? "native_name"
                                                       : "catalog",
                       q.native);
            }
            return;
        }
        if (q.sex != b->sex) sex53(q, b->sex);
        const char* model = b->model;
        if (const char* v = kja_hairswap_native::head_variant(q.who, b->model))
            if (io.exists(v)) {
                const auto* selected = kja_hairswap::find(b->model, kja_hairswap_native::value(q.who));
                if (selected && (!*selected->attach || io.exists(selected->attach))) model = v;
            } // Baked style / beard variant of this head
        if (!io.exists(model)) {
            q.seen = q.row;
            diag53(q, "model_missing", model);
            return;
        }
        memset(f->replacement, 0, 16);
        memcpy(f->replacement, model, strlen(model));
        f->args[0] = uint32_t(reinterpret_cast<uintptr_t>(f->replacement));
        diag53_ok(q, model);
    } catch (...) {
        faulted = true;
        kja_c4::runtime_available = false;
    }
}
inline bool current(uintptr_t who, unsigned& row, unsigned& sex, uintptr_t& head) {
    __try {
        const auto desc = *reinterpret_cast<uintptr_t*>(who + 0x224),
                   stats = *reinterpret_cast<uintptr_t*>(who + 0x310);
        if (!desc || !stats || *reinterpret_cast<uintptr_t*>(desc + 0x3c) != who ||
            *reinterpret_cast<uint8_t*>(desc + 0x34) != 0xff)
            return false;
        row = *reinterpret_cast<uint16_t*>(desc + 0x18);
        sex = *reinterpret_cast<uint8_t*>(stats + 0x31);
        duplicate_identity(who, row, sex);
        const auto vt = *reinterpret_cast<uintptr_t*>(who);
        head = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t, int)>(
            *reinterpret_cast<uintptr_t*>(vt + 0x98))(who, 0xfe, 0);
        return head != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        kja_c4::runtime_available = false;
        return false;
    }
}
inline void after_update(uintptr_t who) {
    if (!on_thread()) return;
    try {
        unsigned row = 0, sex = 2;
        uintptr_t head = 0;
        if (!current(who, row, sex, head)) return;
        const auto* b = kja_c4::binding(row);
        if (!b || !b->ready || !kja_c4::catalog_matches(cg::recipes.digest))
            return; // The hair follows the row too (sex unused)
        (void)sex;
        const char* hair = b->hair;
        const char* hook = b->hook && *b->hook ? b->hook : "kja_hairhook";
        const int style = kja_hairswap_native::value(who);
        const bool swapped = kja_hairswap::find(b->model, style) != nullptr; // Read once
        if (swapped) {
            hair = kja_hairswap_native::attached(who, head, b->model);
            hook = "kja_hairhook";
        } else
            kja_hairswap_native::unstyled(who, b->model);
        if (!hair || !*hair) {
            if (swapped)
                kja_hairswap_native::observe(who, head, b->model, style, nullptr, hook, false, "suppressed", 0);
            return;
        }
        io.fail = nullptr;
        io.last_child = 0;
        const bool attached_ok = registry.attach(who, head, row, hair, hook);
        if (swapped)
            kja_hairswap_native::observe(who, head, b->model, style, hair, hook, attached_ok,
                                         attached_ok             ? "attached"
                                         : io.fail               ? io.fail
                                         : registry.faulted      ? "registry_faulted"
                                         : registry.size() >= 64 ? "registry_full"
                                                                 : "registry_refused",
                                         attached_ok ? io.last_child : 0);
        if (!attached_ok) {
            if (registry.faulted) {
                faulted = true;
                kja_c4::runtime_available = false;
            }
            if (report) report("C4 separate hair attachment failed; inspect head/fit resource");
        }
    } catch (...) {
        faulted = true;
        kja_c4::runtime_available = false;
    }
}
// HAIRSWAP01 creator step / main-model resync - the attach half of update (release, then after_update), no native
// update.
inline void reattach(uintptr_t who) {
    if (!on_thread() || !who) return;
    registry.before_creature(who);
    after_update(who);
}
using Update = kja_headtex_native::UpdateAppearance;
using Full = void(__thiscall*)(uintptr_t);
using Selected = void(__thiscall*)(uintptr_t, uint32_t);
inline Update original_update = nullptr;
inline Full original_full = nullptr;
inline Selected original_selected = nullptr;
inline uint32_t __fastcall update(uintptr_t who, void*, uintptr_t desired, uint8_t mask, int refresh, int suppress) {
    if (on_thread()) registry.before_creature(who);
    unsigned char copy[60];
    const bool body = kja_wholebody_native::prepare_update(who, desired, mask, copy);
    const auto result = original_update(who, body ? uintptr_t(copy) : desired, mask, refresh, suppress); // exactly once
    if (result && body && !kja_wholebody_native::complete_body_update(who, uintptr_t(copy))) return 0;
    if (result && !body) after_update(who);
    return result;
}
// A repeated extended copy (FF -> FF) or clear-to-FF has no byte delta. Refresh synchronously through C4's ONE wrapper,
// with only the head bit set. Initial object-add, reload and module travel use that same wrapper normally.
inline void refresh_duplicate_raw(uintptr_t server_creature) {
    if (!on_thread() || !original_update || !server_creature) return;
    const auto app = *reinterpret_cast<uintptr_t*>(kja_headrow01_native::api.app_slot);
    const auto client = app ? *reinterpret_cast<uintptr_t*>(app + 4) : 0;
    const uint32_t id = *reinterpret_cast<uint32_t*>(server_creature + 0x14);
    if (!client || id == 0x7f000000) return;
    const auto who = kja_headrow01_native::api.client_creature(client, id | 0x80000000u);
    if (!who) return; // server VarTable persists; initial client reconstruction picks it up.
    const auto desc = *reinterpret_cast<uintptr_t*>(who + 0x224);
    if (!desc || *reinterpret_cast<uintptr_t*>(desc + 0x3c) != who) return;
    unsigned char desired[60];
    memcpy(desired, reinterpret_cast<void*>(desc), sizeof(desired));
    desired[0x34] = *reinterpret_cast<uint8_t*>(server_creature + 0x1194);
    // Also force the native reuse branch for clear-to-FF, when there is no longer an extended row for the integer
    // subscriber to mark dirty.
    *reinterpret_cast<uint32_t*>(desc + 0x40) = 1;
    update(who, nullptr, uintptr_t(desired), 2, 1, 0);
}
inline void refresh_duplicate(uintptr_t server_creature) {
    __try {
        refresh_duplicate_raw(server_creature);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (report) report("HEADROW01 immediate refresh failed; saved override retained");
    }
}
inline void before_unload(uintptr_t receiver) {
    if (GetCurrentThreadId() != owner_thread) return;
    __try {
        registry.before_head(*reinterpret_cast<uintptr_t*>(receiver - 0xc));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        kja_c4::runtime_available = false;
    }
}
inline void __fastcall full(uintptr_t receiver, void*) {
    before_unload(receiver);
    original_full(receiver);
}
inline void __fastcall selected(uintptr_t receiver, void*, uint32_t part) {
    if (uint8_t(part) == 0xfe) before_unload(receiver);
    original_selected(receiver, part);
}
// All four byte checks precede any site write. Keep rollback code resident when protection restoration cannot be
// proved. These are exact retail instruction spans.
struct Site {
    uintptr_t address;
    size_t size;
    unsigned char before[9], after[9];
    void* trampoline;
    DWORD protection;
};
inline Site sites[] = {{0x76d200, 6, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x74}},
                       {0x86b770, 6, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x10}},
                       {0x86b7f0, 6, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x10}},
                       {hs::site_address, 5, {0x8b, 0x42, 0x78, 0xff, 0xd0}},
                       {0x566650, 9, {0x55, 0x8b, 0xec, 0x81, 0xec, 0x20, 0x01, 0, 0}}};
inline bool write(Site& s, bool restore) {
    DWORD old = 0, ignored = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(s.address), s.size, PAGE_EXECUTE_READWRITE, &old)) return false;
    if (!s.protection) s.protection = old;
    memcpy(reinterpret_cast<void*>(s.address), restore ? s.before : s.after, s.size);
    const bool protect = VirtualProtect(reinterpret_cast<void*>(s.address), s.size, s.protection, &ignored) != 0;
    const bool flush = FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(s.address), s.size) != 0;
    return protect && flush;
}
inline bool install(bool requested, DWORD thread, Log log) {
    report = log;
    if (!requested) return false;
    if (!cg::installed || cg::faulted || !kja_c4::catalog_matches(cg::recipes.digest) || GetCurrentThreadId() != thread)
        return false;
    for (const auto& s : sites)
        if (memcmp(reinterpret_cast<void*>(s.address), s.before, s.size)) {
            if (log) log("C4 hook site changed/owned; no C4 hooks installed");
            return false;
        }
    const uintptr_t targets[] = {uintptr_t(&update), uintptr_t(&full), uintptr_t(&selected), uintptr_t(&hs::detour),
                                 uintptr_t(&kja_wholebody_native::equip)};
    for (unsigned i = 0; i < 5; ++i) {
        auto& s = sites[i];
        kja_headtex_native::relative_jump(s.after, 0xe9, s.address, targets[i]);
        for (size_t n = 5; n < s.size; ++n) s.after[n] = 0x90;
        if (i == 3) continue;
        auto* memory =
            static_cast<unsigned char*>(VirtualAlloc(nullptr, s.size + 5, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        if (memory) {
            memcpy(memory, s.before, s.size);
            kja_headtex_native::relative_jump(memory + s.size, 0xe9, uintptr_t(memory + s.size), s.address + s.size);
            DWORD old = 0;
            if (VirtualProtect(memory, s.size + 5, PAGE_EXECUTE_READ, &old) &&
                FlushInstructionCache(GetCurrentProcess(), memory, s.size + 5))
                s.trampoline = memory;
            else
                VirtualFree(memory, 0, MEM_RELEASE);
        }
        if (!s.trampoline) {
            if (log) log("C4 trampoline allocation failed; no site writes");
            return false;
        }
    }
    original_update = reinterpret_cast<Update>(sites[0].trampoline);
    original_full = reinterpret_cast<Full>(sites[1].trampoline);
    original_selected = reinterpret_cast<Selected>(sites[2].trampoline);
    kja_wholebody_native::original_equip = reinterpret_cast<kja_wholebody_native::Equip>(sites[4].trampoline);
    owner_thread = thread;
    hs::subscriber = resolve;
    for (unsigned i = 0; i < 5; ++i)
        if (!write(sites[i], false)) {
            bool restored = true;
            for (unsigned j = 0; j <= i; ++j) restored = write(sites[j], true) && restored;
            hs::subscriber = nullptr;
            if (log)
                log(restored ? "C4 hook install rolled back"
                             : "C4 rollback incomplete; close game and inspect site bytes");
            return false;
        }
    memcpy(kja_wholebody_native::equip_jump, sites[4].after, 9);
    kja_wholebody_native::installed = true;
    kja_wholebody::equip_entry_owned = kja_wholebody_native::entry_owned;
    active = true;
    kja_c4::runtime_available = true;
    kja_headrow01_native::refresh_subscriber = refresh_duplicate;
    kja_hairswap_native::reattach = &reattach;
    if (log) log("C4 separate hair active; saved Appearance_Type selects head + child hair; no VM/global hair state");
    return true;
}
}
