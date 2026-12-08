#pragma once
#include "../../protocol/kja_form_rules_FORM02_v001.h"
#include "equipment_v001.h"
#include "style_buffs_FORM02_v001.h"
#include "perf_io_PERF106_v001.h"
#include <windows.h>
#include <cstdio>
namespace kja_form_native {
using namespace kja_form_rules;
inline Table rules;
inline Memory memory;
inline Settler settle;
inline bool enabled = false, faulted = false, loaded = false, live_off = false, was_player = false, was_loading = true,
            save_seen = false;
inline bool last_active = false, announced_context = false, suspended = false, last_soresu = false, rule_switch = true,
            deferred_logged = false;
inline Setup last_setup, deferred_setup;
inline DWORD thread = 0;
inline bool (*requested)() = nullptr;
inline wchar_t rule_path[MAX_PATH]{}, bridge_ini[MAX_PATH]{};
// The three [kja] switches below were read with GetPrivateProfileIntW on every frame (0.37-0.74 ms median, max 19 ms
// measured on the 22 KB kja_bridge.ini). They are now re-read only when the file changes (metadata query at most once a
// second while it is cold; see IniStamp) or on a fresh player/world; the per-frame assignments are unchanged.
inline kja_perf106::IniStamp switch_stamp;
inline bool switch_live_off = false, switch_style = false, switch_rules = false;
inline uint32_t switch_reads = 0;
inline void sample_switches(uint64_t now_ms) {
    if (switch_stamp.due(bridge_ini, now_ms, 1000)) {
        ++switch_reads;
        switch_live_off = GetPrivateProfileIntW(L"kja", L"form_rules_live_off", 0, bridge_ini) != 0;
        switch_style = GetPrivateProfileIntW(L"kja", L"style_buffs", 0, bridge_ini) != 0;
        switch_rules = GetPrivateProfileIntW(L"kja", L"form_rules", 0, bridge_ini) != 0;
    }
}
inline unsigned area = KJA_ITEM_NONE, player_id = KJA_ITEM_NONE;
inline std::string player_key, module;
struct Feedback {
    unsigned id;
    const char* script;
};
inline std::vector<Feedback> pending;
using UI = void(__thiscall*)(uintptr_t, unsigned, uintptr_t);
inline UI ui_original = nullptr;
inline uintptr_t script_resume = kja_form02_address(0x006910d4);
inline bool live() {
    return requested && requested();
}
inline bool active() {
    return enabled && rule_switch && !faulted && GetCurrentThreadId() == thread && (live() || live_off);
}
inline void fault() {
    kja_style_native::remove_owner("fault");
    faulted = true;
    KJA_FORM_LOG("FORM02 fault; effects removed where signature matched; fail-open disabled");
}
inline uintptr_t server_creature(uintptr_t cc) {
    return reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(kja_form02_address(0x77d800))(cc);
}
inline std::string key_for(uintptr_t c, unsigned id) {
    const bool pc = kja_style_native::field<unsigned>(c, 0x1200) != 0;
    auto srv = kja_style_native::server();
    auto party = srv ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(kja_form02_address(0x51c8d0))(srv) : 0;
    int npc =
        party ? reinterpret_cast<int(__thiscall*)(uintptr_t, unsigned)>(kja_form02_address(0x5fdbf0))(party, id) : -1;
    if (pc || npc >= 0) return identity(pc, npc, {});
    // GetTag 00689560: creature game-object CExoString at +18.
    auto raw =
        srv ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, unsigned)>(kja_form02_address(0x51c0a0))(srv, id) : 0;
    if (!raw) return {};
    auto p = kja_style_native::field<uintptr_t>(raw, 0x18);
    unsigned n = kja_style_native::field<unsigned>(raw, 0x1c);
    return p && n && n <= 256 ? identity(false, -1, std::string(reinterpret_cast<char*>(p), n)) : std::string();
}
inline void forget(const std::string& key, const char* why) {
    unsigned f = memory.get(key);
    if (f) {
        KJA_FORM_LOG("FORM02 forget key=%s form=%u reason=%s", key.c_str(), f, why);
        memory.forget(key);
    }
}
inline void forget_all(const char* why) {
    while (!memory.forms.empty()) forget(memory.forms.begin()->first, why);
}
inline void queue_feedback(unsigned id, const char* script) {
    if (pending.size() < 8) pending.push_back({id, script});
}
inline void reload() {
    FILE* f = _wfopen(rule_path, L"rb");
    if (!f) {
        KJA_FORM_LOG("FORM02 rules accepted=0 keep_valid=%d reason=missing", int(rules.valid));
        return;
    }
    char text[16386]{};
    size_t n = fread(text, 1, sizeof(text) - 1, f);
    bool ok = !ferror(f);
    fclose(f);
    std::string why;
    loaded = ok && parse(std::string(text, n), rules, why);
    // Permit the seven practice forms on all lightsaber shapes. K2 still decides native numerical-bonus eligibility; no
    // form effect is synthesized here.
    const bool sf_equipment = GetPrivateProfileIntW(L"kja", L"saberforms_equipment", 1, bridge_ini) != 0;
    if (loaded && sf_equipment)
        for (int n = 0; n < 7; ++n) {
            rules.mask[n] |= single | staff | dual;
            rules.stances[n] |= single | staff | dual;
        }
    KJA_FORM_LOG("SABERFORMS01 equipment enabled=%d loaded=%d masks=single,dual,staff buffs=native_K2",
                 int(sf_equipment), int(loaded));
    if (loaded && !rules.restore) forget_all("disabled");
    KJA_FORM_LOG(
        "FORM02 rules accepted=%d keep_valid=%d forms=%u,%u,%u,%u,%u,%u,%u stances=%u,%u,%u,%u,%u,%u,%u buffs=%d profile=%s soresu_mode=%s reason=%s",
        int(loaded), int(rules.valid), rules.mask[0], rules.mask[1], rules.mask[2], rules.mask[3], rules.mask[4],
        rules.mask[5], rules.mask[6], rules.stances[0], rules.stances[1], rules.stances[2], rules.stances[3],
        rules.stances[4], rules.stances[5], rules.stances[6], int(rules.buffs), profile_name(rules.profile),
        rules.soresu_stack ? "stack" : "replace", why.c_str());
}
inline bool refuse_inner(uintptr_t c, unsigned form) {
    if (!enabled || faulted || GetCurrentThreadId() != thread || form < 258 || form > 268) return false;
    unsigned id = kja_style_native::field<unsigned>(c, 4);
    auto srv = kja_style_native::server();
    if (!srv || id != reinterpret_cast<unsigned(__thiscall*)(uintptr_t)>(kja_form02_address(0x51c8f0))(srv))
        return false;
    auto key = key_for(c, id);
    forget(key, "activation");
    if (!active() || !rules.valid) return false;
    kja_loadout e{};
    if (!kja_equip::read(c, id, e)) return false;
    auto shape = classify_for(rules, e.right.weapon_class, e.left.weapon_class);
    if (decide(rules, true, true, true, form, shape) != refuse) return false;
    queue_feedback(id, "kja_frmdeny2");
    KJA_FORM_LOG("FORM02 refuse id=%08x key=%s form=%u shape=%s current=%u onscreen=1", id, key.c_str(), form,
                 name(shape), kja_active_form(&e));
    return true;
}
inline bool __cdecl refuse_write(uintptr_t c, unsigned form) {
    __try {
        return refuse_inner(c, form);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault();
        return false;
    }
}
inline void __fastcall ui_dispatch(uintptr_t cc, uintptr_t, unsigned form, uintptr_t argument) {
    bool denied = false;
    __try {
        if (enabled) denied = refuse_write(server_creature(cc), form & 0xdfffffffu);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault();
    }
    if (!denied) ui_original(cc, form, argument);
}
__declspec(naked) inline void script_store() {
    // clang-format off
    __asm {
        pushfd
        pushad
        push eax
        push edx
        call refuse_write
        add esp,8
        test eax,eax
        jnz denied
        popad
        popfd
        mov dword ptr [edx+1110h],eax
        jmp dword ptr [script_resume]
    denied:
        popad
        popfd
        jmp dword ptr [script_resume]
    }
    // clang-format on
}
inline bool install() {
    const unsigned char ui[5] = {0x55, 0x8b, 0xec, 0x6a, 0xff}, vm[6] = {0x89, 0x82, 0x10, 0x11, 0, 0};
    void* a = reinterpret_cast<void*>(kja_form02_address(0x7791a0));
    void* b = reinterpret_cast<void*>(kja_form02_address(0x6910ce));
    if (memcmp(a, ui, 5) || memcmp(b, vm, 6)) return false; // Never chain a foreign detour.
    auto code = static_cast<unsigned char*>(VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!code) return false;
    memcpy(code, ui, 5);
    code[5] = 0xe9;
    unsigned d = kja_form02_address(0x7791a5) - unsigned(reinterpret_cast<uintptr_t>(code + 10));
    memcpy(code + 6, &d, 4);
    DWORD old = 0, pa = 0, pb = 0;
    if (!VirtualProtect(code, 16, PAGE_EXECUTE_READ, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    if (!VirtualProtect(a, 5, PAGE_EXECUTE_READWRITE, &pa)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    if (!VirtualProtect(b, 6, PAGE_EXECUTE_READWRITE, &pb)) {
        VirtualProtect(a, 5, pa, &old);
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    ui_original = reinterpret_cast<UI>(code);
    unsigned char jump[6] = {0xe9, 0, 0, 0, 0, 0x90};
    d = unsigned(reinterpret_cast<uintptr_t>(&ui_dispatch)) - kja_form02_address(0x7791a5);
    memcpy(jump + 1, &d, 4);
    memcpy(a, jump, 5);
    d = unsigned(reinterpret_cast<uintptr_t>(&script_store)) - kja_form02_address(0x6910d3);
    memcpy(jump + 1, &d, 4);
    memcpy(b, jump, 6);
    VirtualProtect(a, 5, pa, &old);
    VirtualProtect(b, 6, pb, &old);
    FlushInstructionCache(GetCurrentProcess(), code, 16);
    FlushInstructionCache(GetCurrentProcess(), a, 5);
    FlushInstructionCache(GetCurrentProcess(), b, 6);
    return true;
}

inline void configure(const wchar_t* directory, DWORD game_thread, bool on, bool (*is_requested)()) {
    thread = game_thread;
    requested = is_requested;
    swprintf_s(rule_path, L"%s\\kja_form_rules.ini", directory);
    swprintf_s(bridge_ini, L"%s\\kja_bridge.ini", directory);
    switch_stamp.invalidate();
    enabled = on;
    if (on && !install()) {
        enabled = false;
        KJA_FORM_LOG("FORM02 hooks rejected: byte conflict; rules disabled");
    }
    KJA_FORM_LOG("FORM02 enabled=%d ui=007791a0 vm_store=006910ce", int(enabled));
}
inline bool save_load_flag() {
    // PrepareSaveLoad 0052fb80 sets party+1a0 (internal server+1f254). PlaceActivePartyAfterModuleLoad 005f9a20 clears
    // it after restoring positions. Unlike FORM01's generic loading interval, this distinguishes saved games.
    auto srv = kja_style_native::server();
    auto p = srv ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(kja_form02_address(0x51c8d0))(srv) : 0;
    return p && kja_style_native::field<unsigned>(p, 0x1a0) != 0;
}
inline void context_inner(bool loading, bool present) {
    if (!enabled || faulted || GetCurrentThreadId() != thread) return;
    bool saved = save_load_flag();
    if (saved && !save_seen) {
        forget_all("load");
        kja_style_native::discard("load");
        settle.reset();
        announced_context = false;
        was_loading = true;
    }
    save_seen = saved;
    if (loading || !present) {
        if (!was_loading) kja_style_native::discard("module");
        was_player = false;
        was_loading = true;
        pending.clear();
        settle.reset();
        announced_context = false;
        suspended = false;
    }
}
inline void context(bool loading, bool present) {
    __try {
        context_inner(loading, present);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault();
    }
}
inline bool set_native(uintptr_t cc, uintptr_t c, unsigned form) {
    if (!cc || server_creature(cc) != c || !kja_style_native::field<uintptr_t>(cc, 0x68)) return false;
    reinterpret_cast<void(__thiscall*)(uintptr_t, unsigned, unsigned)>(kja_form02_address(0x77d120))(cc, form, 0);
    c = server_creature(cc);
    return c && kja_style_native::field<unsigned>(c, 0x1110) == form;
}
inline void refresh_form(kja_loadout& e) {
    auto c = kja_style_native::creature(e.player_id);
    kja_set_form(&e, 0, 0);
    if (!c) return;
    const unsigned raw = kja_style_native::field<unsigned>(c, 0x1110);
    const bool eligible = reinterpret_cast<int(__thiscall*)(uintptr_t)>(kja_form02_address(0x5763e0))(c) != 0;
    kja_set_form(&e, raw, KJA_FORM_READ_VALID | (eligible ? KJA_FORM_SABER_ELIGIBLE : 0));
}
inline void restore(uintptr_t cc, uintptr_t c, kja_loadout& e, const std::string& key, Shape shape) {
    unsigned f = memory.get(key);
    if (!f) return;
    auto stats = kja_style_native::field<uintptr_t>(c, 0x1198);
    bool has = stats && reinterpret_cast<int(__thiscall*)(uintptr_t, unsigned, unsigned, unsigned)>(
                            kja_form02_address(0x6bd9c0))(stats, 0, f, 0) != 0;
    if (!has) {
        forget(key, "hasspell");
        return;
    }
    bool done = set_native(cc, c, f);
    KJA_FORM_LOG("FORM02 restore id=%08x key=%s form=%u shape=%s native=%d hasspell=1", e.player_id, key.c_str(), f,
                 name(shape), int(done));
    if (done) {
        memory.forget(key);
        refresh_form(e);
    }
}
inline void poll_inner(uintptr_t cc, uintptr_t c, kja_loadout& e, bool gui, bool tempo_active, bool offhand_active,
                       bool combat, uint64_t frame, const char* module_name) {
    const unsigned next_area = kja_style_native::field<unsigned>(c, 0x90);
    auto key = key_for(c, e.player_id);
    bool world_change = was_loading || next_area != area || module != module_name;
    bool control_change = was_player && e.player_id != player_id && !world_change;
    bool fresh = !was_player || world_change || e.player_id != player_id;
    if (world_change)
        kja_style_native::discard(module != module_name ? "module" : "area");
    else if (control_change)
        kja_style_native::remove_owner("control");
    if (fresh) {
        reload();
        switch_stamp.invalidate();
        settle.reset();
        suspended = false;
        announced_context = false;
        deferred_logged = false;
        area = next_area;
        player_id = e.player_id;
        player_key = key;
        module = module_name;
        was_loading = false;
        was_player = true;
    }
    // Switches are sampled on the game thread; changing ini gates removes effects.
    sample_switches(GetTickCount64()); // Cached; was 3 INI reads per frame
    live_off = switch_live_off;
    kja_style_native::enabled = switch_style;
    rule_switch = switch_rules;
    bool rule_state = active();
    if (!kja_valid_loadout(&e) || (kja_form_read_flags(&e) & KJA_FORM_READ_VALID) == 0) return;
    Setup setup{classify_for(rules, e.right.weapon_class, e.left.weapon_class),
                pair(e.right.weapon_class, e.left.weapon_class)};
    if (!rule_state) {
        kja_style_native::remove_owner("live_off");
        restore(cc, c, e, key, setup.shape);
        last_active = false;
        settle.reset();
        return;
    }
    if (!last_active) {
        settle.reset();
        last_active = true;
    }
    if (!rules.restore) forget_all("disabled");
    // Gate changes/faults may remove during inventory; shape-driven changes may not.
    if (!kja_style_native::enabled || !rules.buffs) kja_style_native::remove_owner("disabled");
    bool ready = settle.update(setup, GetTickCount64(), rules, gui);
    if (!ready) {
        if (gui && rules.defer && (!deferred_logged || setup != deferred_setup)) {
            KJA_FORM_LOG("FORM02 settle id=%08x shape=%s held_ms=%llu deferred=inventory", e.player_id,
                         name(setup.shape), GetTickCount64() - settle.since);
            deferred_setup = setup;
            deferred_logged = true;
        }
        // Verify the previous settled plan every frame; inventory never selects an intermediate shape.
        if (announced_context)
            kja_style_native::tick(rules, last_setup, kja_active_form(&e), e.player_id, area, key, rule_state, live(),
                                   tempo_active, offhand_active, combat, frame);
        return;
    }
    if (deferred_logged || !announced_context || setup != last_setup)
        KJA_FORM_LOG("FORM02 settle id=%08x shape=%s held_ms=%llu deferred=0", e.player_id, name(setup.shape),
                     GetTickCount64() - settle.since);
    deferred_logged = false;
    unsigned f = kja_active_form(&e);
    auto decision = decide(rules, true, true, false, f, setup.shape);
    if (decision == cancel) {
        bool done = set_native(cc, c, 0);
        if (done && rules.restore) memory.remember(key, f);
        KJA_FORM_LOG("FORM02 drop id=%08x key=%s form=%u shape=%s reason=equipment_or_state native=%d remembered=%u",
                     e.player_id, key.c_str(), f, name(setup.shape), int(done), memory.get(key));
        if (done) {
            queue_feedback(e.player_id, "kja_frmdrop2");
            refresh_form(e);
        }
    } else if ((setup.shape == single || setup.shape == single_left) && rules.restore)
        restore(cc, c, e, key, setup.shape);
    bool now_suspend = decision == suspend;
    if (now_suspend && !suspended)
        KJA_FORM_LOG("FORM02 suspend id=%08x key=%s form=%u shape=none", e.player_id, key.c_str(), f);
    suspended = now_suspend;
    bool soresu = kja_active_form(&e) == 260;
    if (rules.announce && rules.buffs && kja_style_native::enabled && announced_context &&
        (setup.shape == dual || setup.shape == staff) && (!soresu || rules.soresu_stack) &&
        (setup.shape != last_setup.shape || (last_soresu && !soresu)))
        queue_feedback(e.player_id, setup.shape == dual ? "kja_style_dual" : "kja_style_staff");
    announced_context = true;
    last_setup = setup;
    last_soresu = soresu;
    kja_style_native::tick(rules, setup, kja_active_form(&e), e.player_id, area, key, rule_state, live(), tempo_active,
                           offhand_active, combat, frame);
}
inline void poll(uintptr_t cc, uintptr_t c, kja_loadout& e, bool gui, bool tempo_active, bool offhand_active,
                 bool combat, uint64_t frame, const char* module_name) {
    if (!enabled || faulted || GetCurrentThreadId() != thread) return;
    __try {
        poll_inner(cc, c, e, gui, tempo_active, offhand_active, combat, frame, module_name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault();
    }
}
inline int run_feedback(unsigned id, const char* script) {
    struct Exo {
        const char* p;
        unsigned len;
    };
    Exo s{script, unsigned(strlen(script))};
    __try {
        auto vm = kja_style_native::field<uintptr_t>(kja_form02_address(0xa1b4a8), 0);
        return vm ? reinterpret_cast<int(__thiscall*)(uintptr_t, Exo*, unsigned, int)>(kja_form02_address(0x6fd8d0))(
                        vm, &s, id, 1)
                  : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
inline void feedback(unsigned current_id) {
    if (GetCurrentThreadId() != thread) return;
    auto work = pending;
    pending.clear();
    for (const auto& p : work)
        if (p.id == current_id)
            KJA_FORM_LOG("FORM02 feedback script=%s result=%d", p.script, run_feedback(p.id, p.script));
}
}
