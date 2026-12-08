#pragma once
#include "saber_rebuild_provider_SBR2_v001.h"
#include "saber_rebuild_pins_SBR2_v001.h"
#include "saber_rebuild_shapes_SBR2_v001.h"
#include "saber_rebuild_resource_check_SBR2_v001.h"
#include "saber_rebuild_resource_pins_SBR2_v001.h"
#include "saber_rebuild_sha_SBR2_v001.h"
#include "saber_rebuild_voice_check_SBR2_v001.h"
#include "saber_rebuild_bootstrap_SBR2_v001.h"
namespace kja_sabergui_native {
namespace sbr2host {
namespace sb = kja_saber01_native;
inline sb::Context context;
inline bool activation_requested = false, schema_ok = false;
#include "saber_rebuild_resources_native_SBR2_v001.h"
#include "saber_rebuild_voice_native_SBR2_v001.h"
inline uint64_t generation = 1;
inline ULONGLONG next_poll = 0;
inline kja_sbr2_provider::Driver driver;
inline bool enabled() {
    return context.allowed() && campaign_installed && !faulted;
}
inline bool pins(const tn::Vm& v) {
    if (!enabled() || !globals_handlers(v) || tn::depth(v) != 0) return false;
    __try {
        const auto t = reinterpret_cast<const uintptr_t*>(v.table);
        if (t[578] != 0x67db70 || t[354] != 0x692e50 || t[548] != 0x6875e0 || t[29] != 0x681350 || t[681] != 0x682e10 ||
            t[339] != 0x680830 || t[340] != 0x680830 || t[168] != 0x689560 || t[682] != 0x692240 || t[455] != 0x687790)
            return false;
        for (const auto& p : kja_sbr2_pins::pins)
            if (!sb::bytes(context, p.address, p.bytes, p.size) &&
                !(context.allowed() && sblive02::acceptsVmPin(p.address, p.bytes, p.size)))
                return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        context.faulted = true;
        return false;
    }
    return true;
}
inline bool object_action(const tn::Vm& v, int action, uint32_t input, uint32_t& output, bool argument = true) {
    const int size = tn::depth(v);
    bool ok = false;
    output = tn::invalid_object;
    __try {
        ok = (!argument || tn::push_object(v, input)) && tn::run(v, action, argument ? 1 : 0) >= 0 &&
             tn::pop_object(v, &output);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, size);
    return ok && tn::depth(v) == size;
}
inline bool local_number(const tn::Vm& v, uint32_t object, int index, int& out) {
    const int size = tn::depth(v);
    bool ok = false;
    out = -1;
    __try {
        ok = tn::push_int(v, index) && tn::push_object(v, object) && tn::run(v, 681, 2) >= 0 &&
             reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(vmaddr::pop_int)(v.vm, &out) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, size);
    return ok && tn::depth(v) == size;
}
inline bool tag(const tn::Vm& v, uint32_t object, char (&out)[33]) {
    const int size = tn::depth(v);
    tn::ExoStr text{};
    bool ok = false;
    out[0] = 0;
    __try {
        if (tn::push_object(v, object) && tn::run(v, 168, 1) >= 0 &&
            reinterpret_cast<int(__thiscall*)(uintptr_t, tn::ExoStr*)>(vmaddr::pop_string)(v.vm, &text)) {
            if (!text.c)
                ok = true;
            else {
                const size_t n = strnlen(text.c, 33);
                if (n < 33) {
                    memcpy(out, text.c, n + 1);
                    ok = true;
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    __try {
        if (text.c) reinterpret_cast<void(__thiscall*)(tn::ExoStr*)>(vmaddr::exo_dtor)(&text);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, size);
    return ok && tn::depth(v) == size;
}
inline bool global_boolean(const tn::Vm& v, const char* name, int& out) {
    const int size = tn::depth(v);
    char buffer[33]{};
    tn::ExoStr n{};
    tn::copy_name(buffer, name, n);
    out = -1;
    bool ok = false;
    __try {
        ok = tn::push_string(v, &n) && tn::run(v, 578, 1) >= 0 &&
             reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(vmaddr::pop_int)(v.vm, &out) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, size);
    return ok && (out == 0 || out == 1) && tn::depth(v) == size;
}
using InventoryItem = kja_sbr2_identity::Item;
inline bool durable_shape(uint32_t id, int& base, int& mv) {
    base = mv = -1;
    __try {
        const uintptr_t app = *reinterpret_cast<uintptr_t*>(tn::app_global),
                        server = app ? tn::at<uintptr_t>(app, 8) : 0;
        const uintptr_t item =
            server ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(tn::item_by_id_fn)(server, id) : 0;
        if (!item) return false;
        base = tn::at<int>(item, 0x0c);
        mv = tn::at<uint8_t>(item, 0x2a4);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        context.faulted = true;
        return false;
    }
}
inline bool plot_flag(const tn::Vm& v, uint32_t object, bool& plot) {
    const int size = tn::depth(v);
    int out = -1;
    bool ok = false;
    __try {
        ok = tn::push_object(v, object) && tn::run(v, 455, 1) >= 0 &&
             reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(vmaddr::pop_int)(v.vm, &out) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, size);
    plot = out == 1;
    return ok && (out == 0 || out == 1) && tn::depth(v) == size;
}
inline bool restore_stamp(const tn::Vm& v, const kja_sbr2_identity::Write& w) {
    const int size = tn::depth(v);
    bool ok = false;
    int check = -1;
    __try {
        ok = tn::push_int(v, w.value) && tn::push_int(v, w.index) && tn::push_object(v, w.object) &&
             tn::run(v, 682, 3) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, size);
    return ok && tn::depth(v) == size && local_number(v, w.object, w.index, check) && check == w.value;
}
inline bool inventory(const tn::Vm& v, uint32_t pc, std::vector<InventoryItem>& items) {
    items.clear();
    std::vector<uint32_t> ids;
    uint32_t id = tn::invalid_object;
    for (int slot = 4; slot <= 5; ++slot) {
        if (!tn::in_slot(v, slot, pc, id)) return false;
        if (id && id != tn::invalid_object && std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
    }
    if (!object_action(v, 339, pc, id)) return false;
    std::vector<uint32_t> walked;
    while (id && id != tn::invalid_object) {
        if (walked.size() >= 512 || std::find(walked.begin(), walked.end(), id) != walked.end()) return false;
        walked.push_back(id);
        if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
        if (!object_action(v, 340, pc, id)) return false;
    }
    for (auto oid : ids) {
        tn::ItemInfo i;
        char name[33]{};
        uint32_t owner = 0;
        if (!tn::item(oid, i) || !i.valid || i.stack < 1 || !tag(v, oid, name) || !object_action(v, 29, oid, owner) ||
            owner != pc)
            return false;
        InventoryItem observed;
        observed.id = oid;
        observed.tag = name;
        observed.count = i.stack;
        // Read extra fields only for this quest's reserved identities; no changes to other inventory items, including other
        // mods' equipment.
        if (observed.tag == "kja_s2_carrier" || observed.tag == "kja_ats2_main" || observed.tag == "kja_ats2_off" ||
            observed.tag.compare(0, 5, "kja_n") == 0) {
            if (!durable_shape(oid, observed.base, observed.mv) || !plot_flag(v, oid, observed.plot)) return false;
            for (int k = 0; k < 3; ++k)
                if (!local_number(v, oid, 24 + k, observed.stamp[k])) return false;
        }
        items.push_back(observed);
    }
    return true;
}
inline int count(const std::vector<InventoryItem>& items, const char* name) {
    int result = 0;
    for (const auto& i : items)
        if (i.tag == name) {
            result += i.count;
            if (result > 127) return -1;
        }
    return result;
}
// Actual byte-qualified VM setters rehydrate only missing transient identity. Original customization/properties and
// usability are never rewritten here.
inline bool recover_identity(const tn::Vm& v, std::vector<InventoryItem>& items, int state, int tx) {
    using namespace kja_sbr2_identity;
    // Cleanup may already have cleared Plot before an interrupted DestroyObject. Accept that exact recovery phase without
    // weakening request-phase identity.
    const bool cleanup = (state == 5 && tx == 0) || (state == 6 && tx == 7);
    std::vector<Expected> expected{{"kja_s2_carrier", {8, 3}, {{118, 1, 0}}, 2, !cleanup}};
    bool has_old = false;
    for (const auto& i : items)
        if (i.tag == "kja_ats2_main" || i.tag == "kja_ats2_off") has_old = true;
    if (has_old) {
        StoredDesign old;
        if (!read_stored(v, old)) return false;
        const auto design = seed_design(effective_catalog(), old);
        std::vector<GrantItem> grants;
        if (!grant_plan(effective_catalog(), design, grants) || grants.empty() || grants.size() > 2) return false;
        // Map through persistent numeric campaign keys, never assume GUI ordinals.
        int h1 = -1, c1 = -1, h2 = -1, c2 = -1;
        if (!vm_get_number(v, "KJA_SBR_H1", h1) || !vm_get_number(v, "KJA_SBR_COL1", c1) ||
            !vm_get_number(v, "KJA_SBR_H2", h2) || !vm_get_number(v, "KJA_SBR_COL2", c2))
            return false;
        Shape first, second;
        if (!shape(h1, c1, first)) return false;
        if (grants[0].base_item != first.base || grants[0].mv != first.mv) return false;
        expected.push_back({"kja_ats2_main", first, {{117, 1, h1 * 10 + c1}}, 3, false});
        if (grants.size() == 2) {
            if (!shape(h2, c2, second) || grants[1].base_item != second.base || grants[1].mv != second.mv) return false;
            expected.push_back({"kja_ats2_off", second, {{117, 2, h2 * 10 + c2}}, 3, false});
        } else
            for (const auto& i : items)
                if (i.tag == "kja_ats2_off") return false;
    }
    // Validate all surviving current-transaction new aliases by their immutable generated template tuple too;
    // malformed/duplicate candidates fail closed.
    if (tx > 0 && tx < 7) {
        int typ = 0, a = 0, b = 0;
        if (!vm_get_number(v, "KJA_S2_NEWT", typ) || !vm_get_number(v, "KJA_S2_NEW1", a) ||
            !vm_get_number(v, "KJA_S2_NEW2", b))
            return false;
        for (int hand = 1; hand <= (typ == 3 ? 2 : 1); ++hand) {
            int stamp = hand == 1 ? a : b;
            Shape s;
            if (!shape(stamp / 10, stamp % 10, s)) return false;
            char name[17]{};
            std::snprintf(name, sizeof(name), "kja_n%02d%d_%d", stamp / 10, stamp % 10, hand);
            expected.push_back({name, s, {{0, 0, 0}}, 0, false});
        }
    }
    std::vector<Write> writes;
    if (!plan(items, expected, writes)) return false;
    if (state == 7 || tx == 7)
        for (const auto& w : writes)
            for (const auto& i : items)
                if (i.id == w.object && i.tag != "kja_s2_carrier") return false;
    for (const auto& w : writes) {
        if (!restore_stamp(v, w)) return false;
        for (auto& i : items)
            if (i.id == w.object) i.stamp[w.index - 24] = w.value;
    }
    return true;
}
inline bool schema() {
    if (std::strcmp(cfg.layout_cg, "kjasbr_cg_p") || !resources_native::qualify()) return false;
    if (schema_ok) return true;
    sb::TableApi api{context};
    if (!api.allowed() || !api.exists("globalcat", 2017)) return false;
    kja_saber01::OwnedTable<sb::TableApi> table(api);
    bool ok = false;
    try {
        ok = table.open("globalcat") && kja_sbr2_provider::schema_matches(table);
    } catch (...) {
        ok = false;
    }
    if (!table.close() || !api.healthy()) return false;
    if (!ok) return false;
    for (const char* n : {"kja_s2open", "kja_s2finish", "kja_s2clean"})
        if (!resource_exists(n, 2010)) return false;
    if (!resource_exists("kja_s2_carrier", 2025) || !resource_exists(cfg.layout_cg, 2047)) return false;
    schema_ok = true;
    return true;
}
inline bool run_script(const tn::Vm& v, const char* name, uint32_t pc) {
    if (!voice_native::check.permits(activation_requested) || !pins(v) || !name || !pc || pc == tn::invalid_object ||
        !resource_exists(name, 2010))
        return false;
    if (std::strcmp(name, "kja_s2finish") && std::strcmp(name, "kja_s2clean")) return false;
    char buffer[33]{};
    tn::ExoStr s{};
    tn::copy_name(buffer, name, s);
    bool ok = false;
    __try {
        ok = reinterpret_cast<int(__thiscall*)(uintptr_t, tn::ExoStr*, uint32_t, int)>(0x6fd8d0)(v.vm, &s, pc, 1) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        context.faulted = true;
    }
    tn::restore(v, 0);
    return ok && tn::depth(v) == 0;
}
inline bool show(const tn::Vm& v, uint32_t carrier, uint32_t pc, uintptr_t& owner) {
    owner = 0;
    if (!voice_native::check.permits(activation_requested) || !pins(v) || g_sel.panel || g_panel) return false;
    const int depth = tn::depth(v);
    char empty[33]{};
    tn::ExoStr s{empty, 0};
    bool ok = false;
    __try { // declaration order: item, character, no creation, no upgrade, override.
        ok = tn::push_string(v, &s) && tn::push_int(v, 1) && tn::push_int(v, 1) && tn::push_object(v, pc) &&
             tn::push_object(v, carrier) && tn::run(v, 354, 5) >= 0;
        if (ok) owner = g_sel.panel;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        context.faulted = true;
        ok = false;
    }
    tn::restore(v, depth);
    return ok && owner && tn::depth(v) == depth;
}
struct IO {
    const tn::Vm& vm;
    uint32_t controlled = 0;
    bool protagonist = false;
    kja_sbr2_provider::Frame cached;
    bool set_number(const char* n, int x) { return vm_set_number(vm, n, x); }
    bool get_number(const char* n, int& x) { return vm_get_number(vm, n, x); }
    bool get_boolean(const char* n, int& x) { return global_boolean(vm, n, x); }
    bool script(const char* n, uint32_t pc) { return run_script(vm, n, pc); }
    bool show(uint32_t carrier, uint32_t pc, uintptr_t& owner) { return sbr2host::show(vm, carrier, pc, owner); }
    kja_sbr2_provider::Frame frame() {
        cached = {};
        auto& s = cached.quest;
        if (!protagonist || !pins(vm) || !schema() || !voice_native::qualify() ||
            !voice_native::check.permits(activation_requested))
            return cached;
        uint32_t pc = 0;
        if (!object_action(vm, 548, 0, pc, false) || !pc || pc == tn::invalid_object || pc != controlled) return cached;
        if (!kja_sbr2_provider::bootstrap(*this)) return cached;
        int state = -1, on = 0, revision = 0, tx = -1;
        if (!get_number("KJA_SBR2_STATE", state) || !get_number("KJA_SBR2_ENABLED", on) ||
            !get_number("KJA_S2_SCHEMA", revision) || !get_number("KJA_S2_TX", tx) || state < 0 || state > 7 ||
            on != 1 || revision != 1 || tx < 0 || tx > 7)
            return cached;
        std::vector<InventoryItem> items;
        if (!inventory(vm, pc, items)) return cached;
        if (!recover_identity(vm, items, state, tx)) return cached;
        uint32_t carrier = 0;
        int carrier_count = 0;
        for (const auto& i : items)
            if (i.tag == "kja_s2_carrier") {
                ++carrier_count;
                int a = -1, b = -1;
                if (i.count != 1 || !local_number(vm, i.id, 24, a) || !local_number(vm, i.id, 25, b) || a != 118 ||
                    b != 1)
                    return cached;
                carrier = i.id;
            }
        if (carrier_count > 1) return cached;
        s = {true,
             true,
             false,
             carrier_count == 1,
             kja_sbr2::State(state),
             generation,
             pc,
             carrier,
             kja_sbr2::Disposition::destroy};
        s.parts = count(items, "lspart01") >= 1 && count(items, "lspart02") >= 1 && count(items, "lspart03") >= 1;
        cached.tx = tx;
        const char* crystals[] = {"u_l_colo_06", "u_l_colo_04", "u_l_colo_02", "u_l_colo_01", "u_l_colo_03",
                                  "u_l_colo_05", "u_l_colo_08", "u_l_colo_07", "u_l_colo_10", "u_l_colo_09"};
        for (int c = 0; c < 10; ++c) {
            cached.crystals[c] = count(items, crystals[c]);
            if (cached.crystals[c] < 0) {
                s.valid = false;
                return cached;
            }
        }
        if (state == 1 || state == 2 || state == 3) {
            StoredDesign old;
            if (!read_stored(vm, old)) {
                s.valid = false;
                return cached;
            }
            cached.seed = seed_design(effective_catalog(), old);
        }
        return cached;
    }
    kja_sbr2::Snapshot read_snapshot() { return frame().quest; }
};
} // namespace sbr2host
// Called once from qualified game-thread initialize. A request never acts as release approval: actual effective
// resources, schema, API pins.
inline void configure_rebuild_provider(DWORD game_thread, const char* measured_sha, bool enable, bool qualify_only) {
    sbr2host::context.configure(game_thread, measured_sha, enable || qualify_only);
    sbr2host::activation_requested = enable;
    sbr2host::schema_ok = false;
    sbr2host::resources_native::check.reset();
    sbr2host::voice_native::check.reset();
    notef("SBR2 configured request=%d qualification=%d context=%d reviewed=%d", int(enable), int(qualify_only),
          int(sbr2host::context.allowed()), int(kja_sbr2_voice::reviewed_package));
}
inline void rebuild_provider_loaded() {
    ++sbr2host::generation;
    sbr2host::driver.loaded(g_rebuild_route);
    sbr2host::schema_ok = false;
    sbr2host::next_poll = 0;
    sbr2host::resources_native::check.reset();
    sbr2host::voice_native::check.reset();
}
inline bool rebuild_provider_wants_vm() {
    const auto& voice = sbr2host::voice_native::check;
    return sbr2host::enabled() && !sbr2host::resources_native::check.refused && !voice.refused &&
           !(voice.complete && !voice.permits(sbr2host::activation_requested)) &&
           GetTickCount64() >= sbr2host::next_poll;
}
inline bool rebuild_provider_frame(const tn::Vm& vm, uint32_t controlled_pc, bool protagonist) {
    if (!rebuild_provider_wants_vm()) return false;
    // Never steal legacy writer ownership. Native gate already excluded GUI/dialogue.
    if (g_apply.pending() || g_cmp_apply.pending()) return false;
    sbr2host::next_poll = GetTickCount64() + (sbr2host::resources_native::check.complete ? 500 : 50);
    sbr2host::IO io{vm, controlled_pc, protagonist};
    const auto result = sbr2host::driver.step(io, g_rebuild_route, effective_catalog());
    static kja_sbr2_provider::Tick last = kja_sbr2_provider::Tick::none;
    if (result != last) {
        notef("SBR2 provider result=%d generation=%llu state=%d tx=%d pc=%08x carrier=%08x", int(result),
              sbr2host::generation, int(io.cached.quest.state), io.cached.tx, io.cached.quest.pc,
              io.cached.quest.carrier);
        last = result;
    }
    return result != kja_sbr2_provider::Tick::none;
}
} // namespace kja_sabergui_native
