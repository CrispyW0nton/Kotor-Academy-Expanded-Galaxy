#pragma once
// (c007): target_INPUT02b_HUD05_v001.h, when included first, supersedes this body.
#ifndef KJA_TARGET02_HUD05
#define KJA_TARGET02_V001_INCLUDED 1
#include "input_core_INPUT02b_v001.h"
#include "interact_INPUT01_v001.h"
// Client selection IDs are normalized to server IDs on storage (00798160). No native pointer is retained. The native
// focus list is the eligibility source.
namespace kja_target02 {
using kja_interact::field;
inline kja_input02::Selection selection;
inline uint32_t player = kja_input02::none, area = kja_input02::none, epoch = 1;
inline bool active = false, drawn = false, faulted = false;
inline float range_m = 40.f;
inline uintptr_t client() {
    const auto app = field<uintptr_t>(0xa1b4a4, 0);
    return app ? field<uintptr_t>(app, 4) : 0;
}
inline uint32_t server_id(uint32_t id) {
    return id == kja_input02::none ? id : id & 0x7fffffffu;
}
inline uint32_t client_id(uint32_t id) {
    return id == kja_input02::none ? id : id | 0x80000000u;
}
inline uintptr_t resolve(uintptr_t cl, uint32_t id) {
    if (id == kja_input02::none || id == player) return 0;
    auto ci = cl ? field<uintptr_t>(cl, 4) : 0;
    if (!ci) return 0;
    const auto list = field<uintptr_t>(ci, 0x2a8);
    const int n = field<int>(ci, 0x2ac);
    if (n < 0 || n > 4096 || (!list && n)) return 0;
    bool listed = false;
    for (int i = 0; i < n; ++i)
        if (server_id(field<uint32_t>(list, i * 12)) == id) {
            listed = true;
            break;
        }
    if (!listed) return 0;
    const auto obj = kja_interact::client_object(cl, client_id(id));
    const auto pc = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x73f450)(cl);
    if (!obj || !pc || !kja_interact::vcast(obj, 0x138)) return 0;
    // Server area membership also protects a retained client list during an area load.
    const auto srv = kja_cb_native::server();
    const auto raw = srv ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x51c0a0)(srv, id) : 0;
    const auto so = raw ? kja_interact::vcast(raw, 0x10) : 0;
    if (!so || field<uint32_t>(so, 0x90) != area) return 0;
    float d2 = 0;
    for (unsigned off = 0x24; off <= 0x2c; off += 4) {
        const float d = field<float>(obj, off) - field<float>(pc, off);
        if (!std::isfinite(d)) return 0;
        d2 += d * d;
    }
    if (d2 > range_m * range_m || !reinterpret_cast<bool(__thiscall*)(uintptr_t, uintptr_t)>(0x778510)(pc, obj))
        return 0;
    return obj;
}
inline void reset() {
    selection.reset(++epoch);
    active = false;
}
inline void context(bool on, bool weapon_drawn, uint32_t pid, uint32_t aid) {
    if (player != pid || area != aid || (!on && active)) {
        reset();
        player = pid;
        area = aid;
    }
    active = on && !faulted;
    drawn = weapon_drawn;
}
inline bool apply(uint32_t id) {
    __try {
        const auto cl = client(), ci = cl ? field<uintptr_t>(cl, 4) : 0;
        if (!ci) return false;
        const auto obj = resolve(cl, id);
        if (id != kja_input02::none && !obj) return false;
        kja_interact::focus(ci, obj, client_id(id));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        reset();
        return false;
    }
}
inline bool cycle(unsigned event) {
    if (!active || (event != 204 && event != 205)) return false;
    __try {
        // Native event dispatcher retains CycleFocus direction and mode arguments.
        const auto current = client();
        if (selection.id != kja_input02::none && !resolve(current, selection.id))
            selection.pick(kja_input02::none, epoch);
        if (!apply(selection.id) || !kja_interact::dispatch(event)) return false;
        const auto cl = client(), ci = cl ? field<uintptr_t>(cl, 4) : 0;
        if (!ci) return false;
        const uint32_t id = server_id(field<uint32_t>(ci, 0x2b4));
        selection.pick(resolve(cl, id) ? id : kja_input02::none, epoch);
        KJA_HUD_LOG("INPUT02 target source=manual id=%08x epoch=%u event=%u", selection.id, epoch, event);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        reset();
        return false;
    }
}
inline uint32_t aimed(const kja_ja_block& j) {
    const auto cl = client(), ci = cl ? field<uintptr_t>(cl, 4) : 0;
    if (!ci) return kja_input02::none;
    const auto list = field<uintptr_t>(ci, 0x2a8);
    const int n = field<int>(ci, 0x2ac);
    if (n < 0 || n > 4096 || (!list && n)) return kja_input02::none;
    uint32_t best = kja_input02::none;
    float score = 1e30f;
    for (int i = 0; i < n; ++i) {
        const auto id = server_id(field<uint32_t>(list, i * 12));
        const auto obj = resolve(cl, id);
        if (!obj) continue;
        const float pos[3] = {field<float>(obj, 0x24), field<float>(obj, 0x28), field<float>(obj, 0x2c) + .8f};
        const float s = kja_input::cone_score(&j.cam_pos_k2.x, &j.cam_forward.x, &j.feet_k2.x, pos);
        if (s >= 0 && s < score) {
            best = id;
            score = s;
        }
    }
    return best;
}
inline kja_hud02::Key choose(kja_hud02::Key automatic, const kja_hud02::View& view, const kja_cb_k2& combat,
                             const kja_ja_block& j) {
    const auto cl = client();
    const bool valid = resolve(cl, selection.id) != 0;
    bool deliberate = false;
    for (uint32_t i = 0; i < combat.entity_count; ++i)
        if (combat.entities[i].object_id == automatic.id)
            deliberate = kja_hud02::metric(view, combat.entities[i]).kind < 2; // exclude nearby fallback takeover
    const auto old = selection.id;
    const auto id =
        selection.choose(epoch, valid, drawn, drawn ? automatic.id : aimed(j), deliberate, GetTickCount64());
    if (old != id)
        KJA_HUD_LOG("INPUT02 target source=%s id=%08x epoch=%u", drawn ? "aim_hostile" : "aim_native", id, epoch);
    return {id, id == automatic.id ? automatic.generation : epoch};
}
}
#endif
