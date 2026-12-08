#include "slam270a_scene_policy_v001.h"

// Included by FORCEFIX01 inside kja_forcepwr13::offence01.
namespace held_slam {
using namespace slamheld242;

struct Control {
    Cast cast;
    uint32_t id = 0, caster = 0, target = 0, row = 0, area = 0, epoch = 0;
    uint32_t generation = 0, owner = 0, session = 0, request = 0;
    uint64_t begin = 0, granted = 0, release = 0, contact = 0;
    bool peer_started = false, impact_pending = false, transform_only = false;
    uintptr_t marker_actor = 0;
    uint64_t marker_effect = 0;
    uint32_t marker_generation = 0;
};
inline Control control;
inline bool cancel_pending = false;

// Sample the native list only around this cast's synchronous landing. An ambiguous or unreadable sample cannot
// authorize a new scene exemption.
struct SceneContact {
    kja_slam270a::Contact contact;
    unsigned row = 0;
};
inline SceneContact scene_contacts[KJA_NPC_SLOTS]{};

inline kja_slam270a::Sample scene_knock(uintptr_t actor, uint32_t caster) {
    if (!actor) return {};
    __try {
        const auto count = *reinterpret_cast<const int*>(actor + 0x14c);
        const auto list = *reinterpret_cast<const uintptr_t* const*>(actor + 0x148);
        if (count < 0 || count > 4096 || (count && !list)) return {};
        uint64_t effect = 0;
        for (int i = 0; i < count; ++i) {
            const auto e = list[i];
            if (!e || *reinterpret_cast<const uint16_t*>(e + 8) != 0x14 ||
                *reinterpret_cast<const uint32_t*>(e + 0x18) != caster ||
                *reinterpret_cast<const uint32_t*>(e + 0x1c) != ~0u)
                continue;
            const auto id = *reinterpret_cast<const uint64_t*>(e);
            if (!id || (effect && effect != id)) return {};
            effect = id;
        }
        return {effect, true};
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return {};
    }
}
#include "slam270b_held_v001.inl"

inline bool post(const kjfp::State& wire, unsigned phase) {
    auto& channel = kjfp::channel();
    if (!channel.lock()) return false;
    auto& current = *channel.p;
    const auto& c = control;
    const bool matched = kjfp::fresh(current) && current.pid == wire.pid && current.player == c.caster &&
                         current.area == c.area && current.cast == c.id && current.castrow == c.row;
    if (matched) {
        kjfp::post(current, c.caster, c.target, kjfp::slam, marker(c.id, c.row), phase);
        if (phase == Start) {
            control.request = current.tail;
            forcevisible139::issue_locked(current, c.generation, c.epoch);
            if (!c.transform_only && kja_enemy::runtime.slam270b_enabled) {
                if (auto* view = forcevisible139::view(false)) {
                    auto& slot = view->slots[c.request % 8];
                    const auto& start = current.events[(current.tail - 1) % 64];
                    if (forcevisible139::matches(slot.permit, current, start))
                        slot.sample.stage = kja_slam270b_wire::probeEnabled;
                }
            }
        }
    }
    channel.unlock();
    return matched;
}

inline void interrupt(const char* reason) {
    finish_visual();
    if (control.cast.step == Cast::Idle) return;
    if (logger)
        logger("SLAMHELD242 cancel cast=%u row=%u caster=%08x target=%08x reason=%s", control.id, control.row,
               control.caster, control.target, reason);
    control.cast.interrupt();
    kja_slamheld_vm::arm_cast = 0;
    cancel_pending = control.request != 0;
}

inline void reset(const char* reason) {
    interrupt(reason);
    control = {};
    kja_slam270b::lease = {};
    cancel_pending = false;
    kja_slamheld_vm::arm_cast = 0;
}

inline void input(uint32_t cast, unsigned spell, uint32_t target, const kja_cb_k2& cb, bool ready, bool physical,
                  bool routed, const char* stop) {
    auto& c = control;
    if (cast) {
        reset("cast_replaced");
        if (ready && physical && routed && slamheld242::row(spell) && target && target != KJA_ITEM_NONE &&
            cb.player_id && cb.area_id && cb.host_epoch) {
            c.cast.accepted();
            c.id = cast;
            c.row = spell;
            c.target = target;
            c.caster = cb.player_id;
            c.area = cb.area_id;
            c.epoch = cb.host_epoch;
            c.begin = GetTickCount64();
            kja_slamheld_vm::arm_cast = cast;
            if (logger)
                logger("SLAMHELD242 accepted cast=%u row=%u caster=%08x target=%08x area=%08x host=%u", c.id, c.row,
                       c.caster, c.target, c.area, c.epoch);
        }
    }
    if (!ready || cb.player_hp <= 0 || c.area != cb.area_id || c.epoch != cb.host_epoch) finish_visual();
    if (c.cast.step == Cast::Idle || c.cast.step == Cast::Settled) return;
    if (!ready || c.area != cb.area_id || c.caster != cb.player_id || c.epoch != cb.host_epoch || cb.player_hp <= 0) {
        interrupt(!ready ? stop : "caster_or_context_changed");
    } else if (!physical) {
        c.cast.up();
    } else if (!routed && !c.cast.released) {
        interrupt("input_routing_lost");
    }
}

inline int seat(const kja_cb_k2& cb, uintptr_t server, bool check_immunity) {
    const auto& c = control;
    const auto& rt = kja_enemy::runtime;
    if (!rt.live() || !rt.peer_fresh || rt.out.host_epoch != c.epoch || rt.player != c.caster || rt.area != c.area ||
        !rt.peer.producer_session || !live_actor(server, c.target))
        return -1;
    const int i = rt.owner.find_owning(c.target);
    if (i < 0 || i >= int(KJA_NPC_SLOTS)) return -1;
    const auto& r = rt.slot[i];
    const auto& g = r.grant;
    if (!r.active_echo || !kja_npc::echoes(r.status, g) || g.state != KJA_NPC_OWNED || g.object_id != c.target ||
        !g.generation || !g.owner_epoch || g.hp <= 0 || kja_companion::ally(g) ||
        (c.request &&
         (g.generation != c.generation || g.owner_epoch != c.owner || rt.peer.producer_session != c.session ||
          kja_enemy_native::creature(c.target) != c.marker_actor)))
        return -1;
    kja_enemy_native::Facts facts{};
    if (!kja_enemy_native::facts(c.target, facts, false) || !facts.valid || facts.area != c.area ||
        facts.scripted_queue || facts.dialog_owner != kja_enemy::DIALOG_NONE)
        return -1;
    bool found = false;
    for (unsigned j = 0; j < cb.entity_count && j < KJA_CB_ENTITIES; ++j) {
        const auto& actor = cb.entities[j];
        if (actor.object_id == c.target && actor.generation == g.generation && kja_cb::valid(actor)) {
            found = true;
            break;
        }
    }
    if (!found || (check_immunity && !kja_slamheld_vm::eligible(c.caster, c.target))) return -1;
    return i;
}

inline void start(const kjfp::State& wire, const kja_cb_k2& cb, uintptr_t server) {
    auto& c = control;
    // The one-second marker can arrive while the proxy seat is handing off. Capture the paid verdict independently of
    // peer readiness.
    const auto generation = forcevisible139::dispatch_target.generation;
    if (!forcevisible139::target_matches(wire, c.epoch, c.target, generation)) return;
    bool same_dispatch = false;
    for (unsigned j = 0; j < cb.entity_count && j < KJA_CB_ENTITIES; ++j) {
        const auto& a = cb.entities[j];
        if (a.object_id == c.target && a.generation == generation && kja_cb::valid(a)) {
            same_dispatch = true;
            break;
        }
    }
    if (!same_dispatch || !live_actor(server, c.target)) return;
    const auto actor = kja_enemy_native::creature(c.target);
    if (!actor) return;
    if (c.marker_actor && (c.marker_actor != actor || c.marker_generation != generation)) {
        interrupt("native_marker_actor_changed");
        return;
    }
    if (!c.marker_effect) {
        Marker observed[16]{};
        const unsigned count = markers(actor, c.caster, c.row, observed);
        for (unsigned j = 0; j < count; ++j) {
            const auto& m = observed[j];
            if (m.kind != kjfp::slam || m.value != marker(c.id, c.row) || seen_effect(m.effect)) continue;
            c.marker_effect = m.effect;
            c.marker_actor = actor;
            c.marker_generation = generation;
            if (logger)
                logger("DROIDSLAM50 marker cast=%u target=%08x gen=%u uid=%016llx", c.id, c.target, generation,
                       static_cast<unsigned long long>(m.effect));
            break;
        }
    }
    if (!c.marker_effect) return;
    const int i = seat(cb, server, true);
    if (i < 0) return;
    const auto& rt = kja_enemy::runtime;
    const auto& r = rt.slot[i];
    const auto& g = r.grant;
    if (g.generation != generation || kja_enemy_native::creature(c.target) != actor) return;
    c.generation = g.generation;
    c.owner = g.owner_epoch;
    c.session = rt.peer.producer_session;
    c.transform_only = r.transform_only;
    if (!post(wire, Start)) return;
    seen[seen_next++ % 256] = c.marker_effect;
    ++sent;
    c.cast.start();
    c.granted = GetTickCount64();
    kja_slamheld_vm::arm_cast = 0;
    if (logger)
        logger(
            "SLAMHELD242 native_admitted cast=%u serial=%u row=%u caster=%08x target=%08x gen=%u owner=%u host=%u ticket=%u transform_only=%d",
            c.id, c.request, c.row, c.caster, c.target, c.generation, c.owner, c.epoch, ticket(c.id),
            int(c.transform_only));
}

inline bool receive(const kjfp::Event& event) {
    auto& c = control;
    if (event.kind != kjfp::slam || event.phase < Start || event.phase > GetUpPose) return false;
    if (event.cast != c.id || event.target != c.target || event.actor != c.caster || event.area != c.area ||
        event.tier != marker(c.id, c.row) || !c.request || int32_t(event.serial - c.request) <= 0)
        return true;
    if (event.phase == Cancel) finish_visual();
    if (event.phase == LiftPose && !c.peer_started) {
        c.peer_started = true;
        if (c.transform_only && logger)
            logger("DROIDSLAM50 peer_ack cast=%u target=%08x gen=%u owner=%u", c.id, c.target, c.generation, c.owner);
    }
    if (c.peer_started && !c.transform_only) visual_cue(event);
    if (event.phase == Floor && c.peer_started && c.cast.floor()) c.contact = GetTickCount64();
    if (event.phase >= LiftPose && c.peer_started && logger)
        logger("SLAMHELD242 victim_pose cast=%u target=%08x gen=%u owner=%u phase=%u", c.id, c.target, c.generation,
               c.owner, unsigned(event.phase));
    return true;
}

inline bool contact_matches(const kjfp::State& wire, const kja_vec3& p) {
    const auto& c = control;
    auto& channel = kjfp::channel();
    if (!channel.lock()) return false;
    const auto* view = forcevisible139::view(false);
    const auto& current = *channel.p;
    bool ok = false;
    if (view && kjfp::fresh(current) && current.pid == wire.pid && current.cast == c.id && current.area == c.area &&
        current.player == c.caster) {
        const auto& slot = view->slots[c.request % 8];
        const auto& a = slot.permit;
        const auto& s = slot.sample;
        const float x = s.a.x - p.x, y = s.a.y - p.y;
        ok = a.pid == wire.pid && a.serial == c.request && a.cast == c.id && a.area == c.area && a.actor == c.caster &&
             a.target == c.target && a.epoch == c.epoch && a.generation == c.generation &&
             a.payload == marker(c.id, c.row) && s.stage == FloorSample && GetTickCount() - s.stamp <= 400u &&
             forcevisible139::point_ok(s.a) && x * x + y * y <= .01f;
    }
    channel.unlock();
    return ok;
}

inline bool floor_committed(const kjfp::State& wire, int i) {
    const auto& r = kja_enemy::runtime.slot[i];
    const auto& p = r.status.feet;
    kja_enemy_native::Facts f{};
    if (!(r.status.flags & KJA_NPC_S_GROUND) || !r.have_transform || !kja_cb::finite(p) ||
        !kja_enemy_native::facts(control.target, f, false) || !f.valid || f.area != control.area || f.hp <= 0 ||
        !kja_cb::finite(f.feet))
        return false;
    const auto close = [&](const kja_vec3& v) {
        const float x = p.x - v.x, y = p.y - v.y, z = p.z - v.z;
        return x * x + y * y + z * z <= .01f;
    };
    return close(r.feet) && close(f.feet) && contact_matches(wire, p);
}

inline void frame(const kjfp::State& wire, const kja_cb_k2& cb, uintptr_t server, uint64_t now) {
    auto& c = control;
    if (!c.id) return;
    if (wire.cast != c.id || wire.castrow != c.row || wire.area != c.area || wire.player != c.caster) {
        if (c.cast.step != Cast::AwaitMarker || now - c.begin > 2400) reset("cast_or_wire_changed");
        return;
    }
    if (cancel_pending) {
        if (post(wire, Cancel)) cancel_pending = false;
        return;
    }
    if (c.cast.step == Cast::AwaitMarker) {
        if (now - c.begin > 2400)
            interrupt(c.marker_effect ? "native_marker_no_current_seat" : "no_native_marker");
        else
            start(wire, cb, server);
    }
    if (c.cast.step == Cast::Settled) {
        if (kja_slam270b::lease.active(visual_key()) && seat(cb, server, false) < 0) finish_visual();
        if (c.impact_pending && post(wire, Impact)) c.impact_pending = false;
        return;
    }
    if (c.cast.step < Cast::Held) return;
    const int i = seat(cb, server, true);
    if (i < 0) {
        interrupt("victim_lease_immunity_or_life");
        return;
    }
    visual_clearance(wire);
    if (!c.peer_started) {
        if (now - c.granted > 500) interrupt("peer_start_unacknowledged");
        return;
    }
    if (c.cast.step == Cast::Held && c.cast.released && post(wire, Release)) {
        c.cast.drop();
        c.release = now;
        if (logger) logger("SLAMHELD242 f_up cast=%u target=%08x gen=%u", c.id, c.target, c.generation);
    }
    if (c.cast.step == Cast::Released && now - c.release > 950) interrupt("no_floor_contact");
    if (c.cast.step != Cast::Contact) return;
    if (now - c.contact > 350) {
        interrupt("no_committed_floor");
        return;
    }
    if (!floor_committed(wire, i) || !c.cast.settle()) return;
    if (!c.transform_only) kja_slam270b::lease.floor(visual_key(), GetTickCount64());

    // Consume before RunScript. Preserve the existing Force impact and damage attribution observer, including its
    // native settling window for scene safety.
    settling = {c.target, c.generation, c.row, kjfp::slam, marker(c.id, c.row), c.id, now};
    const auto actor = kja_enemy_native::creature(c.target);
    hp_before = kja_cb_native::hp(actor);
    const kja_slam270a::Victim victim{actor, c.target, c.generation, c.owner, c.caster, c.area, c.epoch};
    const unsigned row = c.row;
    const auto before = scene_knock(actor, c.caster);
    c.impact_pending = kja_slamheld_vm::native_land(c.caster, c.target, 1u + (c.row == 311), ticket(c.id));
    bool new_knock = false;
    if (c.impact_pending && before.readable && kja_enemy_native::creature(victim.target) == actor) {
        auto& receipt = scene_contacts[i];
        new_knock = receipt.contact.observe(victim, before, scene_knock(actor, victim.caster), true);
        if (new_knock) {
            receipt.row = row;
            if (c.transform_only && kja_cb_native::hp(actor) > 0)
                kja_enemy::runtime.droidslam50_impact(i, victim, c.id);
        }
    }
    if (c.transform_only && logger)
        logger("DROIDSLAM50 native_land cast=%u target=%08x gen=%u vm_done=%d knock=%d", c.id, c.target, c.generation,
               int(c.impact_pending), int(new_knock));
    if (logger)
        logger("SLAMHELD242 floor_settle cast=%u serial=%u row=%u caster=%08x target=%08x gen=%u owner=%u committed=%d",
               c.id, c.request, c.row, c.caster, c.target, c.generation, c.owner, int(c.impact_pending));
    if (!c.impact_pending) {
        settling = {};
        interrupt("native_settlement_refused");
    } else if (post(wire, Impact))
        c.impact_pending = false;
}
}
