#pragma once
#include "huyang_spar_input_HY7INPUT01_v001.h"
#include "beast_tame_native_TAME01_v001.h"
#include "combat_native_CB01_v001.h"

namespace kja_hy7input {
namespace tn = kja_testkit_native;
namespace cb = kja_cb_native;
inline State state;
struct Lesson {
    uint32_t player = 0, area = 0, tutor = 0;
    uint64_t refresh = 0, admitted_until = 0;
    bool active = false;
};
inline Lesson lesson;

inline uint32_t find_tutor(const tn::Vm& vm) {
    constexpr int get_object_by_tag = 200;
    constexpr uintptr_t stock_get_object_by_tag = 0x685500;
    char tag[] = "hy_huyang_dan";
    tn::ExoStr name{tag, sizeof(tag) - 1};
    const int depth = tn::depth(vm);
    uint32_t id = tn::invalid_object;
    bool ok = false;
    __try {
        ok = reinterpret_cast<const uintptr_t*>(vm.table)[get_object_by_tag] == stock_get_object_by_tag &&
             tn::push_int(vm, 0) && tn::push_string(vm, &name) && tn::run(vm, get_object_by_tag, 2) >= 0 &&
             tn::pop_object(vm, &id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(vm, depth);
    return ok && id != tn::invalid_object ? id : 0;
}

inline bool hostile_tutor(uint32_t tutor, uint32_t player, uint32_t area) {
    __try {
        const auto server = cb::server();
        const auto pc = server ? cb::creature(server, player) : 0;
        const auto npc = server ? cb::creature(server, tutor) : 0;
        return pc && npc && cb::field<uint32_t>(pc, 0x90) == area && cb::field<uint32_t>(npc, 0x90) == area &&
               cb::hp(pc) > 0 && cb::hp(npc) > 0 && cb::is_enemy(server, tutor, player) &&
               cb::is_enemy(server, player, tutor);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Grant admission reads the current phase before publishing the first peer force state.
inline bool active_tutor_for_grant(uint32_t tutor, uint32_t player, uint32_t area) {
    if (!tutor || !player || !area || tutor == player || tutor == tn::invalid_object || player == tn::invalid_object ||
        area == tn::invalid_object || !hostile_tutor(tutor, player, area))
        return false;
    constexpr int get_global_number = 580;
    constexpr uintptr_t stock_get_global_number = 0x67db70;
    tn::Vm vm{};
    if (tn::open(vm) != tn::Open::ok) return false;
    int phase = 0;
    __try {
        return reinterpret_cast<const uintptr_t*>(vm.table)[get_global_number] == stock_get_global_number &&
               kja_tame_native::number(vm, "HY7_PHASE", phase) && phase == 3 && find_tutor(vm) == tutor;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Lookup is limited to the exact lesson, and refreshed immediately on an attack press. A cached phase can only
// authorize against a still-live, mutually hostile actor in this area.
inline uint32_t opponent(bool eligible, uint32_t player, uint32_t area, bool press, uint64_t now) {
    if (!eligible || !player || !area || area == tn::invalid_object) {
        lesson = {};
        return 0;
    }
    if (lesson.player != player || lesson.area != area) lesson = {player, area};
    if (press || now >= lesson.refresh) {
        lesson.refresh = now + 100;
        tn::Vm vm{};
        int phase = 0;
        if (tn::open(vm) == tn::Open::ok && kja_tame_native::number(vm, "HY7_PHASE", phase)) {
            lesson.active = phase == 3; // HY7_ACTIVE in hy7_spar.nss
            lesson.admitted_until = lesson.active ? now + 750 : 0;
            if (!lesson.active)
                lesson.tutor = 0;
            else if (!lesson.tutor)
                lesson.tutor = find_tutor(vm);
        }
    }
    if (!lesson.active || !lesson.tutor || now > lesson.admitted_until) return 0;
    if (hostile_tutor(lesson.tutor, player, area)) return lesson.tutor;
    lesson.tutor = 0;
    return 0;
}

inline bool damage_pair(uint32_t attacker, uint32_t target, uint32_t area) {
    return kja_hy7train::admitted_pair(lesson.active, lesson.player, lesson.tutor, lesson.area, lesson.admitted_until,
                                       target, attacker, area, GetTickCount64()) &&
           hostile_tutor(attacker, target, area);
}
}
