// Include once in combat_native_CB01, inside namespace kja_cb_native.
using kja_forcefix02::Mode;
inline kja_forcefix02::Ward forcefix02_ward;

struct Forcefix02Hit {
    int rank = 0;
    int absorbed = 0;
    int force_gain = 0;
};

inline Forcefix02Hit forcefix02_prepare(uintptr_t defender, uint32_t target, uint32_t area_id,
                                        const kja_cb::DamageRequest& request, const DamageOptions& opts, bool reflected,
                                        kja_cb::DamageEffect& formatted) {
    if (!opts.incoming || reflected || opts.unarmed || opts.creature || opts.souls01_red ||
        request.kind != KJA_CB_BLASTER || GetModuleHandleW(L"swkotor.exe"))
        return {};
    const int rank = forcefix02_ward.rank(Mode::jka, target, area_id, 2);
    if (!rank || !defender || hp(defender) <= 0 || field<int>(defender, 0xfc)) return {};
    const auto srv = server(), source = srv ? creature(srv, request.attacker) : 0;
    if (!source || source == defender || field<uint32_t>(source, 0x90) != area_id) return {};
    const auto origin = field<kja_vec3>(source, 0x94), feet = field<kja_vec3>(defender, 0x94);
    const auto facing = field<kja_vec3>(defender, 0xa0);
    if (!kja_forcefix02::front(origin.x - feet.x, origin.y - feet.y, facing.x, facing.y)) return {};
    const auto stats = field<uintptr_t>(defender, 0x1198);
    if (!stats) return {};
    const int base = field<int16_t>(stats, 0x130);
    const int temporary = field<int16_t>(stats, 0x132);
    const int max_fp = int(reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x57eca0)(defender));
    if (base < 0 || temporary < 0 || max_fp <= 0) return {};
    auto& hit = formatted.ints;
    const auto absorb = kja_forcefix02::absorb(rank, hit[12], hit[7], hit[14],
                                               kja_forcefix02::min_int(32767 - base, max_fp - base - temporary));
    hit[12] = absorb.energy;
    hit[7] = absorb.electrical;
    hit[14] -= absorb.absorbed;
    return {rank, absorb.absorbed, absorb.force_gain};
}

inline void forcefix02_commit(uintptr_t defender, uint32_t target, uint32_t area_id, Forcefix02Hit hit) {
    if (!hit.absorbed || !defender || hp(defender) <= 0) return;
    const auto stats = field<uintptr_t>(defender, 0x1198);
    if (!stats) return;
    auto& base = field<int16_t>(stats, 0x130);
    const int temporary = field<int16_t>(stats, 0x132);
    const int maximum = int(reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x57eca0)(defender));
    if (base < 0 || temporary < 0 || maximum <= 0) return;
    const int before = base + temporary;
    const int room = kja_forcefix02::min_int(32767 - base, maximum - before);
    const int gain = room > 0 ? kja_forcefix02::min_int(room, hit.force_gain) : 0;
    base = int16_t(base + gain);
    if (forcefix02_ward.sink)
        forcefix02_ward.sink({kja_forcefix02::WardPhase::absorb, Mode::jka, target, area_id, hit.rank, hit.absorbed,
                              before, base + temporary});
}
