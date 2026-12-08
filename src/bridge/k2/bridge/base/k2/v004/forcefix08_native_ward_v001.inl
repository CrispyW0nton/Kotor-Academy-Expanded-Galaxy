// Included in the existing exact-EXE damage dispatch owner.
inline bool forcefix08_native_ward_enabled = false;

struct WardForceHit {
    uintptr_t receiver = 0, integers = 0;
    uint32_t actor = 0, area = 0, source = 0, spell = 0;
    int original_total = 0;
    kja_cb_native::Forcefix02Hit hit{};
};

inline bool forcefix08_force_row(uint32_t spell) {
    if (!kja_force_tiers_native::prepare()) return false;
    for (const auto& row : kja_force_tiers_native::runtime.rows) {
        if (row.id != spell) continue;
        const auto name = kja_force_tiers::lower(row.label);
        return name.compare(0, 5, "kjfp_") == 0 || name.compare(0, 5, "kjfd_") == 0 ||
               name.compare(0, 12, "force_power_") == 0;
    }
    return false;
}

inline WardForceHit forcefix08_take_force(uintptr_t object, uintptr_t effect, int loading) {
    WardForceHit hit{};
    if (!forcefix08_native_ward_enabled || loading || !object || !effect) return hit;
    __try {
        if (field<uint16_t>(effect, 8) != 0x26 || field<uint32_t>(effect, 0x30) < 21 || field<int>(object, 0xfc) ||
            field<int>(0xa7e120, 0) || hp(object) <= 0)
            return {};
        if (!kja_throw_trace::identity(hit.actor, hit.area) || hit.actor != field<uint32_t>(object, 4) ||
            hit.area != field<uint32_t>(object, 0x90))
            return {};
        const int rank = kja_cb_native::forcefix02_ward.rank(Mode::jka, hit.actor, hit.area, 2);
        if (!rank) return {};
        hit.integers = field<uintptr_t>(effect, 0x34);
        // The CB01 receiver already handled resolved, post-roll blaster damage. Only a native, unadjusted,
        // Force-row-attributed damage effect enters here.
        if (!hit.integers || field<int>(hit.integers, 19 * 4) != 0) return {};
        hit.spell = field<uint32_t>(effect, 0x1c);
        if (!forcefix08_force_row(hit.spell)) return {};
        hit.source = field<uint32_t>(effect, 0x18);
        const auto srv = server(), source = srv ? creature(srv, hit.source) : 0;
        if (!source || source == object || field<uint32_t>(source, 0x90) != hit.area ||
            !kja_cb_native::is_enemy(srv, hit.actor, hit.source))
            return {};
        const auto from = field<kja_vec3>(source, 0x94), to = field<kja_vec3>(object, 0x94);
        const auto facing = field<kja_vec3>(object, 0xa0);
        if (!kja_forcefix02::front(from.x - to.x, from.y - to.y, facing.x, facing.y)) return {};
        const int absorbed = field<int>(hit.integers, 14 * 4);
        if (absorbed <= 0 || absorbed > 32767) return {};
        hit.original_total = absorbed;
        hit.receiver = object;
        hit.hit = {rank, absorbed, kja_forcefix02::min_int(rank == 1 ? 3 : 5, absorbed)};
        // K2 OnApplyDamage returns before processing channels when total is zero.
        field<int>(hit.integers, 14 * 4) = 0;
        return hit;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        forcefix08_native_ward_enabled = false;
        return {};
    }
}

inline int forcefix08_apply_force(kja_throw_trace::Apply original, uintptr_t self, uintptr_t object, uintptr_t effect,
                                  int loading, const WardForceHit& hit) {
    int result = 0;
    __try {
        result = original(self, object, effect, loading);
    } __finally {
        field<int>(hit.integers, 14 * 4) = hit.original_total;
    }
    if (result) {
        __try {
            const auto srv = server(), receiver = srv ? creature(srv, hit.actor) : 0;
            if (receiver && receiver == hit.receiver && field<uint32_t>(receiver, 0x90) == hit.area) {
                kja_cb_native::forcefix02_commit(receiver, hit.actor, hit.area, hit.hit);
                KJA_THROW_LOG("FORCEFIX08 ward_native_force actor=%08x source=%08x spell=%u absorbed=%d", hit.actor,
                              hit.source, hit.spell, hit.hit.absorbed);
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            forcefix08_native_ward_enabled = false;
        }
    }
    return result;
}
