// Included after CONSOLE04 in DEVCON's existing game-thread command implementation. Exact-image/byte-qualified live
// edits, never a save-file editor.
#include "saberforms_policy_SABERFORMS01_v001.h"
#include "saberforms_pins_SABERFORMS01_v001.h"
#include "saberforms_qualification_FORMS13J_v001.h"
namespace sf01_native {
bool quarantined = false;
struct Lists {
    int classes = 0;
    int count[3]{};
    uint32_t value[3][2048]{};
};
// Recognize only the measured observer; reads do not depend on activation pins.
bool observer_enabled = true, current_pins = true;
bool copy_code(uint32_t at, void* out, unsigned size) {
    __try {
        memcpy(out, reinterpret_cast<const void*>(uintptr_t(at)), size);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool observer_owner(uint32_t at, kja_sf13j::Module& out) {
    HMODULE module = nullptr;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCSTR>(uintptr_t(at)), &module))
        return false;
    char file[MAX_PATH]{};
    const DWORD n = GetModuleFileNameA(module, file, MAX_PATH);
    if (!n || n >= MAX_PATH) return false;
    const char* name = strrchr(file, '\\');
    name = name ? name + 1 : file;
    if (!kja_sf13j::observer_name(name)) return false;
    __try {
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(module);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 0 || dos->e_lfanew > 0x100000) return false;
        const auto* nt =
            reinterpret_cast<const IMAGE_NT_HEADERS32*>(reinterpret_cast<uintptr_t>(module) + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC)
            return false;
        out.base = uint32_t(reinterpret_cast<uintptr_t>(module));
        out.size = nt->OptionalHeader.SizeOfImage;
        strcpy_s(out.name, name);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool code(bool current_read = false) {
    const bool read_only = current_read && current_pins;
    const auto r = kja_sf13j::qualify(kja_sf01::pins, read_only, observer_enabled,
                                      !strcmp(measured_exe_sha, EXPECTED_SHA), quarantined, copy_code, observer_owner);
    static kja_sf13j::Result previous[2]{};
    static bool seen[2]{};
    const int slot = read_only ? 1 : 0;
    static SRWLOCK qualification_log_lock = SRWLOCK_INIT;
    AcquireSRWLockExclusive(&qualification_log_lock);
    if (!seen[slot] || previous[slot].ok != r.ok || previous[slot].detour != r.detour || previous[slot].at != r.at ||
        strcmp(previous[slot].reason, r.reason)) {
        seen[slot] = true;
        previous[slot] = r;
        if (r.ok && r.detour)
            log("SABERFORMS01 qualified=1 detour=observer@0077d120 module=custom-animation-core.dll scope=%s",
                read_only ? "current" : "activation");
        else if (r.ok)
            log("SABERFORMS01 qualified=1 detour=none scope=%s", read_only ? "current" : "activation");
        else
            log("SABERFORMS01 qualified=0 scope=%s reason=%s at=%08x", read_only ? "current" : "activation", r.reason,
                r.at);
    }
    ReleaseSRWLockExclusive(&qualification_log_lock);
    return r.ok;
}
bool lists(uint32_t id, uintptr_t identity, Lists& out) {
    if (!code() || console01_native::identity(id) != identity || !identity) return false;
    __try {
        const auto stats = kja_testkit_native::at<uintptr_t>(identity, 0x1198);
        if (!stats) return false;
        const int classes = kja_testkit_native::at<uint8_t>(stats, 0x8d);
        if (classes < 1 || classes > 3) return false;
        out.classes = classes;
        for (int c = 0; c < classes; ++c) {
            const auto a = stats + 0x90 + c * 0x28;
            const int n = kja_testkit_native::at<int>(a, 4), cap = kja_testkit_native::at<int>(a, 8);
            const auto data = kja_testkit_native::at<uintptr_t>(a, 0);
            if (n < 0 || n > 2048 || cap < n || cap > 4096 || (n && !data)) return false;
            out.count[c] = n;
            for (int i = 0; i < n; ++i) out.value[c][i] = kja_testkit_native::at<uint32_t>(data, i * 4);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
unsigned mask(const Lists& v) {
    unsigned out = 0;
    for (int c = 0; c < v.classes; ++c)
        for (int i = 0; i < v.count[c]; ++i) {
            const auto f = v.value[c][i];
            if (f >= 258 && f <= 268) out |= 1u << (f - 258);
        }
    return out;
}
bool current(uint32_t id, uintptr_t identity, unsigned& form, bool& eligible) {
    if (!code(true) || console01_native::identity(id) != identity || !identity) return false;
    __try {
        form = kja_testkit_native::at<unsigned>(identity, 0x1110);
        eligible = reinterpret_cast<int(__thiscall*)(uintptr_t)>(0x5763e0)(identity) != 0;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool activate(uint32_t id, uintptr_t identity, unsigned form) {
    if (!code() || console01_native::identity(id) != identity || !identity) return false;
    __try {
        const auto app = *reinterpret_cast<uintptr_t*>(0xa1b4a4),
                   srv = app ? kja_testkit_native::at<uintptr_t>(app, 8) : 0;
        const auto cli = app ? kja_testkit_native::at<uintptr_t>(app, 4) : 0;
        if (!srv || !cli || reinterpret_cast<unsigned(__thiscall*)(uintptr_t)>(0x51c8f0)(srv) != id) return false;
        const auto cc = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x73f450)(cli);
        if (!cc || reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x77d800)(cc) != identity) return false;
        // Same routine as 007791a0's form branch: server CurrentForm, client +d8 and native TLK announcement.
        reinterpret_cast<void(__thiscall*)(uintptr_t, unsigned, unsigned)>(0x77d120)(cc, form, 0);
        return kja_testkit_native::at<unsigned>(identity, 0x1110) == form;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        quarantined = true;
        return false;
    }
}
bool erase(uint32_t id, uintptr_t identity, unsigned wanted) {
    Lists before{}, after{};
    if (!lists(id, identity, before)) return false;
    __try {
        const auto stats = kja_testkit_native::at<uintptr_t>(identity, 0x1198);
        for (int c = 0; c < before.classes; ++c)
            for (int i = before.count[c] - 1; i >= 0; --i) {
                const auto f = before.value[c][i];
                if (f >= 258 && f <= 268 && (wanted & (1u << (f - 258))))
                    reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(0x49b840)(stats + 0x90 + c * 0x28, i);
            }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        quarantined = true;
        return false;
    }
    if (!lists(id, identity, after) || after.classes != before.classes) {
        quarantined = true;
        return false;
    }
    // Prove every retained row, including non-form powers, keeps its order and identity.
    for (int c = 0; c < before.classes; ++c) {
        int at = 0;
        for (int i = 0; i < before.count[c]; ++i) {
            const auto f = before.value[c][i];
            if (f >= 258 && f <= 268 && (wanted & (1u << (f - 258)))) continue;
            if (at >= after.count[c] || after.value[c][at++] != f) {
                quarantined = true;
                return false;
            }
        }
        if (at != after.count[c]) {
            quarantined = true;
            return false;
        }
    }
    return (mask(after) & wanted) == 0;
}
}
bool sf01_ready = false, sf01_practice = true, sf01_keys = true, sf01_trace = true;
unsigned sf01_dik[2] = {0x1b, 0x1a}, sf01_pending = 0;
uint64_t sf01_at = 0, sf01_last = 0;
uint32_t sf01_actor = 0, sf01_area = 0;
uintptr_t sf01_identity = 0;
int sf01_group = 0;
void sf01_configure() {
    if (sf01_ready) return;
    sf01_ready = true;
    wchar_t ini[MAX_PATH]{};
    path(ini, L"kja_bridge.ini");
    sf01_native::observer_enabled = GetPrivateProfileIntW(L"kja", L"saberforms_observer_detour", 1, ini) != 0;
    sf01_native::current_pins = GetPrivateProfileIntW(L"kja", L"saberforms_current_read_pins", 1, ini) != 0;
    log("SABERFORMS01 qualification_config observer_detour=%d current_read_pins=%d", int(sf01_native::observer_enabled),
        int(sf01_native::current_pins));
    sf01_practice = GetPrivateProfileIntW(L"kja", L"saberforms_practice", 1, ini) != 0;
    sf01_keys = GetPrivateProfileIntW(L"kja", L"saberforms_keys", 1, ini) != 0;
    sf01_trace = GetPrivateProfileIntW(L"kja", L"saberforms_trace", 1, ini) != 0;
    sf01_dik[0] = GetPrivateProfileIntW(L"kja", L"saberforms_next_dik", 0x1b, ini);
    sf01_dik[1] = GetPrivateProfileIntW(L"kja", L"saberforms_prev_dik", 0x1a, ini);
    sf01_group = int(GetPrivateProfileIntW(L"kja", L"saberforms_cycle_group", 0, ini));
    if (sf01_group < 0 || sf01_group > 2) sf01_group = 0;
    for (int n = 0; n < 2; ++n) {
        const auto k = sf01_dik[n];
        bool free = input01.valid && k > 0 && k < 256 && k != sf01_dik[1 - n];
        for (int c = 0; c < 3 && free; ++c)
            free = input01.action[c][k].empty() && input01.native_action[c][k] < 0 &&
                   input01.owners[c][k] == kja_input::K2;
        const auto vk = MapVirtualKeyW(k, MAPVK_VSC_TO_VK_EX);
        if (vk == devcon_cfg.key || vk == toggle_vk || vk == pause_vk || vk == testkit_vk) free = false;
        for (const wchar_t* option : {L"debug_form_vk", L"debug_script_vk", L"debug_script2_vk", L"heat01_vent_vk"})
            if (vk && GetPrivateProfileIntW(L"kja", option, 0, ini) == vk) free = false;
        if (k >= 0x3b && k <= 0x58) free = false; // console F-key macros and debug keys are never candidates
        if (!free) {
            log("SABERFORMS01 binding refused direction=%d dik=%u reason=occupied_or_invalid", n, k);
            sf01_dik[n] = 0;
        }
    }
    log("SABERFORMS01 config v001 practice=%d keys=%d next_dik=%u prev_dik=%u group=%d trace=%d qualified=%d",
        int(sf01_practice), int(sf01_keys), sf01_dik[0], sf01_dik[1], sf01_group, int(sf01_trace),
        int(sf01_native::code()));
}
bool sf01_gate(const kja_script::Sample& scene) {
    auto g = qs01_gate(scene);
    g.keys = sf01_keys;
    g.pause_keys = false;
    return kja_qs01::gate(g) == kja_qs01::Block::none && !devcon_capture() && sf01_native::code();
}
void sf01_keyboard(kja::KeyEvent** pack, uint32_t* count, const kja_script::Sample& scene) {
    if (!sf01_ready || !sf01_gate(scene) || !pack || !*pack || !count || *count > 256) return;
    uint32_t kept = 0;
    for (uint32_t i = 0; i < *count; ++i) {
        const auto e = (*pack)[i];
        int n = e.offset == sf01_dik[0] && sf01_dik[0] ? 0 : e.offset == sf01_dik[1] && sf01_dik[1] ? 1 : -1;
        // DEVCON's ordinary scan filter runs AFTER this handler. An armed picker owns its keys first.
        if (n >= 0 && spawnpick_scan(e.offset)) {
            (*pack)[kept++] = e;
            continue;
        }
        if (n >= 0 && (e.data & 0x80)) {
            sf01_pending = n + 1;
            sf01_at = GetTickCount64();
            sf01_actor = polled_equipment.player_id;
            sf01_identity = console01_native::identity(sf01_actor);
            sf01_area = combat_stream.state.area_id;
            continue;
        }
        (*pack)[kept++] = e;
    }
    *count = kept;
}
bool sf01_rows(unsigned wanted) {
    static const char* labels[] = {"FORM_SABER_I_SHII_CHO",   "FORM_SABER_II_MAKASHI", "FORM_SABER_III_SORESU",
                                   "FORM_SABER_IV_ATARU",     "FORM_SABER_V_SHIEN",    "FORM_SABER_VI_NIMAN",
                                   "FORM_SABER_VII_JUYO",     "FORM_FORCE_I_FOCUS",    "FORM_FORCE_II_POTENCY",
                                   "FORM_FORCE_III_AFFINITY", "FORM_FORCE_IV_MASTERY"};
    for (int n = 0; n < 11; ++n)
        if (wanted & (1u << n)) {
            char label[192]{}, type[192]{};
            if (!console03_native::code() || !console03_native::cell(258 + n, "label", label) ||
                strcmp(label, labels[n]) || !console03_native::cell(258 + n, "usertype", type) || strcmp(type, "6"))
                return false;
        }
    return true;
}
bool sf01_cycle(uint32_t actor, uintptr_t identity, int direction, int which) {
    sf01_native::Lists values{};
    unsigned current = 0;
    bool eligible = false;
    if (!sf01_native::lists(actor, identity, values) || !sf01_native::current(actor, identity, current, eligible))
        return false;
    const auto known = sf01_native::mask(values);
    const unsigned target = kja_sf01::next(current, known, direction, which);
    const bool ok = target && sf01_rows(1u << (target - 258)) && sf01_native::activate(actor, identity, target);
    log("SABERFORMS01 cycle actor=%08x old=%u requested=%u known=%03x direction=%d group=%d native=%d onscreen=native_TLK",
        actor, current, target, known, direction, which, int(ok));
    return ok;
}
bool sf01_execute(const std::string& text) {
    auto a = kja_devcon::parse(text);
    if (a.words.empty()) return false;
    const auto cmd = kja_devcon::lower(a.words[0]);
    const bool help = cmd == "help" && a.words.size() == 2 &&
                      (kja_devcon::lower(a.words[1]) == "giveforms" || kja_devcon::lower(a.words[1]) == "takeforms" ||
                       kja_devcon::lower(a.words[1]) == "formnext" || kja_devcon::lower(a.words[1]) == "formprev");
    if (cmd != "giveforms" && cmd != "takeforms" && cmd != "formnext" && cmd != "formprev" && !help) return false;
    auto result = [&](const std::string& s) {
        devcon_print("SABERFORMS01 " + cmd + " " + s);
        return true;
    };
    if (help)
        return result(
            "giveforms saber|force|all; takeforms saber|force|all removes that group's known forms (including originally learned forms); formnext/formprev [saber|force|all]; live controlled player only; never writes a save file");
    sf01_configure();
    if (!a.error.empty()) return result("refused: " + a.error);
    const bool cycle = cmd == "formnext" || cmd == "formprev";
    const int which = a.words.size() == 2            ? kja_sf01::group(kja_devcon::lower(a.words[1]).c_str())
                      : cycle && a.words.size() == 1 ? 0
                                                     : -1;
    if (which < 0) return result("refused: expected saber|force|all");
    if ((cycle && !sf01_keys) || (!cycle && !sf01_practice) || !sf01_native::code())
        return result("refused: INI disabled or exact-image/native-byte qualification failed");
    devcon_native::Position p{};
    kja_testkit_native::Vm vm{};
    std::string why;
    if (!console03_open(p, vm, why)) return result("refused: " + why);
    const auto identity = console01_native::identity(p.actor);
    if (cycle)
        return result(sf01_cycle(p.actor, identity, cmd == "formnext" ? 1 : -1, which)
                          ? "native selection accepted"
                          : "refused: no owned form or native selection unavailable");
    const unsigned wanted = kja_sf01::group_mask(which);
    if (!sf01_rows(wanted) || !sf01_native::code())
        return result("refused: loaded form labels/usertype or code differ; no changes");
    sf01_native::Lists before{}, after{};
    if (!sf01_native::lists(p.actor, identity, before)) return result("refused: known-spell lists unqualified");
    const auto old = sf01_native::mask(before);
    if (cmd == "takeforms") {
        unsigned selected = 0;
        bool eligible = false;
        if (!sf01_native::current(p.actor, identity, selected, eligible))
            return result("refused: CurrentForm unavailable");
        if (selected >= 258 && selected <= 268 && (wanted & (1u << (selected - 258))) &&
            !sf01_native::activate(p.actor, identity, 0))
            return result("refused: active form could not be cleared natively");
        if (!sf01_native::erase(p.actor, identity, wanted))
            return result("partial/refused: native removal/readback failed; session quarantined");
    } else {
        for (int n = 0; n < 11; ++n)
            if ((wanted & (1u << n)) && !(old & (1u << n))) {
                int unused = 0, got = 0;
                if (!console03_call(vm, p, p.actor, identity, 787, console03_native::Shape::spell_grant, 258 + n,
                                    unused) ||
                    !console03_call(vm, p, p.actor, identity, 784, console03_native::Shape::spell_read, 258 + n, got) ||
                    !got)
                    return result("partial/refused: GrantSpell row=" + std::to_string(258 + n) + " " +
                                  console03_native::failure);
            }
    }
    if (!sf01_native::lists(p.actor, identity, after)) return result("partial: final list readback unavailable");
    const auto now = sf01_native::mask(after);
    const bool ok = cmd == "takeforms" ? (now & wanted) == 0 : (now & wanted) == wanted;
    return result("actor=" + std::to_string(p.actor) + " old_mask=" + std::to_string(old) +
                  " requested_mask=" + std::to_string(wanted) + " readback_mask=" + std::to_string(now) +
                  " verified=" + std::to_string(ok) + " source=live_K2_known_spells save_file_writes=0");
}
void sf01_tick() {
    sf01_configure();
    const auto scene = kja_script::read();
    const auto now = GetTickCount64();
    if (sf01_pending) {
        const int direction = sf01_pending == 1 ? 1 : -1;
        sf01_pending = 0;
        devcon_native::Position p{};
        if (sf01_gate(scene) && now >= sf01_at && now - sf01_at <= 500 && now - sf01_last >= 120 &&
            devcon_native::idle() && devcon_native::position(p) && p.actor == sf01_actor && p.area == sf01_area &&
            console01_native::identity(p.actor) == sf01_identity) {
            sf01_last = now;
            sf01_cycle(p.actor, sf01_identity, direction, sf01_group);
        } else
            log("SABERFORMS01 cycle dropped reason=gate_scope_age_or_guard");
    }
    if (!sf01_trace || !native_enabled || scene.loading || scene.no_world || scene.fault) return;
    const auto actor = polled_equipment.player_id;
    const auto identity = console01_native::identity(actor);
    unsigned form = 0;
    bool eligible = false;
    if (!sf01_native::current(actor, identity, form, eligible)) return;
    static uint32_t lastActor = ~0u, lastForm = ~0u;
    static bool lastEligible = false;
    if (actor != lastActor || form != lastForm || eligible != lastEligible) {
        lastActor = actor;
        lastForm = form;
        lastEligible = eligible;
        log("SABERFORMS01 native_state actor=%08x CurrentForm=%u saber_eligible=%d source=K2_0077d120_or_quickmenu numerical_buffs=K2 extra_round=%u",
            actor, form, int(eligible),
            kja_tempo::saberforms_juyo ? kja_sf01::juyo_extra(form, eligible ? 3u : 1u) : 0u);
    }
    static uint32_t lastRoll = 0;
    const auto& roll = kja_cb_native::last_roll;
    if (roll.count != lastRoll) {
        lastRoll = roll.count;
        const auto used = roll.form;
        const bool can = roll.form_eligible;
        log("SABERFORMS01 K2_roll serial=%u actor=%08x form=%u eligible=%d d20=%d bonus=%d defense=%d result=%d damage=%d native_attack=006e0b10 native_damage=006e1540",
            roll.count, roll.attacker, used, int(can), roll.natural, roll.bonus, roll.defense, roll.result, roll.total);
    }
}
