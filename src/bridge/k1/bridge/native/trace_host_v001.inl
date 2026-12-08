// Included after foreground. All samples are read-only and game-thread owned.
#include "classic_passive_RB184_v001.h"
static bool classic_hold_trace_on = false;
static kja_classic_hold::Window classic_hold_keyboard;

struct ClassicHoldDriveSample {
    int input_class = -1;
    int anim = -1;
    float forward = 0.f;
    float strafe = 0.f;
    bool axes_valid = false;
};

static ClassicHoldDriveSample classic_hold_drive() {
    ClassicHoldDriveSample sample;
    __try {
        const auto client = kja_flourish::client_app();
        const auto internal = client ? *reinterpret_cast<const uintptr_t*>(client + 4) : 0;
        if (!internal) return sample;
        sample.input_class = *reinterpret_cast<const int*>(internal + 0x9c);
        const auto ctl = *reinterpret_cast<const uintptr_t*>(internal + 0x2a0);
        if (ctl && *reinterpret_cast<const uintptr_t*>(ctl) == 0x9a4818) {
            const auto axes = reinterpret_cast<const float*>(ctl + 0x10);
            sample.forward = axes[0];
            sample.strafe = axes[1];
            sample.axes_valid = std::isfinite(sample.forward) && std::isfinite(sample.strafe);
        }
        const auto actor = host.player_valid ? kja_flourish::client_creature(client) : 0;
        if (actor) sample.anim = *reinterpret_cast<const uint16_t*>(actor + 0x48);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return {};
    }
    return sample;
}

static kja_classic_passive::QuietWindow classic_passive_window;
static bool classic_passive_real_combat = false;

static bool classic_passive_ready(bool original, bool native_travel) {
    kja_classic_passive::Sample state;
    state.original_ready = original;
    state.native_travel = native_travel;
    classic_passive_real_combat = false;
    if (!original || !native_travel) return classic_passive_window.allows(state);
    state.focused = host.foreground;
    state.ordinary_world = !host.scripted_reason && !host.dialogue && !host.cutscene && !devcon_capture();
    state.valid_actor = classic_sample.valid && !classic_sample.dead && classic_sample.player != 0 &&
                        classic_sample.player != 0x7f000000u;
    if (state.focused && state.ordinary_world && state.valid_actor) {
        state.real_hostile_combat = kja_classic_native::real_hostile_combat(classic_sample.player, classic_sample.area);
        if (state.real_hostile_combat) {
            classic_passive_real_combat = true;
            return classic_passive_window.allows(state);
        }
        // Observe the host bitmap for remapped inputs and the retail controller for pad motion. This never rewrites a
        // key, axis, actor action or ownership decision.
        AcquireSRWLockShared(&input_lock);
        for (const auto word : keys) state.raw_input_held |= word != 0;
        state.raw_input_held |= (buttons & 3u) != 0;
        ReleaseSRWLockShared(&input_lock);
        const auto native = classic_hold_drive();
        state.native_axes_idle = native.input_class == 0 && native.axes_valid && std::fabs(native.forward) < .01f &&
                                 std::fabs(native.strafe) < .01f;
    }
    state.queue_busy = classic_sample.has_actions || classic_sample.started;
    state.actor = classic_sample.player;
    state.visit = module_rt.epoch;
    state.now_ms = GetTickCount64();
    return classic_passive_window.allows(state);
}

static void classic_hold_frame(bool passive_ready, bool passive_native, bool passive_allowed) {
    if (!classic_hold_trace_on) return;
    static uint64_t previous = 0;
    static uint64_t report_at = 0;
    static uint64_t max_gap = 0;
    const uint64_t qpc = kja::now();
    const uint64_t frequency = kja::frequency();
    if (previous && qpc >= previous) max_gap = std::max(max_gap, qpc - previous);
    previous = qpc;
    if (qpc < report_at) return;
    report_at = qpc + frequency / 4;

    const bool fg = foreground();
    const UINT vk = MapVirtualKeyW(kja_classic_hold::forward_scan, MAPVK_VSC_TO_VK_EX);
    const int async = fg && vk ? int((GetAsyncKeyState(int(vk)) & 0x8000) != 0) : -1;
    AcquireSRWLockShared(&input_lock);
    const bool bridge_down = kja::bit(keys, kja_classic_hold::forward_scan);
    ReleaseSRWLockShared(&input_lock);
    const auto drive = classic_hold_drive();
    const auto& w = classic_hold_keyboard;
    log("CLASSICHOLD179 qpc=%llu hz=%llu max_host_gap_ms=%.2f module=%s visit=%u actor=%08x "
        "fg=%d frame_fg=%d gui=%d pause=%d script=%u requested=%d active=%d cm=%u ctx=%d owner=%u "
        "async_w=%d bitmap_w=%d raw=%d mask=%d qualified=%d polls=%u empty=%u invalid=%u "
        "in=%u/%u last=%d@%u/%u out=%u/%u last=%d@%u/%u out_zero_up=%u held_dest=%d "
        "native_class=%d axes_valid=%d axes=%.3f,%.3f action=%u queued=%d round=%d anim=%d "
        "real_hostile_combat=%d passive_ready=%d passive_native=%d passive_allowed=%d passive_queue=%d "
        "player_valid=%d server=%.4f,%.4f,%.4f client_valid=%d client=%.4f,%.4f,%.4f",
        qpc, frequency, frequency ? 1000. * double(max_gap) / double(frequency) : 0., module_rt.module, module_rt.epoch,
        polled_equipment.player_id, int(fg), int(host.foreground), int(host.gui), int(host.paused),
        unsigned(host.scripted_reason), int(control.requested), int(control.active), unsigned(output.combat_mode),
        int(input_context), unsigned(output.player_owner), async, int(bridge_down),
        int(InterlockedCompareExchange(&raw_ready, 0, 0) != 0), int(mask_keys), int(native_enabled), w.polls, w.empty,
        w.invalid, w.in.down, w.in.up, w.in.last, w.in.timestamp, w.in.sequence, w.out.down, w.out.up, w.out.last,
        w.out.timestamp, w.out.sequence, w.out.zero_stamp_up, input01_filter.held[kja_classic_hold::forward_scan],
        drive.input_class, int(drive.axes_valid), double(drive.forward), double(drive.strafe), classic_sample.action,
        int(classic_sample.queued), int(classic_sample.started), drive.anim, int(classic_passive_real_combat),
        int(passive_ready), int(passive_native), int(passive_allowed),
        int(classic_sample.has_actions || classic_sample.started), int(host.player_valid), double(host.feet.x),
        double(host.feet.y), double(host.feet.z), int(client_valid), double(client_observed.x),
        double(client_observed.y), double(client_observed.z));
#ifdef KJA_CLASSIC_ROUND_WITNESS
    auto& witness = kja_self_attack_native::issuer::walk_round_window;
    if (witness.heads || witness.racial || witness.other) {
        log("CLASSICDRIVE184 qpc=%llu actor=%08x round_heads=%u racial_rounds=%u other_rounds=%u", qpc,
            kja_self_attack_native::issuer::walk_round_actor, witness.heads, witness.racial, witness.other);
        witness = {};
    }
#endif
    classic_hold_keyboard = {};
    max_gap = 0;
}
