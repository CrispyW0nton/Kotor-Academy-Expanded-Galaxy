#include "../../protocol/kja_party_PARTY01_v001.h"
#include "kungfu01_policy_v001.h"
#include "../../protocol/kja_kickkey_KICKKEY01_v001.h" // Holstered RMB reaches JA as the alt-attack kick
// [kja] kickkey01 (bridge startup, default 1 there).
bool kickkey01_enabled = false;
// The bridge sets this each frame before input02_sample (kja_playdroid_native::controlled).
bool kickkey01_droid = false;
bool kungfu01_enabled = true;
bool kungfu01_bare_input = false;
bool kungfu01_prev_bare_input = false;
void (*unarmspec355_hint)(bool, bool) = nullptr;
bool kungfu01_interact_click_block = false;
kja_party01::Memory party01_memory;
kja_party01::Diagnostic party01_diag;
uint32_t party01_player = kja_input02::none, party01_area = kja_input02::none;
bool party01_seed = false, party01_ack = false, party01_valid = false;
const char* party01_reason = "startup";
// K2 has a qualified powered-state field for sabers, not a universal blaster/unarmed holster bit. Resolve client
// objects by ID every call, before this frame's saber feedback writes.
int party01_native_drawn(const kja_loadout& e) {
    if (!kja_party01::saber(e.right.weapon_class) && !kja_party01::saber(e.left.weapon_class)) return -1;
    __try {
        const uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
        const uintptr_t client = app ? *reinterpret_cast<uintptr_t*>(app + 4) : 0;
        if (!client) return -1;
        // ServerToClientObjectId 0x73FEC0 before GetCreatureById 0x73F550 (as DUALBLAST03); ids compared without bit
        // 31.
        const uint32_t cid =
            reinterpret_cast<uint32_t(__thiscall*)(uintptr_t, uint32_t)>(0x73fec0)(client, e.player_id);
        uintptr_t cc = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x73f550)(client, cid);
        if (!cc && cid != e.player_id)
            cc = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x73f550)(client, e.player_id);
        if (!cc) return -1;
        bool found = false, drawn = false;
        for (unsigned n = 0; n < 2; ++n) {
            const auto& w = n ? e.left : e.right;
            if (!kja_party01::saber(w.weapon_class)) continue;
            const uint32_t id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t, int)>(0x76e610)(cc, n ? 0x20 : 0x10);
            if ((id & 0x7fffffffu) != (w.object_id & 0x7fffffffu)) return -1;
            const uintptr_t item = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x73f530)(client, id);
            if (!item || (*reinterpret_cast<uint32_t*>(item + 0x160) & 0x7fffffffu) != (e.player_id & 0x7fffffffu))
                return -1;
            const int powered = *reinterpret_cast<int*>(item + 0x19c);
            if (powered < 0 || powered > 1) return -1;
            found = true;
            drawn = drawn || powered != 0;
        }
        return found ? int(drawn) : -1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
// Bridge frame glue; included in bridge's anonymous namespace after both native cast adapters.
kja_input02::Channel input02_channel;
bool input02_active = false, input02_drawn = false, input02_toggle_down = false, input02_click = false,
     input02_cast = false;
