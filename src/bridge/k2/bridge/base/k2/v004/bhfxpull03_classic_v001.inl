// Included inside kja_bhabil_classic, after the existing Classic admission tests.
struct ClassicPull {
    uint32_t actor = 0, target = 0, item = 0, cue = 0;
    uintptr_t source = 0, victim = 0;
    uint64_t began = 0, last = 0;
    int hp = 0;
    float moved = 0.f;
    kja_vec3 feet{};
    bool left = false, drawn = false;
};
ClassicPull pulls[8]{};

void release_pull(ClassicPull& pull, const char* why) {
    if (!pull.cue) return;
    log("BHFXPULL03 release mode=classic actor=%08x target=%08x item=%08x cue=%u reason=%s moved_m=%.3f", pull.actor,
        pull.target, pull.item, pull.cue, why, pull.moved);
    pull = {};
}

void classic_pull(const policy::Cast& cast, uintptr_t source, uintptr_t victim, uint32_t cue) {
    nat::Facts from{}, to{};
    if (!cue || !safe(cast.actor, from) || !safe(cast.target, to) ||
        !kja_bhfxpull::start_range(std::hypot(from.feet.x - to.feet.x, from.feet.y - to.feet.y),
                                   from.feet.z - to.feet.z))
        return;
    ClassicPull* slot = nullptr;
    for (auto& pull : pulls) {
        if (pull.cue && pull.target == cast.target) return;
        if (!pull.cue && !slot) slot = &pull;
    }
    if (!slot) return;
    const auto now = classicNow();
    *slot = {cast.actor, cast.target, cast.item, cue, source, victim, now, now, from.hp, 0.f, to.feet};
    const auto equipped = kja_enemy::runtime.hk47_slot(source, 0x80u);
    slot->left = equipped && field<uint32_t>(equipped, 0x14) == cast.item;
    log("BHFXPULL03 travel mode=classic actor=%08x target=%08x item=%08x cue=%u", cast.actor, cast.target, cast.item,
        cue);
}

bool clear_pull_step(ClassicPull& pull, const kja_vec3& from, const kja_vec3& hint, kja_b2z_native::Env& env,
                     kja_vec3& next) {
    using namespace kja_bhfxpull;
    if (!env.face(hint, maxRise, maxRise, next) || std::fabs(next.z - from.z) > maxRise) return false;
    // First and halfway occupancy constrain the swept band. A native LOS ray across the same segment catches an
    // occluding room wall or closed door.
    const kja_vec3 middle{(from.x + next.x) * .5f, (from.y + next.y) * .5f, from.z};
    kja_vec3 floor{};
    if (!env.face(middle, maxRise, maxRise, floor) || !env.clear(floor) || !env.clear(next)) return false;
    const auto nativeArea = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(pull.victim);
    using kja_fpmuzzle::Clearance;
    for (const float height : {.35f, 1.10f}) {
        if (kja_fpmuzzle_native::trace(nativeArea, pull.target, {from.x, from.y, from.z + height},
                                       {next.x, next.y, next.z + height})
                .state != Clearance::clear)
            return false;
    }
    return true;
}

void tick_pulls(uint64_t now) {
    using namespace kja_bhfxpull;
    for (auto& pull : pulls) {
        if (!pull.cue || now - pull.last < 24u) continue;
        nat::Facts from{}, to{};
        auto& rt = kja_enemy::runtime;
        const bool current =
            live && nat::creature(pull.actor) == pull.source && nat::creature(pull.target) == pull.victim;
        const auto left = current ? rt.hk47_slot(pull.source, 0x80u) : 0;
        const auto right = current ? rt.hk47_slot(pull.source, 0x100u) : 0;
        const bool stillWorn =
            (left && field<uint32_t>(left, 0x14) == pull.item) || (right && field<uint32_t>(right, 0x14) == pull.item);
        if (!current || !stillWorn || now - pull.began > travelMs || now - pull.last > 120u ||
            kja_script::reason(kja_script::read(), true) != KJA_SCRIPT_NONE || !safe(pull.actor, from) ||
            !safe(pull.target, to) || from.hp < pull.hp || !nat::is_enemy(pull.target, pull.actor) ||
            !visible(pull.actor, pull.target) ||
            ((rt.read_effects(pull.source) | rt.read_effects(pull.victim)) &
             (kja_stun::hold_bits | KJA_NPC_E_KNOCKDOWN)) ||
            kja_b2z::dxy(to.feet, pull.feet) > .35f) {
            release_pull(pull, "interrupted");
            continue;
        }
        const float gap = kja_b2z::dxy(from.feet, to.feet);
        const auto step = advance(gap, from.feet.z - to.feet.z, int(now - pull.last));
        if (!(step > 0.f)) {
            release_pull(pull, gap <= standOff + .02f ? "standoff" : "range");
            continue;
        }
        kja_b2z_native::Env env{game_thread, pull.target, area, handoff_visible};
        const kja_vec3 hint{to.feet.x + (from.feet.x - to.feet.x) * step / gap,
                            to.feet.y + (from.feet.y - to.feet.y) * step / gap, to.feet.z};
        kja_vec3 next{};
        if (!clear_pull_step(pull, to.feet, hint, env, next) || !env.commit(next)) {
            release_pull(pull, "wall_los_or_floor");
            continue;
        }
        pull.last = now;
        pull.feet = next;
        pull.moved += step;
    }
}
