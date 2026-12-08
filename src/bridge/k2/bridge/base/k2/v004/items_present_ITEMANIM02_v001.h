#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cmath>
// Present the native self-item use animation on the K2 body during the IT02 hold.
//
// Native path [C, decomp + EXE]: 005B8000 calls the SERVER creature's vtable +0x7C = CSWSCreature::SetAnimationState
// 0056D350 with an item state (0x2721 default, 0x2756/0x274D self/other heal, 0x2791/0x2792/0x28B1 throw, 0x2798.
// 0x2AF9/0x2AFA stim) every step until its animation window ends; the state lands at +0xD8. For a fire-and-forget state
// 0056D350 sets the update bit only when +0xD8 CHANGES, so the client is told once. The client queues fire-and-forget
// requests (CSWCObject::InsertFireForgetAnimation 007EFC40) and drains the queue only while its current animation is
// LOOPING (00777E30 -> 007EF500; FLOURISH02 report). After Live JA control that precondition is not guaranteed, which
// is the same failure FLOURISH02 proved for 0x27AE ("K2 truly plays nothing"). [I] for this exact item press: the c008
// log does not record the client's current/looping/queue; this header logs them on every start.
//
// Fix (FLOURISH02/04 direct path): while the IT02 lease holds and the native handler has stepped, read the server state
// at +0xD8 each frame; for a whitelisted item state resolve the client body through ServerToClientObjectId 0073FEC0 +
// GetCreatureById
// 0073F550, map the state with CSWCAnimBase::ResolveAnimationRow 00863650 (anim vtable +0xE0), and submit it through anim
// vtable +0x54 (00860CA0 / 008694C0, keeps the head/wield subclass dispatch) as a 0x4B priority one-shot at cursor
// 0.001. A native update that removes the run gets it back at its last sampled cursor (bounded); hold end removes it by
// exact name (Gob +0x18 flag 0x80, as FLOURISH04 stop_direct). No server state, action queue, charge or effect is
// touched. Pause: never resubmits while paused (the world is frozen; the run keeps its cursor).
namespace kja_item_present {
struct Request {
    uint32_t actor = 0, state = 0;
    uintptr_t action = 0;
    uint64_t serial = 0;
};
struct Lease {
    bool active = false;
    uint32_t actor = 0, state = 0;
    unsigned row = 0;
    uintptr_t action = 0;
    float length = 0, cursor = 0;
    unsigned repairs = 0;
    char name[33]{}, model[33]{};
};
inline bool enabled = true;
inline Request request{};
inline Lease lease{};
inline uint64_t serial = 0, starts = 0, refusals = 0, repairs_total = 0, faults = 0;
inline const char* last_refusal = "none";
inline void (*diag)(const char*, ...) = nullptr;
inline uintptr_t tried_action = 0;
inline uint32_t tried_state = 0;     // one start attempt per native (action,state)
constexpr unsigned run_flags = 0x4b; // 01 one-shot, 02 no native transition, 08 priority channel, 40 fresh (FLOURISH04)
constexpr unsigned max_repairs = 8;
// Exactly the states 005B8000 passes to +0x7C for an item (decomp switch on baseitems itemtype +0xAC).
inline bool item_state(uint32_t s) {
    switch (s) {
        case 0x2721:
        case 0x274d:
        case 0x2756:
        case 0x2791:
        case 0x2792:
        case 0x2798:
        case 0x28b1:
        case 0x2af9:
        case 0x2afa: return true;
        default: return false;
    }
}
template <class T> inline T rd(uintptr_t a) {
    return *reinterpret_cast<T*>(a);
}
// CServerExoApp::GetCreatureByGameObjectID 0x0051C100 on *(0x00A1B4A4)+8 (VFX01 areaId, bridge FORM poll).
inline uintptr_t server_creature(uint32_t id) {
    const uintptr_t app = rd<uintptr_t>(0xa1b4a4);
    const uintptr_t s = app ? rd<uintptr_t>(app + 8) : 0;
    return s && id ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x51c100)(s, id) : 0;
}
inline uintptr_t client_app() {
    const uintptr_t app = rd<uintptr_t>(0xa1b4a4);
    return app ? rd<uintptr_t>(app + 4) : 0;
}
inline uintptr_t client_creature(uint32_t server_id) {
    const uintptr_t cl = client_app();
    if (!cl || !server_id) return 0;
    using Convert = uint32_t(__thiscall*)(uintptr_t, uint32_t);
    using Lookup = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
    const uint32_t cid = reinterpret_cast<Convert>(0x73fec0)(cl, server_id);
    uintptr_t cc = reinterpret_cast<Lookup>(0x73f550)(cl, cid);
    if (!cc && cid != server_id) cc = reinterpret_cast<Lookup>(0x73f550)(cl, server_id);
    return cc && (rd<uint32_t>(cc + 4) & 0x7fffffffu) == server_id ? cc : 0;
}
// The same humanoid anim-object gate as FLOURISH04 direct_anim, without the 0x27AE wield requirement.
inline bool body(uintptr_t cc, uintptr_t& anim, uintptr_t& gob) {
    anim = rd<uintptr_t>(cc + 0x68);
    gob = 0;
    if (!anim) return false;
    const uintptr_t vt = rd<uintptr_t>(anim);
    if (!vt || rd<uintptr_t>(vt + 0x40) != 0x860700 || rd<uintptr_t>(vt + 0x4c) != 0x860ac0 ||
        (rd<uintptr_t>(vt + 0x54) != 0x860ca0 && rd<uintptr_t>(vt + 0x54) != 0x8694c0) ||
        rd<uintptr_t>(vt + 0xe0) != 0x863650 || rd<uintptr_t>(vt + 0x38) != 0x860610)
        return false;
    if (rd<uint8_t>(anim + 0xc6) != 1) return false;
    gob = rd<uintptr_t>(anim + 0xb8);
    return gob && rd<uintptr_t>(gob) && rd<uintptr_t>(gob + 0x84);
}
// Bounded walk of the body's run list; fresh = the run just submitted at cursor 0.001.
inline uintptr_t find_run(uintptr_t gob, const char* name, bool fresh) {
    const unsigned n = rd<unsigned>(gob + 0xe0);
    const uintptr_t runs = rd<uintptr_t>(gob + 0xdc);
    if (n > 64 || (!runs && n)) return 0;
    for (unsigned i = 0; i < n; ++i) {
        const uintptr_t run = rd<uintptr_t>(runs + 4 * i);
        if (!run || rd<unsigned>(run + 8) != run_flags) continue;
        const uintptr_t clip = rd<uintptr_t>(run);
        if (!clip) continue;
        if (fresh) {
            if (rd<float>(run + 0x10) == .001f) return run;
        } else if (name && !strncmp(reinterpret_cast<const char*>(clip + 8), name, 32))
            return run;
    }
    return 0;
}
inline void submit(uintptr_t anim, unsigned row, float cursor) {
    using Play = void(__thiscall*)(uintptr_t, uint32_t, float, uint32_t, float);
    reinterpret_cast<Play>(rd<uintptr_t>(rd<uintptr_t>(anim) + 0x54))(anim, row, 1.f, run_flags, cursor);
}
inline void remove(uintptr_t gob, const char* name) {
    using Play = void(__thiscall*)(uintptr_t, const char*, float, unsigned, float);
    reinterpret_cast<Play>(rd<uintptr_t>(rd<uintptr_t>(gob) + 0x18))(gob, name, 1.f, 0x80, 0.f);
}
// Current body of the lease actor, same model only; never an old Gob.
inline bool lease_body(uintptr_t& anim, uintptr_t& gob) {
    const uintptr_t cc = client_creature(lease.actor);
    if (!cc || !body(cc, anim, gob)) return false;
    return !strncmp(reinterpret_cast<const char*>(rd<uintptr_t>(gob + 0x84) + 8), lease.model, 32);
}
inline void stop(const char* why) {
    if (lease.active) {
        __try {
            uintptr_t anim = 0, gob = 0;
            if (lease_body(anim, gob) && find_run(gob, lease.name, false)) remove(gob, lease.name);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            ++faults;
        }
        if (diag)
            diag("ITEMANIM02 present stop actor=%08x state=%04x name=%s cursor=%.3f/%.3f repairs=%u reason=%s",
                 lease.actor, lease.state, lease.name, double(lease.cursor), double(lease.length), lease.repairs, why);
    }
    lease = {};
}
inline bool refuse(const char* why) {
    ++refusals;
    if (diag && strcmp(last_refusal, why))
        diag("ITEMANIM02 present refused actor=%08x state=%04x reason=%s (native request only)", request.actor,
             request.state, why);
    last_refusal = why;
    return false;
}
inline bool start() {
    lease = {};
    const uintptr_t cc = client_creature(request.actor);
    if (!cc) return refuse("no_client_creature");
    uintptr_t anim = 0, gob = 0;
    if (!body(cc, anim, gob)) return refuse("not_humanoid_anim");
    using Map = uint16_t(__thiscall*)(uintptr_t, uint32_t);
    const unsigned row = reinterpret_cast<Map>(0x863650)(anim, request.state);
    if (!row || row == (request.state & 0xffffu) || row >= 10000) return refuse("unmapped_state");
    using Length = float(__thiscall*)(uintptr_t, uint32_t);
    const float length_ms = reinterpret_cast<Length>(0x860610)(anim, row);
    if (!std::isfinite(length_ms) || length_ms <= 50.f) return refuse("clip_missing");
    // Evidence for the root-cause question: the client's current animation, its Looping flag and FF queue size.
    const unsigned current = rd<uint16_t>(cc + 0x48), queue = rd<uint8_t>(cc + 0x60);
    using Loop = bool(__thiscall*)(uintptr_t, uint32_t);
    const int looping = reinterpret_cast<Loop>(0x7ef500)(cc, current) ? 1 : 0;
    submit(anim, row, .001f);
    const uintptr_t run = find_run(gob, nullptr, true);
    if (!run) return refuse("run_not_created");
    const uintptr_t clip = rd<uintptr_t>(run);
    if (!clip) return refuse("run_without_clip");
    lease.active = true;
    lease.actor = request.actor;
    lease.state = request.state;
    lease.action = request.action;
    lease.row = row;
    memcpy(lease.name, reinterpret_cast<const void*>(clip + 8), 32);
    lease.name[32] = 0;
    memcpy(lease.model, reinterpret_cast<const void*>(rd<uintptr_t>(gob + 0x84) + 8), 32);
    lease.model[32] = 0;
    const float length = rd<float>(clip + 0x50);
    lease.length = std::isfinite(length) && length > .05f ? length : length_ms * .001f;
    lease.cursor = .001f;
    ++starts;
    last_refusal = "none";
    if (diag)
        diag(
            "ITEMANIM02 present start actor=%08x action=%p state=%04x row=%u name=%s model=%s length=%.3f client_current=%u looping=%d ff_queue=%u",
            lease.actor, reinterpret_cast<void*>(lease.action), lease.state, row, lease.name, lease.model,
            double(lease.length), current, looping, queue);
    return true;
}
inline void maintain() {
    uintptr_t anim = 0, gob = 0;
    if (!lease_body(anim, gob)) {
        stop("body_changed");
        return;
    }
    if (const uintptr_t run = find_run(gob, lease.name, false)) {
        const float c = rd<float>(run + 0x10);
        if (std::isfinite(c) && c >= 0) lease.cursor = c;
        return;
    }
    // Removed by a native update. Finished (or nearly): let JA/native take it from here.
    if (lease.cursor >= lease.length - .05f || lease.repairs >= max_repairs) return;
    submit(anim, lease.row, lease.cursor > .001f ? lease.cursor : .001f);
    if (find_run(gob, lease.name, false)) {
        ++lease.repairs;
        ++repairs_total;
        if (diag)
            diag("ITEMANIM02 present repair actor=%08x name=%s cursor=%.3f repairs=%u", lease.actor, lease.name,
                 double(lease.cursor), lease.repairs);
    } else
        stop("repair_failed");
}
// Bridge frame, game thread, after kja_item_runtime::animation_poll. live_action = the IT02 lease's action token (0
// when no lease); stepped = that lease has seen the native handler stamp its clock (parameter count >= 9), so +0xD8 was
// written by THIS action and is not a stale state from before the pause.
inline void tick(bool holding, bool paused, uint32_t actor, uintptr_t live_action, bool stepped) {
    if (!enabled) {
        if (lease.active) stop("disabled");
        request = {};
        return;
    }
    __try {
        if (!holding || !live_action) {
            if (lease.active) stop("hold_end");
            request = {};
            tried_action = 0;
            tried_state = 0;
            last_refusal = "none";
            return;
        }
        if (lease.active && (lease.actor != actor || lease.action != live_action)) stop("identity");
        if (paused || !stepped) return; // frozen world: keep the run and its cursor, never resubmit
        const uintptr_t c = server_creature(actor);
        if (!c || rd<uint32_t>(c + 4) != actor) return;
        request.actor = actor;
        request.action = live_action;
        request.state = rd<uint32_t>(c + 0xd8);
        request.serial = ++serial;
        if (!item_state(request.state)) return; // ready/idle phases stay native
        if (lease.active && lease.state == request.state) {
            maintain();
            return;
        }
        if (lease.active) stop("next_state");
        if (tried_action == request.action && tried_state == request.state)
            return; // refused once already: native request only
        tried_action = request.action;
        tried_state = request.state;
        start();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++faults;
        lease = {};
        request = {};
        if (diag) diag("ITEMANIM02 present fault; native request only");
    }
}
}
