#pragma once
#include "interact_combat_core_INTFIX03_v001.h"

namespace kja_intfix03 {
using kja_int03::Native;
using kja_int03::field;
constexpr uintptr_t combat_entry = 0x0057a560, range_entry = 0x00585cc0;
using SetCombat = void(__thiscall*)(uintptr_t, int, char, int);
using Use = void(__thiscall*)(uintptr_t, uintptr_t, uintptr_t);
using Stock = void(__thiscall*)(uintptr_t);

inline Use original_use = nullptr;
inline Stock original_stock = nullptr;
inline bool enabled = false, bridge_stock = false, reset_fault = false;
inline Flourish flourish_state;
inline Retry retry_state;

inline bool available() {
    return enabled && native_enabled && GetCurrentThreadId() == game_thread;
}

inline Scope scope(const Native& n) {
    return {n.pid, n.area, module_rt.epoch};
}
inline bool scene_ok(const kja_script::Sample& scene, bool allow_approach = false) {
    return !scene.fault && !scene.no_world && !scene.loading && !scene.movie && !scene.stunt && !scene.cutscene &&
           !scene.server_dialogue && !scene.client_dialogue && !scene.party && !scene.pause && !scene.gui &&
           (allow_approach || !scene.approach) && !devcon_capture();
}

struct Queue {
    bool safe = false;
    uint32_t use = none;
    bool another_use = false;
};

inline Queue queue(uintptr_t actor) {
    Queue q;
    const auto list = field<uintptr_t>(actor, 0x100);
    auto node = list ? field<uintptr_t>(list, 0) : 0;
    for (unsigned i = 0; node && i < 64; ++i) {
        const auto action = field<uintptr_t>(node, 8);
        if (!action) return q;
        const auto op = field<uint32_t>(action, 0);
        if (op == 0x28) {
            const auto id = kja_int03::server_id(field<uint32_t>(action, 0x38));
            if (q.use != none && q.use != id) q.another_use = true;
            q.use = id;
        }
        if (!quiet_action(op)) return q;
        node = field<uintptr_t>(node, 4);
    }
    q.safe = node == 0;
    return q;
}

// Read CB01's native inputs directly. The published CB01 list is unavailable in Classic and during a K2 interaction
// lease. Absence from that list alone is insufficient, including when hitbox construction skipped a creature.
inline Threat threat(const Native& n) {
    const auto area = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(n.player);
    const auto origin = field<kja_vec3>(n.player, 0x94);
    if (!area || !kja_cb::finite(origin)) return Threat::unknown;
    const auto ids = field<uintptr_t>(area, 0x194);
    const int count = field<int>(area, 0x198);
    if (count < 0 || count > 65536 || (count && !ids)) return Threat::unknown;
    const float radius = kja_enemy::runtime.s.engage_range;
    if (!std::isfinite(radius) || radius <= 0) return Threat::unknown;
    const auto attack_target = field<uint32_t>(n.player, 0x550);
    const auto round_target = field<uint32_t>(n.player, 0x568);
    const auto last_target = field<uint32_t>(n.player, 0x580);
    bool uncertain = false;
    for (int i = 0; i < count; ++i) {
        const auto id = field<uint32_t>(ids, unsigned(i) * 4);
        if (id == n.pid) continue;
        const auto c = kja_cb_native::creature(n.srv, id);
        if (!c || field<uint32_t>(c, 0x90) != n.area || kja_cb_native::hp(c) <= 0 || kja_companion_native::member(id))
            continue;
        const auto point = field<kja_vec3>(c, 0x94);
        const bool directed = id == attack_target || id == round_target || id == last_target;
        if (!kja_cb::finite(point)) {
            if (kja_cb_native::is_enemy(n.srv, id, n.pid)) uncertain = true;
            continue;
        }
        const float x = point.x - origin.x, y = point.y - origin.y, z = point.z - origin.z;
        if ((directed || x * x + y * y + z * z <= radius * radius) && kja_cb_native::is_enemy(n.srv, id, n.pid))
            return Threat::hostile;
    }
    return uncertain ? Threat::unknown : Threat::clear;
}

struct Sample {
    Native n;
    Scope id;
    Combat state;
    Queue actions;
};

inline Sample read(bool inspect_threat) {
    Sample s;
    __try {
        if (!kja_int03::native(s.n) || s.n.area == none || kja_cb_native::hp(s.n.player) <= 0) return s;
        s.id = scope(s.n);
        const auto actor = s.n.player;
        s.state.raw = field<uint32_t>(actor, 0x520);
        s.state.mode = field<uint8_t>(actor, 0x11e8);
        s.state.timer = field<uint32_t>(actor, 0x524);
        const auto round = field<uintptr_t>(actor, 0x10dc);
        if (!round) return s;
        s.actions = queue(actor);
        s.state.queue_safe = s.actions.safe && field<int>(round, 0xa84) == 0;
        s.state.native_hold = field<int>(actor, 0x528) != 0;
        s.state.threat = inspect_threat ? threat(s.n) : Threat::unknown;
        s.state.valid = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s.state.valid = false;
    }
    return s;
}

inline bool bytes(uintptr_t address, const uint8_t* expected, size_t count) {
    __try {
        return memcmp(reinterpret_cast<const void*>(address), expected, count) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool reset(const Sample& s) {
    if (reset_fault || decide(s.state) != Decision::release) return false;
    __try {
        // 0x00569320 uses the same native reset, preserving the combat subtype.
        reinterpret_cast<SetCombat>(combat_entry)(s.n.player, 0, char(s.state.mode), 0);
        if (field<uint32_t>(s.n.player, 0x520) == 0) return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    reset_fault = true;
    log("INTFIX03 native reset failed readback; combat release disabled");
    return false;
}

inline void start(const Sample& before, bool body_route, bool started) {
    if (!before.state.valid) return;
    if (before.state.raw) {
        if (started && !flourish_state.active)
            log("INTFIX03 flourish combat kept reason=preexisting actor=%08x", before.id.actor);
        return;
    }
    const auto after = read(false);
    if (before.id == after.id) flourish_state.begin(after.id, before.state, after.state, GetTickCount64(), body_route);
}

inline void __fastcall stock_hook(uintptr_t self, uintptr_t) {
    const bool watch = available() && host.foreground && scene_ok(kja_script::read());
    const auto before = watch ? read(true) : Sample{};
    original_stock(self);
    if (watch) start(before, bridge_stock, false);
}

inline void finish_flourish(const Sample& s, const char* path) {
    const auto keep = flourish_state.keep;
    flourish_state = {};
    const auto decision = keep != Decision::release ? keep : decide(s.state);
    if (decision == Decision::release && reset(s)) {
        log("INTFIX03 flourish combat released actor=%08x area=%08x route=%s", s.id.actor, s.id.area, path);
    } else {
        log("INTFIX03 flourish combat kept reason=%s actor=%08x route=%s",
            decision == Decision::release ? "native_reset_unavailable" : decision_name(decision), s.id.actor, path);
    }
}

inline void tick_flourish(const kja_script::Sample& scene) {
    if (!flourish_state.active || !available()) return;
    const auto now = GetTickCount64();
    if (!host.foreground || !scene_ok(scene)) {
        // A paused or unfocused flourish can still finish on return to gameplay. Loading, dialogue and actor changes
        // invalidate ownership.
        if (scene.loading || scene.no_world || scene.fault || scene.cutscene || scene.stunt || scene.movie ||
            scene.server_dialogue || scene.client_dialogue || scene.party) {
            log("INTFIX03 flourish combat kept reason=scene_or_load actor=%08x", flourish_state.scope.actor);
            flourish_state = {};
        }
        return;
    }
    const auto current = read(true);
    if (!current.state.valid || !(current.id == flourish_state.scope)) {
        log("INTFIX03 flourish combat kept reason=actor_or_area_changed actor=%08x", flourish_state.scope.actor);
        flourish_state = {};
        return;
    }
    flourish_state.observe(current.state);
    const uint64_t elapsed = now - flourish_state.begun;
    if (!current.state.raw || (flourish_state.bridge && flourish.phase == kja_flourish::idle)) {
        finish_flourish(current, flourish_state.bridge ? "bridge" : "stock");
    } else if (!flourish_state.bridge) {
        const int anim = kja_flourish::anim_playing();
        if (anim > 0) flourish_state.seen_anim = true;
        if (anim == 0 && (flourish_state.seen_anim || elapsed >= 250))
            finish_flourish(current, "stock");
        else if (elapsed > 10000) {
            log("INTFIX03 flourish combat kept reason=animation_unverified actor=%08x", current.id.actor);
            flourish_state = {};
        }
    }
}

inline void tell_busy(uint32_t actor, uint32_t target) {
    constexpr auto message = "You cannot use this while in combat.";
    kja_testkit_native::Vm vm;
    const bool sent = kja_testkit_native::open(vm) == kja_testkit_native::Open::ok && kja_kit01_native::qualified(vm) &&
                      kja_kit01_native::message(vm, actor, message);
    if (!sent) {
        strcpy_s(kja_doorbash::banner.text, message);
        kja_doorbash::banner.until = GetTickCount64() + kja_doorbash::cfg.show_ms;
    }
    log("INTFIX03 use blocked reason=live_hostile actor=%08x target=%08x message=%s", actor, target,
        sent ? "k2" : "hud");
}

inline bool script_placeable(const Native& n, uint32_t target) {
    kja_interact01::Placeable info;
    uintptr_t placeable = 0;
    return kja_interact01::read_placeable(n.srv, target, n.area, info, placeable) && info.useable && info.has_onused &&
           !info.trapped && !info.locked && !info.has_inventory;
}

inline bool before_use(uintptr_t self) {
    if (!available() || !host.foreground || !scene_ok(kja_script::read())) return true;
    retry_state = {};
    __try {
        const auto target = kja_int03::server_id(field<uint32_t>(self, 4));
        const auto basic = read(false);
        if (!basic.state.valid || target == none || target == basic.id.actor) return true;
        if (basic.state.raw) {
            const auto current = read(true);
            if (current.state.valid && current.id == basic.id) {
                const auto decision = decide(current.state);
                if (decision == Decision::hostile) {
                    ++use_veto_serial;
                    tell_busy(current.id.actor, target);
                    return false;
                }
                const bool protected_flourish = flourish_state.active && flourish_state.scope == current.id &&
                                                flourish_state.keep != Decision::release;
                if (decision == Decision::release && !protected_flourish && reset(current)) {
                    log("INTFIX03 use combat released actor=%08x target=%08x route=%s", current.id.actor, target,
                        control.active ? "live" : "k2");
                } else {
                    log("INTFIX03 use combat kept reason=%s actor=%08x target=%08x",
                        protected_flourish              ? decision_name(flourish_state.keep)
                        : decision == Decision::release ? "native_reset_unavailable"
                                                        : decision_name(decision),
                        current.id.actor, target);
                }
            }
        }
        if (script_placeable(basic.n, target)) retry_state.begin(basic.id, target, GetTickCount64(), control.active);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        retry_state = {};
    }
    return true;
}

inline void __fastcall use_hook(uintptr_t self, uintptr_t, uintptr_t first, uintptr_t second) {
    if (before_use(self)) original_use(self, first, second);
}

inline void observe_use(const kja_script::Sample& scene) {
    if (!retry_state.pending() || !available()) return;
    if (!host.foreground || !scene_ok(scene, true)) {
        retry_state = {};
        return;
    }
    const auto s = read(true);
    const auto decision = decide(s.state);
    const bool matches = s.actions.use == retry_state.target;
    const bool protected_flourish =
        flourish_state.active && flourish_state.scope == s.id && flourish_state.keep != Decision::release;
    const bool safe = s.state.valid && s.state.queue_safe && !s.state.native_hold && s.state.threat == Threat::clear &&
                      !protected_flourish && !s.actions.another_use && (matches || s.actions.use == none);
    retry_state.observe(s.id, GetTickCount64(), true, scene.approach, matches, safe, decision == Decision::release);
}

inline void retry_after_clear(const kja_script::Sample& scene) {
    if (!retry_state.pending() || !available()) return;
    const auto s = read(true);
    const bool live = retry_state.live;
    const auto target = retry_state.take(s.id, GetTickCount64(), !scene.approach);
    if (target == none) return;
    __try {
        const auto decision = decide(s.state);
        if (!scene_ok(scene) || s.state.threat != Threat::clear || !s.state.queue_safe ||
            (decision != Decision::already_clear && decision != Decision::release) || !script_placeable(s.n, target))
            return;
        kja_int03::Candidate candidate;
        const auto client_object = kja_int03::candidate(s.n, target, kja_int03::cfg.range_m, candidate);
        const auto self = client_object ? kja_int03::vcast(client_object, kja_int03::slot_as_placeable) : 0;
        using InRange = uint32_t(__thiscall*)(uintptr_t, uint32_t, float, uint32_t, uint32_t);
        if (!self || candidate.kind != kja_int03::Kind::placeable ||
            !reinterpret_cast<InRange>(range_entry)(s.n.player, target, 0.f, 0, 0))
            return;
        if (decision == Decision::release && !reset(s)) return;
        // 0x00841ce0 ignores its two stack arguments. Bypass the wrapper so
        // replay cannot arm another retry, then use the same Live hold policy.
        original_use(self, 0, 0);
        if (live && control.requested) {
            const auto now = GetTickCount64();
            const auto feet = field<kja_vec3>(s.n.player, 0x94);
            const float pos[] = {feet.x, feet.y, feet.z};
            kja_int04_flow::begin(uint8_t(kja_int03::Origin::click), s.n, target, 0, now);
            kja_int04_flow::state.cls = kja_int04::Cls::use;
            kja_interact01::live_begin(target, candidate.kind, 0x00841ce0, true, now, pos);
        }
        log("INTFIX03 use retry dispatched actor=%08x target=%08x route=%s attempt=1", s.id.actor, target,
            live ? "live" : "k2");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        log("INTFIX03 use retry fault target=%08x attempt=1", target);
    }
}

inline bool write_site(const kja_headtex_native::HookSite& site, bool restore) {
    auto* address = reinterpret_cast<void*>(site.address);
    DWORD previous = 0, ignored = 0;
    if (!VirtualProtect(address, site.size, PAGE_EXECUTE_READWRITE, &previous)) return false;
    memcpy(address, restore ? site.before : site.after, site.size);
    const bool protected_ok = VirtualProtect(address, site.size, previous, &ignored) != 0;
    const bool flushed = FlushInstructionCache(GetCurrentProcess(), address, site.size) != 0;
    return protected_ok && flushed;
}

inline bool install() {
    using namespace kja_headtex_native;
    HookSite use_site{0x00841ce0, 6, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x14}, {}};
    HookSite stock_site{0x0079f430, 6, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x40}, {}};
    constexpr uint8_t combat_sig[] = {0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xd0, 0x10, 0x95, 0x00};
    constexpr uint8_t range_sig[] = {0x55, 0x8b, 0xec, 0x81, 0xec, 0x84, 0x00, 0x00, 0x00};
    if (!bytes(combat_entry, combat_sig, sizeof combat_sig) || !bytes(range_entry, range_sig, sizeof range_sig) ||
        !bytes(use_site.address, use_site.before, use_site.size) ||
        !bytes(stock_site.address, stock_site.before, stock_site.size))
        return false;
    auto* use_trampoline = make_trampoline(use_site);
    auto* stock_trampoline = make_trampoline(stock_site);
    if (!use_trampoline || !stock_trampoline) {
        if (use_trampoline) VirtualFree(use_trampoline, 0, MEM_RELEASE);
        if (stock_trampoline) VirtualFree(stock_trampoline, 0, MEM_RELEASE);
        return false;
    }
    original_use = reinterpret_cast<Use>(use_trampoline);
    original_stock = reinterpret_cast<Stock>(stock_trampoline);
    relative_jump(use_site.after, 0xe9, use_site.address, reinterpret_cast<uintptr_t>(&use_hook));
    relative_jump(stock_site.after, 0xe9, stock_site.address, reinterpret_cast<uintptr_t>(&stock_hook));
    use_site.after[5] = stock_site.after[5] = 0x90;
    if (!write_site(use_site, false) || !write_site(stock_site, false)) {
        // Disabled callbacks remain transparent if protection or rollback fails.
        const bool use_restored = write_site(use_site, true);
        const bool stock_restored = write_site(stock_site, true);
        log("INTFIX03 hook install failed rollback use=%d stock=%d", int(use_restored), int(stock_restored));
        return false;
    }
    enabled = true;
    return true;
}
}
