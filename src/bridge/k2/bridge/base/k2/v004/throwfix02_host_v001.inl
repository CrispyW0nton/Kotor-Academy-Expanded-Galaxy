// Included by the K2 root after the wheel, mesh receipt and native damage owners.
#include "throwfix02_wire_v001.h"
#include "throwhit188_policy_v001.h"
#include "sabercontact147_wire_v001.h"
#include "throwdamage159_policy_v001.h"

namespace {
namespace sabervfx03c {
bool throw_contact_display(uint64_t, uint32_t, uint32_t, uint32_t, uint32_t, unsigned, kja_vec3&, kja_vec3&, kja_vec3&,
                           uint64_t&, uint32_t&);
}
}

#include "kja_jetfall_ack_v001.h"
namespace kja_throwfix02_host {
kja_jetfall::HitChannel jetFallHits;

void jetstateSaberWound(uint32_t actor, uint32_t victim, uint32_t area, uint64_t contact) {
    const auto& state = combat_stream.state;
    if (!contact || actor != state.player_id || area != state.area_id || !(state.flags & KJA_CB_ENABLED) ||
        state.combat_mode != KJA_COMBAT_ACTION || GetCurrentThreadId() != game_thread)
        return;
    for (unsigned i = 0; i < state.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& target = state.entities[i];
        if (target.object_id != victim || !(target.flags & KJA_CB_ALIVE) || !target.generation) continue;
        if (jetFallHits.accept(state.host_epoch, victim, target.generation, area, contact))
            log("JETSTATE241 saber host=%u area=%08x target=%08x gen=%u contact=%llu", state.host_epoch, area, victim,
                target.generation, static_cast<unsigned long long>(contact));
        return;
    }
}
using namespace kja_throwfix02;
using kja_cb_native::field;

Link link;
Lease lease;
Grant grant{};
Echo echo{};
uint32_t epoch = 0, session = 0;
bool live = false, faulted = false;
uint64_t started_qpc = 0;
uint32_t cut_sequence = sequence_first;
bool logged_held_launch = false, logged_held_return = false;
uint64_t held_launch_ms = 0;

kja_vec3 vector(Point p) {
    return {p.x, p.y, p.z};
}

bool matching_echo(const Echo& value) {
    return value.host == grant.host && value.player == grant.player && value.area == grant.area &&
           value.item == grant.item;
}

bool current(Echo& out) {
    Echo sample{};
    if (!link.data || !read(link.data->echo, sample) || !matching_echo(sample) ||
        !fresh(sample.stamp, GetTickCount64()))
        return false;
    out = sample;
    return true;
}

void send() {
    grant.stamp = GetTickCount64();
    if (link.data) publish(link.data->grant, grant);
}

void summarize_contact(End reason);

void settle(End reason) {
    const auto token = grant.token;
    if (!lease.finish(token, reason)) return;
    if (grant.rank) summarize_contact(reason);
    log("THROWFIX02 settle token=%u reason=%s contacts=%llu payment=committed", token, name(reason),
        static_cast<unsigned long long>(lease.hits));
    grant.token = 0;
    grant.count = 0;
    started_qpc = 0;
    echo = {};
    grant.live_targets = 0;
    grant.rank = grant.held = grant.stop = 0;
    send();
}

void boundary(kja_handoff::Reason reason) {
    using R = kja_handoff::Reason;
    classic_impact::invalidate();
    rag01_visible::native_boundary(reason);
    switch (reason) {
        case R::save: settle(End::save); break;
        case R::load: settle(End::load); break;
        case R::area_exit: settle(End::module); break;
        case R::dialogue:
        case R::cutscene: settle(End::cutscene); break;
        case R::menu:
        case R::pause: settle(End::pause); break;
        default: break;
    }
}

bool protected_target(uintptr_t creature, uint32_t id) {
    if (rag01_visible::protected_basic(creature, id)) return true; // protected_actor calls this function
    char tag[32]{};
    kja_companion_native::tag(id, tag);
    if (!tag[0] || kja_e08b::equal(tag, "huyang") || kja_e08b::equal(tag, "kja_huyang")) return true;
    const auto& config = kja_e08b_native::cfg;
    for (unsigned i = 0; i < config.nboss; ++i) {
        if (kja_e08b::equal(config.bosses[i].module, output.module_name) && kja_e08b::equal(config.bosses[i].tag, tag))
            return true;
    }
    int min1 = 0;
    return !kja_echani_native::runtime.read_min1(id, min1) || min1 != 0;
}

bool in_scope(const kja_cb_entity& e, Target t) {
    return e.object_id == t.id && e.generation == t.generation && kja_cb::valid(e) && !(e.flags & kja_companion::Party);
}

bool active() {
    return lease.token != 0;
}
bool suitable(uint32_t player, uint32_t area) {
    Echo reply{};
    return live && !faulted && grant.player == player && grant.area == area && grant.item != KJA_ITEM_NONE &&
           current(reply) && (reply.ready || active());
}

#include "sabercontact147_host_v001.inl"
#include "throwfeedback240_host_v001.inl"

bool admit_rank(uintptr_t pc, const kja_force02::Entry& e, unsigned rank) {
    if (!suitable(kja_force02::player, kja_force02::area) || active() || !pc || e.cls < 0 || e.hp_cost || e.cost <= 0 ||
        kja_saberthrow::faulted)
        return false;

    __try {
        const auto& state = combat_stream.state;
        const auto srv = kja_cb_native::server();
        const auto stats = field<uintptr_t>(pc, 0x1198);
        if (!srv || !stats || field<uint32_t>(pc, 0x90) != grant.area || kja_cb_native::hp(pc) <= 0 ||
            field<int>(pc, 0x1068) || kja_throw::class_index(stats, e.spell) != e.cls)
            return false;
        const int fp_before = kja_enemy_native::fp_current_raw(stats);
        if (fp_before < e.cost) return false;

        Target path[kja_throwfix06::contacts]{};
        unsigned count = 0;
        const auto origin = field<kja_vec3>(pc, 0x94);
        auto anchor = origin;
        const float range = std::clamp(kja_throw::rt.range_m, 36.f, 42.f); // JETFLIGHT50 paid peer acquisition
        const float range2 = range * range;
        const auto distance2 = [](kja_vec3 a, kja_vec3 b) {
            const auto x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
            return x * x + y * y + z * z;
        };
        const unsigned limit = kja_force_tiers_native::throw_limit(e.spell);
        if (!limit) return false;
        if (!rank && e.target != invalid && e.target != kja_input02::none) {
            while (count < limit) {
                const kja_cb_entity* selected = nullptr;
                float best = range2;
                for (unsigned i = 0; i < state.entity_count && i < KJA_CB_ENTITIES; ++i) {
                    const auto& ent = state.entities[i];
                    if ((!count && ent.object_id != e.target) || !ent.generation ||
                        !in_scope(ent, {ent.object_id, ent.generation}) || ent.object_id == grant.player ||
                        !(distance2(origin, ent.feet) <= range2))
                        continue;
                    bool repeated = false;
                    for (unsigned k = 0; k < count; ++k) repeated |= path[k].id == ent.object_id;
                    if (repeated) continue;
                    const float d = distance2(anchor, ent.feet);
                    if (!(d <= best) || (d == best && selected && ent.object_id >= selected->object_id)) continue;
                    const auto vc = kja_cb_native::creature(srv, ent.object_id);
                    if (!vc || kja_cb_native::hp(vc) <= 0 || !kja_cb_native::is_enemy(srv, ent.object_id, grant.player))
                        continue;
                    uint32_t blocker = invalid;
                    bool waived = false;
                    if (!kja_los::probe(pc, grant.player, vc, ent.object_id, blocker, waived)) continue;
                    selected = &ent;
                    best = d;
                }
                if (!selected) break;
                path[count++] = {selected->object_id, selected->generation};
                anchor = selected->feet;
            }
            if (!count) return false;
        }
        // K2's learned-Force payment entry, with no cast action or impact script.
        using Spend = int(__thiscall*)(uintptr_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
        if (!reinterpret_cast<Spend>(0x5818a0)(pc, e.spell, unsigned(e.cls), 0, 0, 0)) return false;
        if (!lease.begin(true, true, count, rank != 0)) return false;
        grant.token = lease.token;
        started_qpc = kja_cb::now();
        echo = {};
        grant.expires = GetTickCount64() + flight_ms;
        grant.count = count;
        grant.live_targets = kja_throwfix06::contact_mask(count);
        grant.rank = rank;
        grant.held = rank ? 1u : 0u;
        grant.stop = 0;
        logged_held_launch = logged_held_return = false;
        held_launch_ms = 0;
        for (unsigned i = 0; i < count; ++i) grant.targets[i] = path[i];
        if (rank) reset_contact();
        throw_cue::remember(srv, pc);
        send();
        log("THROWFIX02 grant token=%u row=%u cost=%d fp_before=%d fp_after=%d targets=%u rank=%u", grant.token,
            e.spell, e.cost, fp_before, kja_enemy_native::fp_current_raw(stats), count, rank);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        settle(End::no_launch);
        return false;
    }
}

bool admit(uintptr_t pc, const kja_force02::Entry& e) {
    return admit_rank(pc, e, 0);
}

bool mesh_contact(const Contact& hit, kja_cb_event& event) {
    if (!hit.blade || !hit.qpc || !kja_cb::finite(vector(hit.point))) return false;
    kja_mesh_wire::Contact c{};
    c.session = session;
    c.epoch = event.host_epoch;
    c.sequence = event.sequence;
    c.target = event.target;
    c.generation = event.target_generation;
    c.attacker = event.attacker;
    c.kind = KJA_CB_SABER;
    c.shape = kja_mesh_wire::Blade;
    c.qpc = hit.qpc;
    const auto wire = [](Point p) { return kja_mesh_wire::V{p.x, p.y, p.z}; };
    c.a = wire(hit.old_root);
    c.b = wire(hit.old_tip);
    c.c = wire(hit.root);
    c.d = wire(hit.tip);
    kja_cb::DamageRequest request{};
    return kja_mesh_native::confirm_throw(session, combat_stream.state, event, request, c);
}

void log_held_damage(uint32_t token, uint32_t actor, uint32_t item, Target target, const PhysicalBody& body,
                     const char* result, int before, int after, int rolled, int amount) {
    log("THROWDAMAGE159 damage token=%u actor=%08x item=%08x target=%08x gen=%u body_gen=%u opponent=%08x result=%s route=verified_contact save=none raw_energy=%d applied_energy=%d hp_before=%d hp_after=%d",
        token, actor, item, target.id, target.generation, body.body_generation, body.opponent, result, rolled, amount,
        before, after);
}

void damage_admitted(Target target, const Contact& contact, const PhysicalBody* body, uint64_t admitted_qpc) {
    const char* stage = "scope";
    const uint32_t token = grant.token;
    __try {
        const auto srv = kja_cb_native::server();
        const auto pc = srv ? kja_cb_native::creature(srv, grant.player) : 0;
        const auto vc = srv ? kja_cb_native::creature(srv, target.id) : 0;
        const auto qpc = admitted_qpc ? admitted_qpc : kja_cb::now();
        const auto frequency = kja_cb::frequency();
        if (!pc || !vc || !contact.qpc || !frequency || contact.qpc > qpc || qpc - contact.qpc > frequency / 4 ||
            !kja_cb::finite(vector(contact.point)) || field<uint32_t>(pc, 0x90) != grant.area ||
            field<uint32_t>(vc, 0x90) != grant.area || kja_cb_native::hp(pc) <= 0 ||
            (!body && !kja_cb_native::is_enemy(srv, target.id, grant.player))) {
            if (body)
                log("THROWDAMAGE159 refused token=%u target=%08x reason=scope", token, target.id);
            else
                log("THROWHIT188 refused token=%u target=%08x gen=%u stage=scope hit_qpc=%llu host_qpc=%llu", token,
                    target.id, target.generation, static_cast<unsigned long long>(contact.qpc),
                    static_cast<unsigned long long>(qpc));
            return;
        }
        if (body) {
            const auto current_body = physical_body(srv, pc, vc, target.id);
            if (!same_body(*body, current_body) || current_body.admission == throwdamage159::Admission::none) {
                log("THROWDAMAGE159 refused token=%u target=%08x reason=identity_or_hostility", grant.token, target.id);
                return;
            }
        }
        stage = "protected";
        if (protected_target(vc, target.id) && !(kja_speeder40_state::id && target.id == kja_speeder40_state::id)) {
            if (body)
                log("THROWDAMAGE159 refused token=%u target=%08x reason=protected", token, target.id);
            else
                log("THROWHIT188 refused token=%u target=%08x gen=%u stage=protected", token, target.id,
                    target.generation);
            return;
        }
        const int before = kja_cb_native::hp(vc);
        if (before <= 0) {
            log("THROWHIT188 refused token=%u target=%08x gen=%u stage=target_dead", token, target.id,
                target.generation);
            return;
        }
        stage = "equipped_item";
        const auto stats = field<uintptr_t>(pc, 0x1198);
        const auto item = throw_cue::right_item(pc);
        if (!stats || !item || (field<uint32_t>(item, 0x14) & 0x7fffffffu) != (grant.item & 0x7fffffffu)) {
            if (body)
                log("THROWDAMAGE159 refused token=%u target=%08x reason=equipped_item", token, target.id);
            else
                log("THROWHIT188 refused token=%u target=%08x gen=%u stage=equipped_item", token, target.id,
                    target.generation);
            return;
        }
        // The outbound sweep already consumed the verified collision. Use the native energy payload and mitigation
        // without a second hit roll.
        kja_cb_event hit{};
        hit.kind = KJA_CB_SABER;
        hit.sequence = cut_sequence;
        cut_sequence = cut_sequence >= sequence_last ? sequence_first : cut_sequence + 2;
        hit.host_epoch = epoch;
        hit.attacker = grant.player;
        hit.target = target.id;
        hit.target_generation = target.generation;
        hit.weapon_class = KJA_W_SABER;
        hit.qpc = contact.qpc;
        hit.point = vector(contact.point);
        stage = "mesh_receipt";
        const bool measured = target.generation && mesh_contact(contact, hit);
        stage = "native_roll";

        const auto rule = field<uintptr_t>(0xa1b4d0, 0);
        if (!rule) return;
        const unsigned level = reinterpret_cast<uint8_t(__thiscall*)(uintptr_t, int)>(0x6a4e00)(stats, 0);
        const auto base = reinterpret_cast<kja_saberthrow::BaseItem>(0x6d6e30)(item);
        const kja_saberthrow::Dice dice{base ? field<uint8_t>(base, 0x1c) : 0u, base ? field<uint8_t>(base, 0x1d) : 0u};
        const auto roll = reinterpret_cast<kja_saberthrow::Roll>(0x6a2000);
        const auto pick = kja_saberthrow::choose(kja_saberthrow::mode, level, dice);
        const unsigned normal = uint16_t(roll(rule, kja_saberthrow::vanilla_count(level), 6));
        const unsigned weapon =
            pick == kja_saberthrow::Pick::native ? 0u : uint16_t(roll(rule, dice.count, dice.sides));
        const int rolled = int(kja_saberthrow::combine(pick, normal, weapon));
        int amount = rolled;
        stage = "native_mitigation";
        const auto vt = field<uintptr_t>(vc, 0);
        if (!vt) return;
        using Resist = int(__thiscall*)(uintptr_t, uintptr_t, int, unsigned, int, int, int);
        using Immune = int(__thiscall*)(uintptr_t, uintptr_t, int, unsigned, int, int);
        amount = reinterpret_cast<Resist>(field<uintptr_t>(vt, 0xa8))(vc, pc, amount, 0x1000, 0, 0, 1);
        amount = reinterpret_cast<Immune>(field<uintptr_t>(vt, 0xac))(vc, pc, amount, 0x1000, 0, 0);
        if (amount <= 0) {
            if (body)
                log_held_damage(token, grant.player, grant.item, target, *body, "mitigated", before,
                                kja_cb_native::hp(vc), rolled, amount);
            else
                log("THROWHIT188 native token=%u target=%08x gen=%u result=mitigated raw=%d energy=%d hp_before=%d hp_after=%d",
                    token, target.id, target.generation, rolled, amount, before, kja_cb_native::hp(vc));
            return;
        }
        kja_cb::DamageEffect data{};
        for (unsigned i = 0; i < 15; ++i) data.ints[i] = -1;
        data.ints[0xc] = data.ints[0xe] = amount;
        data.ints[0x10] = 0;
        data.ints[0x13] = data.ints[0x14] = 1;
        stage = "native_effect";
        if (const auto effect = kja_cb_native::effect(grant.player, data)) {
            const auto impact_token = grant.token, actor = grant.player, thrown_item = grant.item;
            const auto impact_area = grant.area;
            const auto cut_body51 = kill364::resolve(target.id);
            const auto cue = throw_cue::before_apply(pc, vc, item, target, contact, body);
            stage = "native_apply";
            kja_speeder40_state::allow(target.id, GetTickCount()); // A thrown saber hurts the speeder in flight
            kja_cb_native::apply(vc, effect);
            const auto confirmed = throw_cue::after_apply(impact_token, cue);
            stage = "native_readback";
            if (body) {
                const auto resolved = kja_cb_native::creature(srv, target.id);
                const bool same = resolved == vc && field<uint32_t>(resolved, 0x90) == grant.area &&
                                  field<uintptr_t>(resolved, 0x1198) == body->stats;
                const int after = same ? kja_cb_native::hp(resolved) : -32768;
                const bool lowered = same && after < before;
                log_held_damage(impact_token, actor, thrown_item, target, *body,
                                !same     ? "target_unavailable"
                                : lowered ? "hit"
                                          : "no_hp_change",
                                before, after, rolled, amount);
                if (grant.token != impact_token || !same) {
                    throw_cue::present(cue, confirmed);
                    return;
                }
                held_hit = lowered;
            }
            if (const auto afterTarget = kja_cb_native::creature(srv, target.id);
                afterTarget == vc && field<uint32_t>(vc, 0x90) == impact_area) {
                const int after = kja_cb_native::hp(afterTarget);
                if (!body)
                    log("THROWHIT188 native token=%u actor=%08x target=%08x gen=%u area=%08x item=%08x raw=%d energy=%d hp_before=%d hp_after=%d",
                        token, actor, target.id, target.generation, impact_area, thrown_item, rolled, amount, before,
                        after);
            }
            uint32_t damager = invalid;
            int hp_after51 = before;
            const int death51 = combat_stream.death_observation(target.id, impact_area, damager, &hp_after51);
            const bool landed51 = death51 >= 0 && hp_after51 < before && damager == actor &&
                                  combat_stream.current_identity() && kill364::current(cut_body51);
            const bool lethal = landed51 && death51 == 1;
            log("THROWFIX02 impact token=%u target=%08x generation=%u damage=%d lethal=%d measured=%d", grant.token,
                target.id, target.generation, amount, int(lethal), int(measured));
            if (lethal) {
                kja_mesh_contact::Surface flight52{};
                flight52.old_a = vector(contact.old_root);
                flight52.old_b = vector(contact.old_tip);
                flight52.blade_a = vector(contact.root);
                flight52.blade_b = vector(contact.tip);
                flight52.blade = contact.blade != 0;
                combat_stream.present_throw_contact(hit, "Live_JKA_throw", 0, false, &flight52);
            } else if (landed51 && measured)
                combat_stream.remember_assist51(hit, cut_body51, 0);
            else if (death51 == 1)
                combat_stream.trace51("throw", combat_stream.cut51(hit), "reject", "identity_or_attribution");
            throw_cue::present(cue, confirmed);
        } else if (body) {
            log_held_damage(token, grant.player, grant.item, target, *body, "no_effect", before, before, rolled,
                            amount);
        } else {
            log("THROWHIT188 refused token=%u target=%08x gen=%u stage=native_effect", token, target.id,
                target.generation);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        log("THROWHIT188 native_fault token=%u target=%08x gen=%u stage=%s", token, target.id, target.generation,
            stage);
        faulted = true;
        settle(End::peer_lost);
    }
}

void damage(Target target, const Contact& contact, const PhysicalBody* body) {
    damage_admitted(target, contact, body, 0);
}

#include "throwfix06_host_v001.inl"

void service_aimed(const Echo& receipt, const kja_cb_k2& state, bool retiring) {
    if (grant.rank || receipt.token != grant.token || !matching_echo(receipt) || !receipt.stamp ||
        receipt.stamp > GetTickCount64())
        return;
    for (unsigned i = 0; i < grant.count && active(); ++i) {
        const auto bit = kja_throwfix06::contact_bit(i);
        if (!(grant.live_targets & bit)) continue;
        const auto target = grant.targets[i];
        bool exists = false;
        for (unsigned j = 0; j < state.entity_count && j < KJA_CB_ENTITIES; ++j)
            exists |= in_scope(state.entities[j], target);
        if (!exists) {
            grant.live_targets &= ~bit;
            continue;
        }
        if (!(receipt.contacts & bit) || (lease.hits & bit)) continue;
        const auto hit = receipt.hits[i]; // Native damage can synchronously retire and clear the Echo.
        const auto now = kja_cb::now(), frequency = kja_cb::frequency();
        const bool valid = kja_throwhit188::valid_contact({true, true, kja_cb::finite(vector(hit.point))}, started_qpc,
                                                          hit.qpc, now, frequency);
        if (!valid) {
            // A published itinerary bit is immutable for this token. Retire an invalid contact without counting it as
            // one admitted by the native owner.
            grant.live_targets &= ~bit;
            log("THROWHIT188 refused token=%u target=%08x gen=%u stage=contact_clock started_qpc=%llu hit_qpc=%llu host_qpc=%llu",
                grant.token, target.id, target.generation, static_cast<unsigned long long>(started_qpc),
                static_cast<unsigned long long>(hit.qpc), static_cast<unsigned long long>(now));
            continue;
        }
        if (!lease.take(receipt.token, i)) continue;
        log("THROWHIT188 contact token=%u target=%08x gen=%u epoch=%u session=%u retirement=%d echo_ms=%llu host_ms=%llu hit_qpc=%llu host_qpc=%llu",
            grant.token, target.id, target.generation, epoch, session, int(retiring),
            static_cast<unsigned long long>(receipt.stamp), static_cast<unsigned long long>(GetTickCount64()),
            static_cast<unsigned long long>(hit.qpc), static_cast<unsigned long long>(now));
        damage_admitted(target, hit, nullptr, now);
    }
}

void frame(bool allowed, End stop, uint32_t player, uint32_t area, uint32_t item, bool native_scope) {
    live = allowed && !faulted;
    const auto& state = combat_stream.state;
    if (!live) {
        // A peer-only handback can consume an already published hit. The host still owns the same active world, item,
        // session and actor generations.
        if (native_scope && !faulted && stop == End::peer_lost && active() && !grant.rank && grant.player == player &&
            grant.area == area && grant.item == item && epoch == state.host_epoch &&
            session == combat_stream.cursor.session && GetTickCount64() < grant.expires) {
            Echo final{};
            if (link.data && read(link.data->echo, final)) {
                if (matching_echo(final)) service_aimed(final, state, true);
            } else if (matching_echo(echo)) {
                service_aimed(echo, state, true);
            }
        }
        settle(stop);
        return;
    }
    if (!link.open(true)) return;
    if (grant.token && (grant.player != player || grant.area != area || epoch != state.host_epoch ||
                        session != combat_stream.cursor.session))
        settle(End::module);
    if (grant.token && grant.item != item) settle(End::mode_switch);
    grant.host = link.data->host;
    contact_channel.open(grant.host, true);
    grant.player = player;
    grant.area = area;
    grant.item = item;
    if (grant.rank) grant.held = right_button.claimed ? 1u : 0u;
    epoch = state.host_epoch;
    session = combat_stream.cursor.session;

    if (active()) {
        const auto now = GetTickCount64();
        Echo sample{};
        const bool coherent = read(link.data->echo, sample);
        if (now >= grant.expires)
            settle(End::timeout);
        else if (coherent && !matching_echo(sample))
            settle(End::peer_lost);
        else {
            // A read contending with an in-progress write preserves the last coherent sample. A torn read cannot
            // overwrite contact evidence.
            if (coherent) echo = sample;
            if (!matching_echo(echo) || !fresh(echo.stamp, now)) {
                if (coherent || grant.expires - now <= flight_ms - peer_age_ms) {
                    if (matching_echo(echo)) service_aimed(echo, state, true);
                    settle(End::peer_lost);
                }
                send();
                return;
            }
            if (grant.rank && echo.token == grant.token) {
                const auto now = GetTickCount64();
                if (echo.outbound && !logged_held_launch) {
                    logged_held_launch = true;
                    held_launch_ms = now;
                    log("THROWFIX06 phase token=%u phase=launch rank=%u held=%u elapsed_ms=0 stop=0", grant.token,
                        grant.rank, grant.held);
                } else if (!echo.outbound && logged_held_launch && !logged_held_return) {
                    logged_held_return = true;
                    log("THROWFIX06 phase token=%u phase=return rank=%u held=%u elapsed_ms=%llu stop=%u", grant.token,
                        grant.rank, unsigned(right_button.claimed),
                        static_cast<unsigned long long>(now - held_launch_ms), grant.stop);
                }
                update_held(now);
                service_contact();
            }
            service_aimed(echo, state, false);
            if (active() && echo.token == grant.token && echo.terminal != End::none && echo.terminal <= End::no_launch)
                settle(grant.rank && held_hit && echo.terminal == End::miss ? End::hit : echo.terminal);
        }
    }
    send();
}
}
