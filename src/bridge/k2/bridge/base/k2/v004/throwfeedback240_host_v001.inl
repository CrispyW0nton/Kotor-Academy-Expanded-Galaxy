// Included inside the paid host throw owner. No wire state or peer presentation.
namespace throw_cue {
struct Creature {
    uintptr_t object, stats;
};

Creature identity(uintptr_t object) {
    return {object, object ? field<uintptr_t>(object, 0x1198) : 0};
}

bool same(Creature expected, Creature current) {
    return expected.object && expected.stats && expected.object == current.object && expected.stats == current.stats;
}

uintptr_t right_item(uintptr_t pc) {
    const auto inv = field<uintptr_t>(pc, 0x1150);
    return inv ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, unsigned)>(0x6d0620)(inv, 0x10) : 0;
}

struct Cast {
    uint64_t host;
    uint32_t token, actor, area, item, epoch, session;
    uintptr_t server, native_area, native_item;
    Creature caster, targets[max_targets];
};
Cast cast{};

void remember(uintptr_t srv, uintptr_t pc) {
    cast = {};
    __try {
        Cast next{grant.host, grant.token, grant.player,    grant.area,     grant.item,   epoch,
                  session,    srv,         native_area(pc), right_item(pc), identity(pc), {}};
        if (!next.native_area || !next.native_item ||
            (field<uint32_t>(next.native_item, 0x14) & 0x7fffffffu) != (next.item & 0x7fffffffu))
            return;
        for (unsigned i = 0; !grant.rank && i < grant.count && i < max_targets; ++i)
            next.targets[i] = identity(kja_cb_native::creature(srv, grant.targets[i].id));
        cast = next;
    } __except (EXCEPTION_EXECUTE_HANDLER) {} // Optional observation cannot refuse the paid cast.
}

struct Sample {
    Target target;
    Creature recipient;
    uint64_t contact_qpc;
    kja_vec3 point;
    uint32_t body_generation, opponent;
    int before;
};

bool current_cast() {
    // ApplyEffect can retire a token synchronously. Allow its confirmed result in the same native world, up to the next
    // paid token.
    return cast.token && cast.token == lease.next && cast.host == grant.host && cast.actor == grant.player &&
           cast.area == grant.area && cast.item == grant.item && cast.epoch == epoch &&
           cast.epoch == combat_stream.state.host_epoch && cast.session == session &&
           cast.session == combat_stream.cursor.session && cast.server == kja_cb_native::server() &&
           combat_stream.current_identity();
}

bool same_caster(uintptr_t pc) {
    return same(cast.caster, identity(pc)) && native_area(pc) == cast.native_area && right_item(pc) == cast.native_item;
}

Sample before_apply(uintptr_t pc, uintptr_t vc, uintptr_t item, Target target, const Contact& contact,
                    const PhysicalBody* body) {
    __try {
        if (cast.token != grant.token || lease.token != grant.token || !current_cast() || cast.native_item != item ||
            !same_caster(pc) || kja_cb_native::creature(cast.server, target.id) != vc || target.id == cast.actor ||
            field<uint32_t>(vc, 4) != target.id || field<uint32_t>(vc, 0x90) != cast.area)
            return {};
        const auto recipient = identity(vc);
        if (body) {
            if (!contact_cursor.paid || !same({body->creature, body->stats}, recipient)) return {};
        } else {
            bool matched = false;
            for (unsigned i = 0; i < grant.count && i < max_targets; ++i) {
                const auto bound = grant.targets[i];
                if (bound.id == target.id && bound.generation == target.generation &&
                    (lease.hits & kja_throwfix06::contact_bit(i))) {
                    matched = same(cast.targets[i], recipient);
                    break;
                }
            }
            if (!matched || !target.generation || combat_generation(target.id) != target.generation) return {};
        }
        return {target,
                recipient,
                contact.qpc,
                vector(contact.point),
                body ? body->body_generation : 0,
                body ? body->opponent : invalid,
                kja_cb_native::hp(vc)};
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return {};
    }
}

struct Result {
    uint32_t token, damager;
    int after;
};

Result after_apply(uint32_t token, const Sample& sample) {
    if (sample.before <= 0 || cast.token != token) return {};
    __try {
        if (!current_cast() || !same_caster(kja_cb_native::creature(cast.server, cast.actor))) return {};
        const auto vc = kja_cb_native::creature(cast.server, sample.target.id);
        if (!same(sample.recipient, identity(vc)) || field<uint32_t>(vc, 4) != sample.target.id ||
            field<uint32_t>(vc, 0x90) != cast.area)
            return {};
        const int after = kja_cb_native::hp(vc);
        const auto damager = field<uint32_t>(vc, 0x184);
        if (after >= sample.before || damager != cast.actor) return {};
        return {token, damager, after};
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return {};
    }
}

void present(const Sample& sample, const Result& result) {
    if (!result.token || cast.token != result.token || GetCurrentThreadId() != kja_fb::runtime.game_thread) return;
    __try {
        if (!current_cast()) return;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    const auto scope = cast;
    if (result.after > 0 && sample.target.generation)
        jetstateSaberWound(scope.actor, sample.target.id, scope.area, sample.contact_qpc);
    // The retail saber body hit, two spark bursts, the melee hit burst with burn and slash, a camera kick and the blade
    // flash.
    constexpr char clash[] = "cb_ls_hitsoft1";
    int sound = -1, fx = -1;
    __try {
        sound = int(kja_fb::play3d(clash, sample.point));
        kja_fb::play3d(result.after <= 0 ? "cb_ls_clash2" : "cb_ls_hithard1", sample.point);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    __try {
        auto low = sample.point;
        low.z -= .12f;
        kja_fb::runtime.slice_body(low, scope.actor, sample.target.id, scope.area);
        static uint32_t serial = 0x50000001u;
        ++serial;
        if (serial >= 0x5ffffff0u) serial = 0x50000001u;
        if (combat_stream.saber_feedback)
            combat_stream.saber_feedback(scope.session, serial, sample.point, 1u, sample.before - result.after,
                                         result.after <= 0, scope.actor, 0u, sample.target.id);
        if (combat_stream.throw_impact355)
            combat_stream.throw_impact355(sample.target.id, sample.point, serial, result.after <= 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    __try {
        fx = kja_fb::runtime.slice_body(sample.point, scope.actor, sample.target.id, scope.area);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    log("THROWFEEDBACK240 confirmed host=%016llx epoch=%u session=%u token=%u actor=%08x item=%08x area=%08x target=%08x gen=%u body_gen=%u opponent=%08x route=%s contact_qpc=%llu point=%.3f,%.3f,%.3f hp_before=%d hp_after=%d damager=%08x credited_lethal=%d sound=%s sound_ok=%d fx=%u fx_ok=%d",
        static_cast<unsigned long long>(scope.host), scope.epoch, scope.session, result.token, scope.actor, scope.item,
        scope.area, sample.target.id, sample.target.generation, sample.body_generation, sample.opponent,
        sample.body_generation ? "held" : "aimed", static_cast<unsigned long long>(sample.contact_qpc), sample.point.x,
        sample.point.y, sample.point.z, sample.before, result.after, result.damager, int(result.after <= 0), clash,
        sound, kja_fb::VFX_SPARKS_SABER, fx);
}
}
