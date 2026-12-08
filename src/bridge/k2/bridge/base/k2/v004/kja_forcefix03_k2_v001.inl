// Include after force_DROIDWHEEL01 in the byte-gated K2 registration unit.
namespace kja_forcefix03_k2 {
using namespace kja_forcefix03;
using kja_cb_native::field;
using kja_cb_native::server;
using kja_cb_native::creature;
using kja_cb_native::hp;

inline WardSink presenter = nullptr; // FORCEVFX02 handler. Called on the host game thread.
inline WardPose last_held_pose{};
inline uint32_t held_actor = 0, held_area = 0;
inline int held_rank = 0;
inline bool classic_admitted = false, classic_enabled = false, classic_fault = false;
inline bool placeholder_enabled = false;
inline WardEvent pulse_queue[8]{};
inline unsigned pulse_count = 0;

// Native point effect used by NPCMODES01. Preview only with an admitted FORCEPOW01 Tutaminis row 2300. Drain outside
// native damage dispatch.
inline void flush_placeholder() {
    const unsigned pending = pulse_count;
    pulse_count = 0;
    if (!placeholder_enabled || presenter || !pending) return;
    __try {
        uint32_t actor, area;
        if (!kja_throw_trace::identity(actor, area)) return;
        const auto cc = kja_vfx_native::creature(kja_vfx_native::client());
        const auto ca = cc ? kja_vfx_native::at<uintptr_t>(cc, 0x20) : 0;
        if (!ca) return;
        const auto play = reinterpret_cast<int(__thiscall*)(void*, uint32_t, float, float, float)>(0x7a7ac0);
        for (unsigned i = 0; i < pending; ++i) {
            const auto& e = pulse_queue[i];
            if (e.actor == actor && e.area == area) {
                const auto& p = e.pose.origin;
                play(kja_vfx_native::ptr(ca), 2300, p.x, p.y, p.z);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        placeholder_enabled = false;
    }
}

inline WardPose pose(uintptr_t actor) {
    if (!actor) return {};
    const auto feet = field<kja_vec3>(actor, 0x94);
    const auto facing = field<kja_vec3>(actor, 0xa0);
    return ward_pose({feet.x, feet.y, feet.z}, {facing.x, facing.y, facing.z});
}
inline WardPose lookup_pose(uint32_t actor, uint32_t area) {
    __try {
        const auto srv = server(), c = srv ? creature(srv, actor) : 0;
        if (c && field<uint32_t>(c, 0x90) == area && hp(c) > 0) return pose(c);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return {};
}
inline void emit(WardEvent event) {
    if (!event.pose.valid) return;
    if (event.phase != Phase::sustain) {
        const char* phase = event.phase == Phase::begin ? "begin" : event.phase == Phase::end ? "end" : "absorb";
        KJA_THROW_LOG(
            "FORCEFIX03 ward phase=%s mode=%s actor=%08x area=%08x rank=%d absorbed=%d fp_before=%d fp_after=%d pos=%.3f,%.3f,%.3f facing=%.3f,%.3f,%.3f",
            phase, event.mode == Mode::classic ? "classic" : "jka", event.actor, event.area, event.rank, event.absorbed,
            event.fp_before, event.fp_after, double(event.pose.origin.x), double(event.pose.origin.y),
            double(event.pose.origin.z), double(event.pose.forward.x), double(event.pose.forward.y),
            double(event.pose.forward.z));
    }
    if (presenter)
        presenter(event);
    else if (placeholder_enabled && (event.phase == Phase::begin || event.phase == Phase::absorb) &&
             pulse_count < sizeof(pulse_queue) / sizeof(*pulse_queue))
        pulse_queue[pulse_count++] = event;
}
inline void ward_event(const kja_forcefix02::WardEvent& event) {
    using Legacy = kja_forcefix02::WardPhase;
    if (event.phase == Legacy::begin) {
        held_actor = event.actor;
        held_area = event.area;
        held_rank = event.rank;
        last_held_pose = lookup_pose(event.actor, event.area);
        emit({Phase::begin, event.mode, event.actor, event.area, event.rank, last_held_pose});
    } else if (event.phase == Legacy::end) {
        const auto ending = last_held_pose;
        held_rank = 0;
        last_held_pose = {};
        emit({Phase::end, event.mode, event.actor, event.area, event.rank, ending});
    } else {
        const auto where = lookup_pose(event.actor, event.area);
        emit({Phase::absorb, event.mode, event.actor, event.area, event.rank, where, event.absorbed, event.fp_before,
              event.fp_after});
    }
}
inline void sustain() {
    if (!held_rank) return;
    const auto where = lookup_pose(held_actor, held_area);
    if (!where.valid) {
        kja_cb_native::forcefix02_ward.stop();
        return;
    }
    if (!last_held_pose.valid) emit({Phase::begin, Mode::jka, held_actor, held_area, held_rank, where});
    last_held_pose = where;
    emit({Phase::sustain, Mode::jka, held_actor, held_area, held_rank, where});
}

inline int learned(uintptr_t stats) {
    const unsigned classes = field<uint8_t>(stats, 0x8d);
    if (classes > 8) return 0;
    int rank = 0;
    if (kja_force02::tutaremove57) return 0; // Tutaminis removed - the rows stay for saves, the passive never runs
    for (unsigned i = 0; i < classes; ++i) {
        const auto cls = stats + 0x90 + i * 0x28;
        const auto list = field<uintptr_t>(cls, 0);
        const unsigned count = field<uint16_t>(cls, 4);
        if (count > 4096 || (!list && count)) return 0;
        for (unsigned j = 0; j < count; ++j) {
            const auto id = field<uint32_t>(list, j * 4);
            if (id == 307)
                rank = 2;
            else if (id == 306 && rank == 0)
                rank = 1;
        }
    }
    return rank;
}
struct ClassicHit {
    uint32_t actor = 0, area = 0;
    uintptr_t object = 0, integers = 0;
    int old_energy = 0, old_electrical = 0, old_total = 0, rank = 0, absorbed = 0;
};
inline ClassicHit prepare(uintptr_t object, uintptr_t effect, int loading) {
    ClassicHit result{};
    if (!classic_enabled || !classic_admitted || classic_fault || loading || !object || !effect) return result;
    __try {
        if (field<uint16_t>(effect, 8) != 0x26 || field<uint32_t>(effect, 0x30) < 21 || field<int>(object, 0xfc) ||
            field<int>(0xa7e120, 0))
            return result;
        const auto ints = field<uintptr_t>(effect, 0x34);
        // For stock ranged attack effects, flags 19/20 establish a resolved attack and skip the later shield pass in
        // OnApplyDamage.
        if (!ints || field<int>(ints, 19 * 4) != 1 || field<int>(ints, 20 * 4) != 1) return result;
        uint32_t actor, area;
        if (!kja_throw_trace::identity(actor, area) || actor != field<uint32_t>(object, 4) ||
            area != field<uint32_t>(object, 0x90) || hp(object) <= 0)
            return result;
        const auto srv = server();
        const auto creator = field<uint32_t>(effect, 0x18);
        const auto source = srv ? creature(srv, creator) : 0;
        if (!source || source == object || field<uint32_t>(source, 0x90) != area ||
            (!kja_cb_native::is_enemy(srv, actor, creator) && !kja_cb_native::is_enemy(srv, creator, actor)))
            return result;
        const auto stats = field<uintptr_t>(object, 0x1198);
        const int rank = stats ? learned(stats) : 0;
        if (!rank) return result;
        const int old_e = field<int>(ints, 12 * 4), old_l = field<int>(ints, 7 * 4), old_t = field<int>(ints, 14 * 4);
        const auto cut = kja_forcefix02::absorb(rank, old_e, old_l, old_t, 0);
        if (!cut.absorbed) return result;
        field<int>(ints, 12 * 4) = cut.energy;
        field<int>(ints, 7 * 4) = cut.electrical;
        field<int>(ints, 14 * 4) = old_t - cut.absorbed;
        return {actor, area, object, ints, old_e, old_l, old_t, rank, cut.absorbed};
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        classic_fault = true;
    }
    return result;
}
inline void restore(const ClassicHit& hit) {
    if (!hit.absorbed) return;
    __try {
        field<int>(hit.integers, 12 * 4) = hit.old_energy;
        field<int>(hit.integers, 7 * 4) = hit.old_electrical;
        field<int>(hit.integers, 14 * 4) = hit.old_total;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        classic_fault = true;
    }
}
inline void commit(const ClassicHit& hit) {
    if (!hit.absorbed || !classic_admitted || classic_fault) return;
    __try {
        uint32_t actor, area;
        if (!kja_throw_trace::identity(actor, area) || actor != hit.actor || area != hit.area) return;
        const auto srv = server(), c = srv ? creature(srv, actor) : 0;
        if (!c || c != hit.object || hp(c) <= 0) return;
        const auto stats = field<uintptr_t>(c, 0x1198);
        if (!stats) return;
        auto& base = field<int16_t>(stats, 0x130);
        const int temp = field<int16_t>(stats, 0x132);
        const int max_fp = int(reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x57eca0)(c));
        if (base < 0 || temp < 0 || max_fp <= 0) return;
        const int before = base + temp;
        const int room = kja_forcefix02::min_int(32767 - base, max_fp - before);
        const auto credit = kja_forcefix02::absorb(hit.rank, hit.absorbed, 0, hit.absorbed, room);
        base = int16_t(base + credit.force_gain);
        emit({Phase::absorb, Mode::classic, actor, area, hit.rank, pose(c), hit.absorbed, before, base + temp});
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        classic_fault = true;
    }
}
#include "forcefix08_native_ward_v001.inl"
inline int dispatch(kja_throw_trace::Apply original, uintptr_t self, uintptr_t object, uintptr_t effect, int loading) {
    const auto force = forcefix08_take_force(object, effect, loading);
    if (force.hit.absorbed) return forcefix08_apply_force(original, self, object, effect, loading, force);
    const auto hit = prepare(object, effect, loading);
    int result = 0;
    __try {
        result = original(self, object, effect, loading);
    } __finally {
        restore(hit);
    }
    if (result) commit(hit);
    return result;
}
}
