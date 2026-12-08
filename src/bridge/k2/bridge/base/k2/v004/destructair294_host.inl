// Included by the host Force publisher, after Seen. Both campaigns use the qualified K2 VM.
namespace destructair {
using kja_heal01::get;
struct Victim {
    uint32_t id = 0, gen = 0, owner = 0, cue = 0;
    uint64_t prior = 0, beforeState = 0, beforeLaunch = 0, effect = 0, contact = 0;
    uint32_t rawRow = ~0u;
    bool attempted = false, observing = false;
};
struct Cast {
    uint32_t serial = 0, seq = 0, epoch = 0, area = 0, player = 0;
    char token[48]{};
    Victim victims[7]{};
};
inline Cast cast;
struct Admission {
    uint32_t serial = 0, seq = 0, epoch = 0, area = 0, player = 0;
};
inline Admission input;
inline void remember(uint32_t serial, uint32_t row, const forcevisible139::CastTarget& key) {
    cast = {};
    input = {};
    const auto& r = kja_heal01::record;
    if (serial && row == 320 && key.cast == serial && key.epoch && r.active && r.seq && r.spell == row &&
        r.actor == key.actor && r.area == key.area)
        input = {serial, r.seq, key.epoch, key.area, key.actor};
}

inline bool world() {
    const auto& r = kja_enemy::runtime;
    const auto& in = r.in;
    return host.enabled && in.requested && in.action && !in.paused && !in.gui && in.focus && !in.loading &&
           !in.scripted && r.live() && r.peer_fresh && !kja_cr02_bridge::faulted && host.epoch &&
           r.out.host_epoch == host.epoch && r.area == host.area && r.player == host.player && kja_slamheld_vm::ready &&
           kja_slamheld_vm::live_selected() && kja_heal01::observing() &&
           offence01::match(320, 1311) == ff01::Destruction;
}

inline bool paid() {
    const auto& r = kja_heal01::record;
    return r.active && r.seq && r.spell == 320 && r.actor == host.player && r.area == host.area && r.scripts == 1 &&
           r.cost_calls == 1 && r.cost_ok == 1 && !_stricmp(r.script, "kjfd_cast");
}

inline bool wire(kjfp::State& state) {
    return kjfp::snapshot(state) && state.pid == GetCurrentProcessId() && state.cast && state.castrow == 320 &&
           state.area == host.area && state.player == host.player;
}

inline bool current() {
    kjfp::State w{};
    return cast.serial && cast.epoch == host.epoch && cast.area == host.area && cast.player == host.player && world() &&
           paid() && kja_heal01::fdReturned == cast.seq && kja_heal01::record.seq == cast.seq && wire(w) &&
           w.cast == cast.serial;
}

// The VM runs and saves code after its 13-byte NCS header. Verify the executing situation itself so a different script
// or an old queued resource cannot supply a result.
inline bool imageMatchesImpl(const uint8_t* code, int size) {
    return size == fdCodeSize && kja_dism4_native::hash(code, size) == fdCodeSHA;
}
inline bool executing(uint32_t player) {
    __try {
        const auto vm = get<uintptr_t>(kja_testkit_native::vm_global, 0);
        const auto in = get<uintptr_t>(vm, 0x1c);
        const int level = get<int>(in, 0x28);
        if (level < 0 || level >= 8 || !get<int>(in, 0x16c + 4 * level) ||
            get<uint32_t>(in, 0x18c + 4 * level) != player)
            return false;
        const auto script = in + 0x2c + 0x28 * level;
        const auto code = get<const uint8_t*>(script, 0x10);
        return code && imageMatchesImpl(code, get<int>(script, 0x14));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool seat(unsigned i, const Victim& v) {
    const auto& rt = kja_enemy::runtime;
    const auto& o = rt.owner.slot[i];
    const auto& r = rt.slot[i];
    return v.id && v.gen && v.owner && o.state == KJA_NPC_OWNED && o.object_id == v.id && o.owner_epoch == v.owner &&
           r.active_echo && r.grant.hp > 0 && r.grant.object_id == v.id && r.grant.generation == v.gen &&
           r.grant.owner_epoch == v.owner;
}

inline unsigned part(unsigned i) {
    const uint32_t word = i < 5 ? cast.serial : cast.epoch;
    return (word >> (7 * (i % 5))) & 127u;
}
inline bool arm() {
    kjfp::State w{};
    if (!world() || !paid() || !wire(w) || !executing(host.player) || kja_heal01::fdInvoking != kja_heal01::record.seq)
        return false;
    if (cast.seq == kja_heal01::record.seq || input.seq != kja_heal01::record.seq || input.serial != w.cast ||
        input.epoch != host.epoch || input.area != host.area || input.player != host.player)
        return false;
    cast = {};
    cast.serial = w.cast;
    cast.seq = kja_heal01::record.seq;
    cast.epoch = host.epoch;
    cast.area = host.area;
    cast.player = host.player;
    size_t length = 0;
    for (unsigned j = 0; j < 10; ++j)
        length += sprintf_s(cast.token + length, sizeof(cast.token) - length, "%u.", part(j));
    const auto& rt = kja_enemy::runtime;
    for (unsigned i = 0; i < 7; ++i) {
        const auto& grant = rt.slot[i].grant;
        Victim v{grant.object_id, grant.generation, grant.owner_epoch};
        if (seat(i, v)) cast.victims[i] = v;
    }
    return true;
}

// Only the native internal Force Push state admitted for this creator. This is the result of OnApplyForcePush ->
// OnApplySetState after link immunity. A second live internal state, a malformed list, or an ambiguous creator fails
// the bracket.
inline bool state(uintptr_t c, uint64_t& id, uint32_t& spell) {
    id = 0;
    spell = ~0u;
    __try {
        const int count = get<int>(c, 0x14c);
        const auto list = get<uintptr_t>(c, 0x148);
        if (count < 0 || count > 4096 || (count && !list)) return false;
        for (int j = 0; j < count; ++j) {
            const auto e = get<uintptr_t>(list, unsigned(j) * 4);
            if (!e || get<uint16_t>(e, 8) != 9) continue;
            const auto n = get<int>(e, 0x30);
            const auto args = get<uintptr_t>(e, 0x34);
            if (n < 1 || n > 4096 || !args) return false;
            if (get<int>(args, 0) != 9) continue;
            if (id || get<uint32_t>(e, 0x18) != cast.player) return false;
            id = get<uint64_t>(e, 0);
            spell = get<uint32_t>(e, 0x1c);
            if (!id || (spell != 320 && spell != 25 && spell != ~0u)) return false;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// A no-room result can still enter the state handler. Require native planar travel from its four-coordinate waypoint
// buffer before treating the launch as applied.
inline bool travel(uintptr_t c) {
    __try {
        const auto path = get<uintptr_t>(c, 0x380);
        if (!path || get<int>(path, 0x8c) != 4) return false;
        const auto points = get<const float*>(path, 0x90);
        if (!points) return false;
        const float dx = points[2] - points[0], dy = points[3] - points[1];
        return std::isfinite(dx) && std::isfinite(dy) && (dx != 0.f || dy != 0.f);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline unsigned poweredCue(unsigned i) {
    return kja_calo_host::jetPoweredCue(i, kja_enemy::runtime.slot[i].grant);
}
inline bool target(const char* name, uint32_t& id) {
    const size_t n = std::strlen(cast.token);
    if (!n || std::strncmp(name, cast.token, n)) return false;
    const char* digits = name + n;
    const size_t len = std::strlen(digits);
    if (!len || len > 8) return false;
    id = 0;
    for (size_t j = 0; j < len; ++j) {
        const char c = digits[j];
        if (c >= '0' && c <= '9')
            id = id * 16 + c - '0';
        else if (c >= 'a' && c <= 'f')
            id = id * 16 + c - 'a' + 10;
        else if (c >= 'A' && c <= 'F')
            id = id * 16 + c - 'A' + 10;
        else
            return false;
    }
    return id != 0;
}
inline unsigned lookup(const char* name) {
    if (!std::strcmp(name, "KJFD_ARM")) return arm();
    if (!std::strncmp(name, "KJFD_T", 6) && name[6] >= '0' && name[6] <= '9' && !name[7])
        return cast.seq && cast.seq == kja_heal01::fdInvoking ? part(name[6] - '0') : 0;
    if (name[5] != 'B' && name[5] != 'E') return 0;
    uint32_t id = 0;
    if (!current() || !target(name + 6, id) || !executing(cast.player)) return 0;
    for (unsigned i = 0; i < 7; ++i) {
        auto& v = cast.victims[i];
        if (v.id != id || !seat(i, v)) continue;
        const auto& z = seen[i];
        if (!z.seeded || z.id != id || z.gen != v.gen || z.owner != v.owner || z.epoch != cast.epoch ||
            z.area != cast.area || !z.sampled)
            return 0;
        const uintptr_t c = kja_enemy_native::creature(id);
        uint64_t effect = 0;
        uint32_t row = ~0u;
        const auto cue = poweredCue(i);
        if (name[5] == 'B') {
            if (v.attempted) return 0;
            v.attempted = true;
            v.prior = z.sampled;
            v.cue = cue;
            Applied existing{};
            v.observing = cue && applied(c, existing) && state(c, v.beforeState, row);
            v.beforeLaunch = existing.id;
            return v.observing;
        }
        if (!v.observing) return 0;
        v.observing = false;
        Applied launch{};
        const char* result = "applied";
        if (!cue || cue != v.cue || v.prior != z.sampled)
            result = "flight_changed";
        else if (!applied(c, launch) || !launch.valid || launch.id == v.beforeLaunch || launch.caster != cast.player)
            result = "no_fresh_native_push";
        else if (!state(c, effect, row) || !effect || effect == v.beforeState || row != launch.spell)
            result = "no_matching_new_push_state";
        else if (!travel(c))
            result = "blocked_path";
        else {
            v.contact = kja::now();
            v.effect = launch.id;
            v.rawRow = launch.spell;
        }
        if (logger)
            logger(
                "FD320_NATIVE cast=%u host=%u area=%08x actor=%08x target=%08x gen=%u owner=%u cue=%u saved=0 type=%u effect=%llu raw_row=%u state_effect=%llu result=%s",
                cast.serial, cast.epoch, cast.area, cast.player, id, v.gen, v.owner, cue, launch.valid ? 60u : 0u,
                launch.id, launch.spell, effect, result);
        return v.contact != 0;
    }
    return 0;
}

inline void publish(kja_jetfall::HitChannel& channel, unsigned i, bool ok, bool same, uint64_t prior,
                    uint64_t sampled) {
    auto& v = cast.victims[i];
    if (!v.contact) return;
    const uint64_t contact = v.contact;
    v.contact = 0; // The first subsequent observation consumes even a refused receipt.
    const uint64_t freq = kja_npc::frequency();
    if (!ok || !same || !freq || !prior || prior != v.prior || contact <= prior || contact > sampled ||
        sampled - prior > freq / 4 || !current() || !seat(i, v) || poweredCue(i) != v.cue ||
        !kja_enemy_native::is_enemy(v.id, cast.player) || kja_companion_native::member(v.id))
        return;
    kja_enemy_native::Facts src{}, dst{};
    if (!kja_enemy_native::facts(cast.player, src, false) || !kja_enemy_native::facts(v.id, dst, false) || !src.valid ||
        !dst.valid || src.hp <= 0 || dst.hp <= 0 || src.area != cast.area || dst.area != cast.area)
        return;
    const bool sent =
        jetstate241::publishForce(channel, jetstate241::Hit::Destruction, jetstate241::Resolution::applied, cast.epoch,
                                  cast.area, v.id, v.gen, prior);
    if (logger)
        logger(
            "FD320_PUBLISH cast=%u host=%u area=%08x target=%08x gen=%u owner=%u cue=%u effect=%llu contact=%llu prior=%llu sampled=%llu sent=%d",
            cast.serial, cast.epoch, cast.area, v.id, v.gen, v.owner, v.cue, v.effect, contact, prior, sampled,
            int(sent));
}
} // namespace destructair