bool input02_attack_block[2]{}, input02_attack_down[2]{};
bool input02_seen = false;
bool (*input02_authoritative_draw)(bool&) = nullptr;
bool input02_draw_down = false, input02_draw_edge = false;
// Sample intent before the holster owner can change the drawn state.
bool fppad53_actions = true, fppad53_flourish_pad = false, fppad53_flourish_edge = false;
kja_input02::Edge input02_x;
kja_input02::Edge input02_prev, input02_next, input02_f;
struct CastInputSample {
    int binding = -1;
    bool raw = false, physical = false, observed = false, routed = false, return_scope = false, return_owner = false;
};
CastInputSample input02_cast_sample;
bool input02_down(const char* action);
bool foreground();
CastInputSample input02_read_cast_locked() {
    CastInputSample sample;
    sample.binding = input01.special("cast");
    sample.raw = InterlockedCompareExchange(&raw_ready, 0, 0) != 0;
    sample.observed = host.foreground && foreground() && !devcon_capture() &&
                      (sample.raw || (ua12_poll_completed_frame == frame && ua12_poll_foreground));
    if (sample.binding < 0 || sample.binding > 260 || !sample.observed) return sample;
    sample.physical = sample.binding < 256 ? kja::bit(keys, unsigned(sample.binding))
                                           : (buttons & (1u << (sample.binding - 256))) != 0;
    sample.routed = input02_down("cast");
    return sample;
}
uint32_t input02_signature_logged = 0;
bool input02_down(const char* action) {
    const int key = input01.special(action);
    if (key < 0)
        return (!strcmp(action, "targetprev") || !strcmp(action, "targetnext")) &&
               md13s1_pad_action(action); // Pads keep target cycling
    if (input01.owners[kja_input::Action][key] == kja_input::K2 ||
        input01.owners[kja_input::Action][key] == kja_input::Blocked)
        return false;
    return md13s1_pad_action(action) ||
           (key < 256 ? kja::bit(keys, unsigned(key)) : key <= 260 && (buttons & (1u << (key - 256))) != 0);
}
uint32_t input02_area() {
    __try {
        const auto srv = kja_cb_native::server();
        const auto c = srv ? kja_cb_native::creature(srv, polled_equipment.player_id) : 0;
        return c ? kja_interact::field<uint32_t>(c, 0x90) : kja_input02::none;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return kja_input02::none;
    }
}
void party01_prepare(bool loading) {
    const uint32_t area = input02_area();
    if (loading || (area != kja_input02::none && area != party01_area)) {
        party01_memory = {};
        party01_player = kja_input02::none;
        party01_area = area;
        party01_ack = false;
    }
    if (loading || !host.player_valid || !kja_valid_loadout(&polled_equipment)) return;
    if (party01_player != polled_equipment.player_id) {
        // Capture a last outgoing acknowledgement before replacing output's loadout.
        kja_loadout old{};
        kja_get_loadout(&output, &old);
        kja_input_state last{};
        if (input02_channel.read(last) && last.signature == input01.signature &&
            kja_input02::valid(last, kja::now(), kja::frequency(), old.player_id, old.revision) &&
            old.player_id == party01_player)
            party01_memory.put(old.player_id, last.drawn != 0);
        int value = party01_memory.get(polled_equipment.player_id);
        if (value < 0) value = party01_native_drawn(polled_equipment);
        party01_seed = value < 0 ? host.in_combat : value != 0;
        party01_player = polled_equipment.player_id;
        party01_ack = false;
        input02_channel.next_open = 0; // retry immediately for the new identity
    }
    // Stable for the whole visit; acknowledgements never churn equipment revisions.
    polled_equipment.flags |= kja_party01::seed_valid | (party01_seed ? kja_party01::seed_drawn : 0);
}
void input02_sample(const kja_ja_block* j, bool wheel_boundary) {
    const uint64_t now = kja::now(), freq = kja::frequency();
    const bool peer = j && kja::age_ms(j->qpc, now, freq) <= KJA_STALE_MS && (j->flags & KJA_JA_RUNNING) &&
                      !(j->flags & (KJA_JA_DEAD | KJA_JA_PAUSED | KJA_JA_FOLLOWING));
    const bool prior = input02_drawn;
    bool draw_state_valid = false;
    const bool equipped = kja_valid_loadout(&polled_equipment) != 0;
    input02_drawn = party01_memory.get(polled_equipment.player_id) >= 0
                        ? party01_memory.get(polled_equipment.player_id) != 0
                        : party01_seed;
    party01_reason = "channel_absent";
    if (input02_channel.open(false, GetTickCount64())) {
        kja_input_state s{};
        const bool read = input02_channel.read(s);
        input02_seen = true;
        // Validate against a clock sampled AFTER the copy: a fast JA writer can publish after frame-start 'now'.
        const uint64_t sampled_at = kja::now();
        party01_reason =
            read ? kja_party01::validity(s, sampled_at, freq, polled_equipment.player_id, polled_equipment.revision)
                 : "seqlock";
        draw_state_valid =
            read && kja_input02::valid(s, sampled_at, freq, polled_equipment.player_id, polled_equipment.revision);
        if (draw_state_valid) {
            input02_drawn = s.drawn != 0;
            party01_ack = true;
        }
        if (read && s.magic == KJA_INPUT_MAGIC && s.signature != input01.signature) {
            input02_drawn = false;
            draw_state_valid = false;
            party01_reason = "signature";
            handoff_off();
            if (s.signature != input02_signature_logged) {
                input02_signature_logged = s.signature;
                log("INPUT02 signature mismatch bridge=%u JA=%u; native takeover released", input01.signature,
                    s.signature);
            }
        }
        if (read && s.qpc && sampled_at > s.qpc && sampled_at - s.qpc > 2 * freq) input02_channel.close();
    }
    if (draw_state_valid) party01_memory.put(polled_equipment.player_id, input02_drawn);
    // Local switch seed is authoritative until the first JA acknowledgement. Never accept an old ID's draw value.
    bool bridge_drawn = false;
    const bool managed = equipped && strcmp(party01_reason, "signature") != 0 && input02_authoritative_draw &&
                         input02_authoritative_draw(bridge_drawn);
    if (managed) input02_drawn = bridge_drawn;
    const bool seeded = equipped && !party01_ack && kja_party01::seed(polled_equipment) >= 0 &&
                        strcmp(party01_reason, "signature") != 0;
    party01_valid = draw_state_valid || seeded || managed;
    const uint32_t area_id = input02_area();
    input02_active = scene_safe_guard.decision.allows() && control.requested && control.active &&
                     control.combat_mode == KJA_COMBAT_ACTION && host.player_valid && host.foreground && !host.gui &&
                     !host.paused && !host.scripted_reason && peer && output.player_owner == KJA_OWNER_JA && equipped &&
                     area_id != kja_input02::none && !kja_target02::faulted && !kja_force02::faulted;
    kja_target02::context(input02_active, input02_drawn, polled_equipment.player_id, area_id);
    const bool prior_key = input02_toggle_down, prior_click = input02_click;
    bool prev = false, next = false, f = false;
    AcquireSRWLockShared(&input_lock);
    prev = input02_down("targetprev");
    next = input02_down("targetnext");
    input02_cast_sample = input02_read_cast_locked();
    f = input02_cast_sample.routed;
    input02_toggle_down = input02_down("saber");
    input02_draw_down = input02_down("flourish");
    fppad53_flourish_pad = fppad53_actions && md13s1_pad_action("flourish");
    input02_attack_down[0] = input02_down("attack");
    input02_attack_down[1] = input02_down("altattack");
    input02_click = input02_active && input02_attack_down[0];
    const bool wheel_alt = kja::bit(keys, 0x38) || kja::bit(keys, 0xb8);
    const bool wheel_key = forcewheel50::key > 0 && kja::bit(keys, unsigned(forcewheel50::key));
    const bool wheel_esc = kja::bit(keys, 1);
    const uint32_t wheel_x = dx, wheel_y = dy, wheel_buttons = buttons;
    const auto f_owner = input01.owners[kja_input::Action][0x21];
    input02_cast_sample.return_owner =
        input02_cast_sample.binding == 0x21 && f_owner != kja_input::K2 && f_owner != kja_input::Blocked;
    ReleaseSRWLockShared(&input_lock);
    input02_cast_sample.return_scope = input02_active && input02_cast_sample.return_owner;
    forcewheel50::sample(input02_active && wheel_boundary, input02_cast_sample.observed, polled_equipment.player_id,
                         area_id, combat_stream.state.host_epoch, wheel_alt, wheel_key, wheel_esc,
                         (wheel_buttons & 2u) != 0, wheel_buttons != 0, wheel_x, wheel_y);
    if (forcewheel50::cast_block()) {
        input02_cast_sample.routed = false;
        input02_cast_sample.return_scope = false;
    }
    if (forcewheel50::pointer_block()) {
        input02_attack_down[0] = input02_attack_down[1] = input02_click = false;
    }
    dominion_edge_route_sample(input02_cast_sample.return_scope && input02_cast_sample.observed &&
                               input02_cast_sample.physical && f);
    // Keep the physical F edge and its owner independent of bare melee input.
    kungfu01_prev_bare_input = kungfu01_bare_input;
    const auto& load = polled_equipment;
    const bool empty = kja_kungfu01::bareHands(load.right.object_id, load.left.object_id, load.right.weapon_class,
                                               load.left.weapon_class, KJA_ITEM_NONE);
    kungfu01_bare_input = kja_kungfu01::bareInput(kungfu01_enabled, input02_active && party01_valid && !kickkey01_droid,
                                                  empty, input02_drawn, host.in_combat);
    if (unarmspec355_hint)
        unarmspec355_hint(kungfu01_bare_input && output.player_owner == KJA_OWNER_JA, kungfu01_prev_bare_input);
    // Do not turn a held punch into a fresh Interact click when the stance changes.
    kungfu01_interact_click_block = input02_attack_down[0] && (kungfu01_interact_click_block || kungfu01_bare_input);
    const char* why = !equipped ? "invalid_loadout" : !peer ? "peer" : !input02_active ? "context" : party01_reason;
    party01_diag.pending |= prior != input02_drawn || prior_key != input02_toggle_down || prior_click != input02_click;
    if (party01_diag.due(polled_equipment.player_id, why, GetTickCount64()))
        log("PARTY01 switch from=%08x to=%08x drawn=%d valid=%d reason=%s active=%d ack=%d rev=%u key=%d click=%d",
            party01_diag.from, polled_equipment.player_id, input02_drawn, draw_state_valid, why, input02_active,
            party01_ack, polled_equipment.revision, input02_toggle_down, input02_click);
    for (unsigned i = 0; i < 2; ++i) {
        if (!input02_attack_down[i])
            input02_attack_block[i] = false;
        else if (kja_kickkey::block_press(kja_kickkey::holstered_rmb(kickkey01_enabled, kickkey01_droid), i,
                                          input02_drawn || kungfu01_bare_input,
                                          (prior || kungfu01_prev_bare_input) != (input02_drawn || kungfu01_bare_input),
                                          input02_active, input02_toggle_down, input02_draw_down,
                                          kja_force02::yielding(), kja_throw::yielding()))
            input02_attack_block[i] = true; // Holstered RMB is not blocked
    }
    input02_draw_edge = input02_x.step(input02_draw_down, input02_active);
    fppad53_flourish_edge = fppad53_actions && input02_draw_edge && party01_valid && input02_drawn;
    const bool p = input02_prev.step(prev, input02_active), n = input02_next.step(next, input02_active);
    if (p != n && !kja_target02::cycle(p ? 204 : 205)) {
        handoff_off();
        log("INPUT02 native target cycle rejected");
    }
    input02_cast = input02_f.step(f, input02_active) && !flourish.withhold() && !forcewheel50::cast_block();
    if (prior != input02_drawn)
        log("INPUT02 weapon drawn=%d class=%u player=%08x", input02_drawn,
            polled_equipment.right.weapon_class ? polled_equipment.right.weapon_class
                                                : polled_equipment.left.weapon_class,
            polled_equipment.player_id);
}
void input02_mask_attacks() {
    const char* actions[] = {"attack", "altattack"};
    const bool rmb_holstered = kja_kickkey::holstered_rmb(kickkey01_enabled, kickkey01_droid);
    for (unsigned i = 0; i < 2; ++i)
        if (kja_kickkey::mask(rmb_holstered, i, party01_valid, input02_drawn || kungfu01_bare_input,
                              input02_toggle_down, input02_attack_block[i])) {
            const int key = input01.special(actions[i]);
            if (key > 0 && key < 256)
                kja::set_bit(output.keys_down, unsigned(key), false);
            else if (key >= 256 && key <= 260)
                output.mouse_buttons &= ~(1u << (key - 256));
        }
}
void input02_forward_draw(bool request, bool blocked) {
    output.flags &= ~kja_party01::draw_request;
    if (request && !blocked) output.flags |= kja_party01::draw_request;
}
