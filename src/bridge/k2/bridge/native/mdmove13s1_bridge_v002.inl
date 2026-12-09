// Included after MELEE01 and FEATS02; all native calls reuse qualified adapters.
#include "../base/protocol/mdmove13s1_wire_v002.h"
#include "kungfu01_policy_v001.h"
#include "guard_preferences_OPTIONSPAIR150_v001.h"
// Console bind restore runs later, so check persisted F-key claims here.
bool keybind50_console_reserved(int key);
static const bool keybind50_console_reserved_hooked =
    (keybind50_console_reserved_fn = &keybind50_console_reserved, true);
bool keybind50_console_reserved(int key) {
    if (!kja_input::function_key(key)) return false;
    if (key == 0x43 || key == 0x58) return true; // CONSOLE02 fixed reservations.
    const std::wstring filename = std::wstring(directory) + L"\\kja_console_history.txt";
    if (GetFileAttributesW(filename.c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    std::string history;
    if (!console02_read(filename, history, 200 * 501)) return true;
    std::istringstream stream(history);
    std::string line;
    while (std::getline(stream, line)) {
        if (line.compare(0, 6, "#bind ")) continue;
        const auto args = kja_devcon::parse(line.substr(1));
        if (args.words.size() >= 3 && kja_input::key_code(args.words[1]) == key) return true;
    }
    return false;
}
namespace { // Same unnamed namespace as the forward declaration beside keys
// [bindings] in <campaign>\patches\kja_gameplay_options.ini (player-owned).
//   block = a keyboard key, MOUSE2..MOUSE5 or NONE (missing = as before: K2 Controls menu, else CapsLock)
//   block_on_rmb = 1: block = MOUSE2 (right mouse) when block= is missing; the right button's saber throw / alt attack / kick
//                  then move to alt_attack (default MOUSE4)
//   alt_attack = MOUSE3..MOUSE5 or a free keyboard key that does what the right mouse button does
std::string bind55_get(const wchar_t* file, const wchar_t* key) {
    wchar_t b[64]{};
    GetPrivateProfileStringW(L"bindings", key, L"", b, 64, file);
    std::string s;
    for (const wchar_t* p = b; *p; ++p) s += char(*p < 128 ? *p : '?');
    return kja_input::trim(s);
}
std::string bind55_mouse_label(int b) {
    static const char* n[] = {"Left Mouse", "Right Mouse", "Middle Mouse", "Mouse 4", "Mouse 5"};
    return b >= 0 && b < 5 ? n[b] : "none";
}
bool bind55_mouse_ok(int k, const char* what) {
    const int pause = input01.special("pause"), toggle = input01.special("toggle");
    if (k == kja_input::mouse1) {
        log("BIND55 %s=MOUSE1 refused: left mouse is attack", what);
        return false;
    }
    if (k == pause || k == toggle) {
        log("BIND55 %s=%s refused: it is the %s key", what, kja_input::key_name(k).c_str(),
            k == pause ? "pause" : "Live Combat toggle");
        return false;
    }
    return true;
}
void bind55_configure() {
    using namespace bind55;
    wchar_t file[MAX_PATH];
    path(file, L"kja_gameplay_options.ini");
    found = GetFileAttributesW(file) != INVALID_FILE_ATTRIBUTES;
    const auto block = bind55_get(file, L"block"), alt = bind55_get(file, L"alt_attack"),
               rmb = bind55_get(file, L"block_on_rmb");
    on_rmb = rmb.empty() ? block_on_rmb_default : rmb != "0";
    block_key = 0;
    block_mouse = -1;
    alt_mouse = -1;
    alt_key = -1;
    const int b = !block.empty() ? kja_input::key_code(block) : on_rmb ? kja_input::mouse1 + 1 : 0;
    if (b == -2 || b == kja_input::look || b == kja_input::wheel)
        log("BIND55 block=%s refused: unknown key; block stays as before", block.c_str());
    else if (b == -1)
        block_key = -1;
    else if (b >= kja_input::mouse1 && b <= kja_input::mouse1 + 4) {
        if (bind55_mouse_ok(b, "block")) block_mouse = b - kja_input::mouse1;
    } else if (b > 0)
        block_key = b;
    alt_default =
        alt.empty() &&
        block_mouse == 1; // Default alt attack = R (tap = saber throw, hold + LMB = special / blaster alt fire)
    const int a = !alt.empty() ? kja_input::key_code(alt) : block_mouse == 1 ? 0x13 : 0;
    if (a == -2 || a == kja_input::look || a == kja_input::wheel)
        log("BIND55 alt_attack=%s refused: unknown key", alt.c_str());
    else if (a >= kja_input::mouse1 && a <= kja_input::mouse1 + 4) {
        if (a - kja_input::mouse1 == block_mouse)
            log("BIND55 alt_attack=%s refused: it is the block button", kja_input::key_name(a).c_str());
        else if (a != kja_input::mouse1 + 1 && bind55_mouse_ok(a, "alt_attack"))
            alt_mouse = a - kja_input::mouse1;
    } else if (a > 0)
        alt_key = a;
}
void bind55_log_bindings() {
    const auto d = kja_input::defaults();
    for (const auto& b : input01.bindings) {
        if (b.key < 0) continue;
        const char* src = "claim";
        for (const auto& x : d)
            if (x.id == b.id) {
                src = x.key == b.key ? "default" : "changed";
                break;
            }
        log("BIND55 action=%s key=%s source=%s", b.id.c_str(), kja_input::key_name(b.key).c_str(), src);
    }
}
} // namespace
namespace mdmove13s1_bridge {
using namespace mdmove13s1;
extern Shared* wire;
bool mdcombat = false;
optionspair150::GuardPreferences guard_preferences;
std::string guard_binding149;
int guardKey = 0, fallKey = 0;
void claim_inputs(const wchar_t* ini, kja_input::MenuKey guard_menu, kja_input::MenuKey fall_menu,
                  const kja_ranged_mode_key::Reserved& menu_reserved) {
    if (!native_enabled || !mask_keys || !input01.valid) return;
    using namespace kja_ranged_mode_key;
    bind55_configure(); // [bindings] in kja_gameplay_options.ini
    const bool player_block =
        bind55::block_key != 0; // block = a keyboard key or NONE from [bindings]: no K2-menu / legacy choice
    const int guard = player_block ? bind55::block_key
                      : guard_menu.saved
                          ? guard_menu.dik
                          : kja_input::key_code(ini_text(ini, L"kja", L"mdcombat_guard_key", L"CAPSLOCK"));
    const int fall = !mdcombat         ? 0
                     : fall_menu.saved ? fall_menu.dik
                                       : kja_input::key_code(ini_text(ini, L"kja", L"mdcombat_fall_key", L"."));
    Reserved reserved;
    ini_reserved(ini, reserved);
    const auto reserved_for = [&](int key, bool from_menu) {
        return reserved.has(key) || keybind50_console_reserved(key) ||
               (from_menu && (key == 0x57 || menu_reserved.has(key)));
    };
    fallKey = kja_input::claim_mdcombat(input01, fall, "mdfall", reserved_for(fall, fall_menu.saved));
    // CapsLock, left of A. K2's Free look (action208) sits on CapsLock. INPUT01 already masks it in the Action context
    // (owner Blocked, "replaced:Freelook"), which also made claim_mdcombat refuse CapsLock (it needs a free K2 entry),
    // so the guard fell back to comma. With guard = CapsLock: that dead Action entry is freed for the claim (restored
    // if the claim does not take CapsLock), and Free look is removed from CapsLock in the Classic context too, so
    // CapsLock never opens K2's first-person free look camera (Classic, or a brief K2 hand-back while block is held).
    bool guard50b_freed = false;
    if (guard == 0x3a && input01.valid && !reserved_for(0x3a, guard_menu.saved)) {
        auto& t50b = input01;
        if (t50b.owners[kja_input::Action][0x3a] == kja_input::Blocked &&
            t50b.action[kja_input::Action][0x3a] == "replaced:Freelook") {
            t50b.owners[kja_input::Action][0x3a] = kja_input::K2;
            t50b.action[kja_input::Action][0x3a].clear();
            guard50b_freed = true;
        }
        if (t50b.owners[kja_input::Action][0x3a] == kja_input::K2 && t50b.action[kja_input::Action][0x3a].empty())
            t50b.native_action[kja_input::Action][0x3a] = -1;
        if (t50b.owners[kja_input::Classic][0x3a] == kja_input::K2 &&
            t50b.action[kja_input::Classic][0x3a].find("Freelook") != std::string::npos) {
            t50b.owners[kja_input::Classic][0x3a] = kja_input::Blocked;
            t50b.native_action[kja_input::Classic][0x3a] = -1;
            t50b.action[kja_input::Classic][0x3a] = "removed:Freelook(GUARDKEY50b)";
            log("GUARDKEY50b K2 Free look removed from CapsLock (Classic context)");
        }
    }
    for (int candidate : {guard, 0x33, 0x34, 0x35, 0x1a, 0x1b}) {
        guardKey =
            kja_input::claim_mdcombat(input01, candidate, "mdguard",
                                      reserved_for(candidate, guard_menu.saved || player_block), candidate == 0x3a);
        if (guardKey || guard_menu.saved || player_block) break;
    }
    log("KEYBIND50 action=block source=%s requested=%d accepted=%d result=%s", guard_menu.saved ? "keyboard" : "legacy",
        guard, guardKey,
        guardKey      ? "bound"
        : guard == -1 ? "unbound"
        : guard == -2 ? "invalid"
                      : "refused");
    log("KEYBIND50 action=break_fall source=%s requested=%d accepted=%d result=%s",
        fall_menu.saved ? "keyboard" : "legacy", fall, fallKey,
        !mdcombat    ? "feature_off"
        : fallKey    ? "bound"
        : fall == -1 ? "unbound"
        : fall == -2 ? "invalid"
                     : "refused");
    if (guard50b_freed && guardKey != 0x3a) {
        input01.owners[kja_input::Action][0x3a] = kja_input::Blocked;
        input01.action[kja_input::Action][0x3a] = "replaced:Freelook";
    }
    if (guard == 0x3a)
        log("GUARDKEY50b block key %s (CapsLock %s; Action owner=%d)", kja_input::key_name(guardKey).c_str(),
            guardKey == 0x3a ? "claimed" : "NOT claimed", int(input01.owners[kja_input::Action][0x3a]));
    if (guardKey) {
        guard_binding149 = guardKey == 0x33 ? "Comma (,)" : kja_input::key_name(guardKey);
        if (md13s1_gamepad) guard_binding149 += " or Left Trigger";
    }
    // Block on a mouse button rides on the claimed block key; alt_attack keyboard keys are claimed like it.
    if (guardKey && bind55::block_mouse >= 0)
        guard_binding149 = bind55_mouse_label(bind55::block_mouse) + " or " + guard_binding149;
    if (!guardKey && bind55::block_mouse >= 0)
        log("BIND55 block=%s NOT active: no block key could be claimed",
            kja_input::key_name(kja_input::mouse1 + bind55::block_mouse).c_str());
    std::string
        keydef_label; // R keeps K2 DefaultAction in Classic / menus; its Live Combat label is cleared for the claim
    if (bind55::alt_key > 0 && bind55::alt_default &&
        input01.owners[kja_input::Action][bind55::alt_key] == kja_input::K2 &&
        input01.native_action[kja_input::Action][bind55::alt_key] < 0 &&
        input01.action[kja_input::Action][bind55::alt_key].rfind("action239:", 0) == 0) {
        keydef_label = input01.action[kja_input::Action][bind55::alt_key];
        input01.action[kja_input::Action][bind55::alt_key].clear();
    }
    if (bind55::alt_key > 0 && !kja_input::claim_mdcombat(input01, bind55::alt_key, "bind55_alt",
                                                          reserved_for(bind55::alt_key, !bind55::alt_default))) {
        if (!keydef_label.empty())
            input01.action[kja_input::Action][bind55::alt_key] = keydef_label; // Put the label back
        log("BIND55 alt_attack=%s refused: K2 or Kotor Academy already uses that key",
            kja_input::key_name(bind55::alt_key).c_str());
        bind55::alt_key = -1;
        if (bind55::block_mouse == 1) bind55::alt_mouse = 3;
    }
    // Default bindings only: R (claimed above) becomes hold-to-throw; Left Alt becomes the alt-attack source, read raw
    // and never claimed (Alt+G kept). Off switch: [kja] keyalt57=0 in kja_bridge.ini (= v0.2.24 R). Hold time: [kja]
    // throw_hold_ms (default 300).
    bind55::keyalt = false;
    bind55::throw_key = -1;
    if (bind55::alt_default && GetPrivateProfileIntW(L"kja", L"keyalt57", 1, ini) != 0) {
        bind55::throw_key = bind55::alt_key > 0 ? bind55::alt_key : -1;
        bind55::alt_key = 0x38;
        bind55::alt_mouse = -1;
        bind55::keyalt = true;
        const int keyalt57_ms = int(GetPrivateProfileIntW(L"kja", L"throw_hold_ms", 300, ini));
        bind55::throw_hold_ms = unsigned(keyalt57_ms < 100 ? 100 : keyalt57_ms > 2000 ? 2000 : keyalt57_ms);
        const std::string keyalt57_throw =
            bind55::throw_key > 0 ? "hold " + kja_input::key_name(bind55::throw_key) : std::string("NONE (R refused)");
        log("KEYALT57 v004 alt_attack=LALT special=LALT+LMB blaster_alt=LALT+LMB throw=%s hold_ms=%u right_alt=unbound keymenu_swallow=1 freelook_key=%s",
            keyalt57_throw.c_str(), bind55::throw_hold_ms, kja_input::key_name(input01.special("freelook")).c_str());
    }
    log("BIND55 action=block key=%s mouse=%s pad=%s source=%s",
        guardKey ? kja_input::key_name(guardKey).c_str() : "NONE",
        bind55::block_mouse >= 0 ? kja_input::key_name(kja_input::mouse1 + bind55::block_mouse).c_str() : "none",
        md13s1_gamepad ? "LEFT_TRIGGER" : "none",
        bind55::block_key != 0 || bind55::block_mouse >= 0 ? "gameplay_options"
        : guard_menu.saved                                 ? "k2_controls_menu"
                                                           : "default");
    log("BIND55 action=alt_attack key=%s source=%s (saber throw / alt attack / kick)",
        bind55::alt_key > 0      ? kja_input::key_name(bind55::alt_key).c_str()
        : bind55::alt_mouse >= 0 ? kja_input::key_name(kja_input::mouse1 + bind55::alt_mouse).c_str()
                                 : "MOUSE2",
        bind55::alt_key > 0 || bind55::alt_mouse >= 0 ? "gameplay_options" : "default");
    log("BIND55 config file=%s block_on_rmb=%d (default %d)", bind55::found ? "kja_gameplay_options.ini" : "missing",
        int(bind55::on_rmb), int(bind55::block_on_rmb_default));
    log("KEYDEF55 v024 interact=%s alt_attack=%s blaster_alt=alt+LMB block_mouse=%s block_key=%s",
        kja_input::key_name(input01.special("interact")).c_str(),
        bind55::alt_key > 0      ? kja_input::key_name(bind55::alt_key).c_str()
        : bind55::alt_mouse >= 0 ? kja_input::key_name(kja_input::mouse1 + bind55::alt_mouse).c_str()
                                 : "MOUSE2",
        bind55_mouse_label(bind55::block_mouse).c_str(), guardKey ? kja_input::key_name(guardKey).c_str() : "NONE");
    log("MDCOMBAT01 inputs guard_dik=%d fall_dik=%d requested=%d/%d (0=unbound)", guardKey, fallKey, guard, fall);
}
mdcombat01::Extended* extended() {
    return wire && wire->reserved == mdcombat01::Extension ? reinterpret_cast<mdcombat01::Extended*>(wire) : nullptr;
}

uint32_t switches = 0, ignite_ms = 0, retract_ms = 0;
HANDLE handle = nullptr;
Shared* wire = nullptr;
uint64_t session = 0;
K2 state{};
bool open_fault = false;
std::string queued;
uint64_t queue_until = 0;
uint32_t queued_actor = 0, queued_epoch = 0;
bool guard_qualified149() {
    return guard_preferences.read() >= 0 && native_enabled && mask_keys && input01.valid && guardKey > 0 && !open_fault;
}
bool manual_effective149() {
    const bool r63 = guard_qualified149() && guard_preferences.read() == 1 && control.combat_mode == KJA_COMBAT_ACTION;
    { // Why Manual blocking is or is not effective, logged when any input changes
        static int last63 = -1;
        static unsigned n63 = 0;
        const int pref63 = guard_preferences.read();
        const int code63 = (pref63 == 1 ? 1 : 0) | (native_enabled ? 2 : 0) | (mask_keys ? 4 : 0) |
                           (input01.valid ? 8 : 0) | (guardKey > 0 ? 16 : 0) | (open_fault ? 32 : 0) |
                           (control.combat_mode == KJA_COMBAT_ACTION ? 64 : 0) | (r63 ? 128 : 0);
        if (code63 != last63 && n63 < 200) {
            ++n63;
            last63 = code63;
            log("MDDUEL63a manual chosen=%d effective=%d native=%d mask_keys=%d input01=%d key=%d open_fault=%d action=%d",
                int(pref63 == 1), int(r63), int(native_enabled), int(mask_keys), int(input01.valid), guardKey,
                int(open_fault), int(control.combat_mode == KJA_COMBAT_ACTION));
        }
    }
    return r63;
}
unsigned guard_contact149(const kja_cb_k2& combat, uint32_t producer, const kja_cb_event& e, bool ranged) {
    if (!manual_effective149() || !input01_effective[guardKey] || !host.foreground || !foreground() || host.gui ||
        host.paused || devcon_capture() || output.player_owner != KJA_OWNER_JA || control.lease_now() ||
        !control.active || !control.requested || control.combat_mode != KJA_COMBAT_ACTION ||
        kja_script_blocked(&output) || kja_throw::yielding() || kja_force02::yielding() ||
        kja_stunblock13o::helpless(e.target, e.attacker, true))
        return 0;
    auto* ext = extended();
    const auto now = kja::now(), frequency = kja::frequency();
    mdcombat01::Contact c{};
    if (!ext || !mdmove13s1::read(ext->contacts[e.sequence % 128], c) || !guard_runtime149::qualified(c.aimed) ||
        c.combatSession != producer || c.combatEpoch != e.host_epoch || c.combatEpoch != combat.host_epoch ||
        c.event != e.sequence || c.shooter != e.attacker || c.defender != e.target || e.target_generation ||
        c.session != session || c.moveArea != combat.area_id || c.moveArea != state.area ||
        c.moveEpoch != state.epoch || state.actor != e.target || !mdmove13s1::fresh(c.qpc, now, frequency) ||
        !mdmove13s1::fresh(state.qpc, now, frequency))
        return 0;
    if (ranged ? (!c.projectile || !c.visualSession) : (c.projectile || c.visualSession)) return 0;
    return c.aimed;
}

struct KungFuSample {
    uint32_t actor = 0, epoch = 0, area = 0, owns = 0;
    uint64_t qpc = 0;
    bool valid = false;
} kungfuSample;

uint32_t kungfu_stamp(const K2& k) {
    using namespace kja_kungfu01;
    const kja_race_native::Gate gate{game_thread, true, true};
    if (!kja_race_native::actor_matches(gate, k.actor)) {
        kungfuSample = {};
        return 0;
    }
    auto& s = kungfuSample;
    if (!s.qpc || s.actor != k.actor || s.epoch != k.epoch || s.area != k.area || k.qpc < s.qpc ||
        k.qpc - s.qpc >= kja::frequency() / 10) {
        s = {k.actor, k.epoch, k.area, 0, k.qpc, false};
        unsigned legacy = 1, explicitFeats = 0;
        if (kja_melee_feat_native::sample_checked(game_thread, k.actor, legacy, &explicitFeats)) {
            uint16_t owned[13]{};
            const int n = kja_enemy_native::feats(k.actor, feats + 2, 13, owned, 13);
            s.owns = explicitFeats;
            for (int i = 0; i < n; ++i)
                for (unsigned j = 2; j < 15; ++j)
                    if (owned[i] == feats[j]) s.owns |= 1u << j;
            s.valid = true;
        }
    }
    return s.valid ? pack(s.owns, false) : 0;
}

void configure(const wchar_t* ini) {
    kungfu01_enabled = GetPrivateProfileIntW(L"kja", L"kungfu01", 1, ini) != 0;
    kungfuSample = {};
    log("KUNGFU01 config enabled=%d mode=tiered", int(kungfu01_enabled));
    mdcombat = GetPrivateProfileIntW(L"kja", L"mdcombat01", 0, ini) != 0;
    wchar_t preferences_ini[MAX_PATH]{};
    path(preferences_ini, L"kja_gameplay_options.ini");
    guard_preferences.configure(ini, game_thread, preferences_ini);
    kja_cb_native::manual_guard149_contact = guard_contact149;
    switches = 0;
    struct Row {
        const wchar_t* key;
        uint32_t bit;
    };
    const Row rows[] = {{L"md13s1_dash_jump", Dash},     {L"md13s1_air_dash", AirDash},
                        {L"md13s1_double_jump", Double}, {L"md13s1_armed_kick", Kick},
                        {L"md13s1_armed_shove", Shove},  {L"md13s1_saber_wall_bounce", Wall},
                        {L"md13s1_saber_timing", Timing}};
    for (const auto& r : rows)
        if (GetPrivateProfileIntW(L"kja", r.key, 0, ini)) switches |= r.bit;
    // Reserved duration fields remain zero; cgame measures the actual registered sound.
    ignite_ms = retract_ms = 0;
    // Timing uses the exact registered JA sample; no guessed duration override.
    log("MDMOVE13S1 config switches=%u timing_ms=%u/%u default_off=1", switches, ignite_ms, retract_ms);
}
bool open() {
    if (open_fault) return false;
    if (wire) return true;
    char name[128]{};
    strcpy_s(name, Mapping);
    char suffix[48]{};
    DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof suffix);
    if (n >= sizeof suffix) return false;
    for (DWORD i = 0; i < n; ++i)
        if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
              (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
            return false;
    if (n) {
        strcat_s(name, ".");
        strcat_s(name, suffix);
    }
    const bool extended_capacity = mdcombat || guardKey > 0;
    const DWORD bytes = extended_capacity ? sizeof(mdcombat01::Extended) : sizeof(Shared);
    handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, bytes, name);
    if (!handle) return false;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(handle);
        handle = nullptr;
        open_fault = true;
        log("MDMOVE13S1 mapping collision; disabled without retry");
        return false;
    }
    wire = static_cast<Shared*>(
        switch08::ipc::map_slot(handle, wire, FILE_MAP_ALL_ACCESS, 0, 0, bytes, "mdmove13s1_bridge_v002.inl:26", [] {
            queued.clear();
            queue_until = 0;
            return open();
        }));
    if (!wire) {
        CloseHandle(handle);
        handle = nullptr;
        return false;
    }
    memset(wire, 0, bytes);
    wire->reserved = extended_capacity ? mdcombat01::Extension : 0;
    session = kja::now() ^ (uint64_t(GetCurrentProcessId()) << 32);
    if (!session) session = 1;
    wire->version = Version;
    wire->size = sizeof(Shared);
    MemoryBarrier();
    wire->magic = Magic;
    return true;
}

bool meter_snapshot(mdcombat01::Meter& m) {
    auto* ext = extended();
    return ext && mdmove13s1::read(ext->meter, m) && m.session == state.session && m.actor == state.actor &&
           m.epoch == state.epoch && m.area == state.area && mdmove13s1::fresh(m.qpc, kja::now(), kja::frequency()) &&
           m.capacity >= 60000 && m.capacity <= 160000 && m.current >= 0 && m.current <= m.capacity && m.guard >= 0 &&
           m.guard <= 3;
}
bool hud_values(int& cur, int& cap, int& held) {
    mdcombat01::Meter m{};
    if (GetCurrentThreadId() != game_thread || !control.active || !control.requested ||
        control.combat_mode != KJA_COMBAT_ACTION || !host.foreground || host.gui || host.paused || classic_cursor ||
        kja_script_blocked(&output) || !meter_snapshot(m))
        return false;
    cur = m.current;
    cap = m.capacity;
    held = int(m.guard);
    return true;
}
bool command(const std::string& text) {
    const auto p = kja_devcon::parse(text);
    if (p.words.empty() || kja_devcon::lower(p.words[0]) != "mdmove") return false;
    if (p.words.size() != 2) {
        devcon_print("mdmove dash | airdash | double | kick | shove (Action mode only)");
        return true;
    }
    const auto s = kja_devcon::lower(p.words[1]);
    Op op = s == "dash"      ? DashJump
            : s == "airdash" ? DashAir
            : s == "double"  ? DoubleJump
            : s == "kick"    ? ArmedKick
            : s == "shove"   ? ArmedShove
                             : None;
    if (!op || !(switches & feature(op))) {
        devcon_print("MDMOVE13S1 refused: unknown or disabled feature");
        return true;
    }
    if (!queued.empty() || !vertical.actor.valid || !vertical.actor.alive || !control.requested ||
        control.combat_mode != KJA_COMBAT_ACTION) {
        devcon_print("MDMOVE13S1 refused: busy or no Action actor");
        return true;
    }
    queued = "mdmove13s1 " + s;
    queued_actor = vertical.actor.id;
    queued_epoch = vertical.epoch;
    queue_until = kja::now() + 5 * kja::frequency();
    devcon_print("MDMOVE13S1 queued once; close console to resume (expires in 5 seconds)");
    return true;
}
void tick(bool live_now) {
    if (!switches && !mdcombat && !guardKey && !kungfu01_enabled && !wire) return;
    if (GetCurrentThreadId() != game_thread || !open()) return;
    K2 k{};
    k.qpc = kja::now();
    k.session = session;
    k.actor = vertical.actor.id;
    k.epoch = vertical.epoch;
    k.area = vertical.actor.area;
    const bool live_ok = live_now && vertical.enabled && !vertical.failed && vertical.actor.valid &&
                         vertical.actor.alive && kja_vert::valid(vertical.rules);
    if (live_ok) {
        k.switches = switches;
        k.jump_rank = vertical.rank;
        k.acro = vertical.acro;
        k.force_user = vertical.actor.force_user;
        // Fresh queries only for new optional abilities; FEATHOLD/debug overrides do not grant them.
        const auto& f = kja_feats02_native::runtime;
        if (f.enabled && !f.held && f.feats.ok) {
            k.acro_owned = f.feats.acro;
            k.advanced_owned = f.feats.advanced;
            k.strikes_owned = f.feats.strikes;
        }
        if (switches & (Kick | Shove)) {
            unsigned tier = 1;
            if (kja_melee_feat_native::sample_checked(game_thread, k.actor, tier)) k.unarmed_tier = tier;
        }
        k.timeout_ms = std::min(2000u, vertical.rules.airborne_timeout_ms);
        k.ignite_ms = ignite_ms;
        k.retract_ms = retract_ms;
        JA p{};
        if (read(wire->ja, p) && same_probe(k, p, k.qpc, kja::frequency()) &&
            kja_vert::distance2(p.origin, host.feet) <= 16.f) {
            k.probe_id = p.probe_id;
            k.probe_point = p.landing;
            kja_vert_native::Query q{game_thread, k.actor, k.area};
            // Certify a small landing neighbourhood; reject seams, gaps, blockers and layer mismatches.
            bool safe = true;
            for (int x = -1; x <= 1; ++x)
                for (int y = -1; y <= 1; ++y) {
                    auto a = p.landing;
                    a.x += x * .10f;
                    a.y += y * .10f;
                    kja_vert::Surface surface;
                    if (!kja_vert::exact(q, a, vertical.rules, surface) ||
                        std::fabs(surface.point.z - p.landing.z) > .08f ||
                        kja_vert::no_jump(surface.point, .2f, 1.8f, vertical.rules))
                        safe = false;
                }
            k.probe_ok = safe;
        }
    }
    if (auto* ext = extended()) {
        mdcombat01::Stats stats{};
        static mdcombat01::Stats cached{};
        static uint64_t sampled = 0;
        const bool manual = manual_effective149();
        if (live_ok && control.combat_mode == KJA_COMBAT_ACTION && (mdcombat || manual)) {
            if (sampled && cached.actor == k.actor && cached.epoch == k.epoch && cached.area == k.area &&
                cached.session == k.session && k.qpc >= sampled && k.qpc - sampled < kja::frequency() / 4) {
                stats = cached;
                stats.qpc = k.qpc;
            } else {
                kja_race_native::Values sample{};

                if (kja_race_native::values({game_thread, true, true}, sample) && sample.actor == k.actor &&
                    sample.area == k.area) {
                    stats.actor = k.actor;
                    stats.epoch = k.epoch;
                    stats.area = k.area;
                    stats.session = k.session;
                    stats.qpc = k.qpc;
                    stats.con = sample.attributes[2];
                    stats.dex = sample.attributes[1];
                    stats.fallKey = fallKey;
                }
                cached = stats;
                sampled = k.qpc;
            }
        } else {
            cached = {};
            sampled = 0;
        }
        if (stats.qpc && manual) stats.guardKey = int(guard_runtime149::ModeKey) | guardKey;
        write(ext->stats, stats);
    }
    if (kungfu01_enabled && live_ok && input02_active && party01_valid && control.combat_mode == KJA_COMBAT_ACTION &&
        output.player_owner == KJA_OWNER_JA && k.actor == polled_equipment.player_id && k.area == input02_area() &&
        kja_valid_loadout(&polled_equipment) && !kja_playdroid_native::controlled() &&
        kja_kungfu01::bareHands(polled_equipment.right.object_id, polled_equipment.left.object_id,
                                polled_equipment.right.weapon_class, polled_equipment.left.weapon_class, KJA_ITEM_NONE))
        k.switches |= kungfu_stamp(k);
    else
        kungfuSample = {};
    bind55::ranged = kja_blaster::ranged(polled_equipment.right.weapon_class) ||
                     kja_blaster::ranged(polled_equipment.left.weapon_class);
    state = k;
    write(wire->k2, k);
    if (queued.empty()) return;
    if (k.qpc > queue_until || k.actor != queued_actor || k.epoch != queued_epoch) {
        log("MDMOVE13S1 command cancelled scope_or_expiry=1");
        queued.clear();
        return;
    }
    if (live_ok && shared && output.command_seq == shared->ja.ack_command_seq) {
        output.command = KJA_CMD_EXEC;
        strncpy_s(output.command_text, sizeof(output.command_text), queued.c_str(), _TRUNCATE);
        ++output.command_seq;
        log("MDMOVE13S1 command sent text=%s", queued.c_str());
        queued.clear();
    }
}
void after(const kja_cb_event& e, int result, const kja_cb::NativeVerdict& d) {
    kja_melee_native::after(e, result, d);
    const bool shove = (e.attack_token & ShoveToken) != 0;
    if (GetCurrentThreadId() != game_thread || !native_enabled || !fresh(state.qpc, kja::now(), kja::frequency()) ||
        e.attacker != state.actor || !(state.switches & (shove ? Shove : Kick)))
        return;
    if (!(e.attack_token & ArmedToken) || e.hand != KJA_NPC_HAND_KICK || e.kind != KJA_CB_MELEE || e.reserved ||
        !d.rolled || result < 1 || d.result < 1 || d.result > 3 || d.target_hp <= 0)
        return;
    unsigned current_tier = 1;
    kja_loadout equipped{};
    if (!kja_melee_feat_native::sample_checked(game_thread, e.attacker, current_tier) || current_tier < 2 ||
        !kja_equip::read(kja_enemy_native::creature(e.attacker), e.attacker, equipped) ||
        (equipped.right.object_id == KJA_ITEM_NONE && equipped.left.object_id == KJA_ITEM_NONE))
        return;
    kja_enemy_native::Facts t{};
    if (!kja_enemy_native::facts(e.target, t, false) || t.area != state.area || t.hp <= 0) return;
    const auto current = kja_vert_native::read(game_thread);
    if (!current.valid || !current.alive || current.id != e.attacker || current.area != state.area) return;
    kja_testkit_native::Vm v{};
    if (kja_testkit_native::open(v) != kja_testkit_native::Open::ok ||
        !devcon_native::resource("mdmove13s1_stag", 2010))
        return;
    // K2 script owns Fortitude save, immunities and the duration effect. No JA stagger verdict is manufactured.
    char name[] = "mdmove13s1_stag";
    kja_testkit_native::ExoStr script{name, sizeof(name) - 1};
    int ran = 0;
    __try {
        ran = reinterpret_cast<int(__thiscall*)(uintptr_t, kja_testkit_native::ExoStr*, uint32_t, int)>(0x6fd8d0)(
            v.vm, &script, e.target, 1);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        log("MDMOVE13S1 save script fault; no retry");
        return;
    }
    log("MDMOVE13S1 save_script target=%08x dispatched=%d K2_Fortitude=1 JA_knockdown=0", e.target, ran);
}
}

namespace kja_guardruntime149 {
int read() {
    return mdmove13s1_bridge::guard_preferences.read();
}
bool qualified() {
    return mdmove13s1_bridge::guard_qualified149();
}
const char* binding() {
    return qualified() ? mdmove13s1_bridge::guard_binding149.c_str() : "";
}
bool write(int mode) {
    const bool saved = mdmove13s1_bridge::guard_preferences.write(mode, qualified());
    if (saved) log("OPTIONSPAIR150 guard_mode=%s", mode ? "Manual" : "Automatic");
    return saved;
}
}
