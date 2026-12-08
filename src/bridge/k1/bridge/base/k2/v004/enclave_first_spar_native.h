#pragma once
#include "enclave_first_spar.h"
#include "huyang_spar_native_HY7INPUT01_v001.h"

namespace kja_hy245 {
namespace tn = kja_testkit_native;
namespace cb = kja_cb_native;

inline bool read_tutor(uint32_t tutor, uint32_t player, uint32_t area) {
    __try {
        const auto server = cb::server();
        const auto pc = server ? cb::creature(server, player) : 0;
        const auto npc = server ? cb::creature(server, tutor) : 0;
        return pc && npc && cb::field<uint32_t>(pc, 0x90) == area && cb::field<uint32_t>(npc, 0x90) == area &&
               cb::hp(pc) > 0 && cb::hp(npc) > 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool read(uint32_t actor, uint32_t area, int& phase, int& reason) {
    tn::Vm vm{};
    if (tn::open(vm) != tn::Open::ok) return false;
    __try {
        if (reinterpret_cast<const uintptr_t*>(vm.table)[580] != 0x67db70 ||
            reinterpret_cast<const uintptr_t*>(vm.table)[681] != 0x682e10 ||
            !kja_tame_native::number(vm, "HY7_PHASE", phase))
            return false;
        if (phase < 0 || phase > 3) return false;
        const auto tutor = kja_hy7input::find_tutor(vm);
        if (!tutor || !read_tutor(tutor, actor, area)) return phase == 0;
        int diagnostic = 0;
        if (kja_tame_native::local(vm, tutor, 29, diagnostic)) reason = diagnostic;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline void poll(bool scope, uint32_t actor, uint32_t area, uint64_t now, void (*log)(const char*, ...)) {
    if (!scope || !actor || !area || actor == tn::invalid_object || area == tn::invalid_object) {
        seat = {};
        return;
    }
    if (!seat.same(actor, area)) seat = {actor, area};
    if (now < seat.next) return;
    seat.next = now + 48;
    int phase = 0, reason = 0;
    if (!read(actor, area, phase, reason)) return;
    if (log && (phase != seat.phase || (reason && reason != seat.reason)))
        log("ENCLAVESPAR245 phase=%d prior=%d retry_reason=%d player=%08x area=%08x", phase, seat.phase, reason, actor,
            area);
    seat.observe(phase, reason, now);
}
}
