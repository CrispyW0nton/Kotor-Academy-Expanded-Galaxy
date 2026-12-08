// Original KJA source. Mechanical separation policy for host-confirmed contacts. Included by ragdoll01_visible_v001.inl
// inside rag01_visible.
namespace droid_parts53 {
namespace dism = kja_dism4_native;
using Cause = dism::DroidCause53;
using Evidence = kja_mdrag13s1::DroidPartsHit53;

struct Candidate {
    const kja_dism4::Profile* profile = nullptr;
    V at{};
    int node = -1;
    double score = 0;
    unsigned weapon_mask = 0;
    std::vector<uintptr_t> hides;
};
struct Plane {
    V normal{}, axis{}, across{};
    double lo_a = 0, hi_a = 0, lo_b = 0, hi_b = 0;
    bool known = false;
};
inline Plane measured_plane(const kja_mesh_contact::Surface& hit, V contact) {
    Plane plane;
    kja_vec3 normal{};
    if (!kja_dismloc13p::blade_plane(hit, normal)) return plane;
    plane.normal = cv(normal);
    plane.axis = unit(cv(hit.blade_b) - cv(hit.blade_a));
    plane.across = unit(cross(plane.normal, plane.axis));
    if (length(plane.axis) < .9 || length(plane.across) < .9) return {};
    for (const auto p : {hit.old_a, hit.old_b, hit.blade_a, hit.blade_b}) {
        const auto local = cv(p) - contact;
        if (!kja_pose::finite(local) || length(local) > 6.) return {};
        const auto a = dot(local, plane.axis), b = dot(local, plane.across);
        plane.lo_a = std::min(plane.lo_a, a);
        plane.hi_a = std::max(plane.hi_a, a);
        plane.lo_b = std::min(plane.lo_b, b);
        plane.hi_b = std::max(plane.hi_b, b);
    }
    plane.known = true;
    return plane;
}
inline bool crosses(const Plane& plane, V contact, V joint, V parent, double radius) {
    const auto a = joint - contact, b = parent - contact;
    const double da = dot(a, plane.normal), db = dot(b, plane.normal);
    if (std::abs(da) > radius) return false;
    V at = a;
    if ((da < 0) != (db < 0)) at = a + (b - a) * (da / (da - db));
    const auto u = dot(at, plane.axis), v = dot(at, plane.across);
    return u >= plane.lo_a - radius && u <= plane.hi_a + radius && v >= plane.lo_b - radius && v <= plane.hi_b + radius;
}
inline bool cosmetic(const kja_dism4::Profile& p) {
    return (p.model == "c_mk1_drd" && (p.joint == "l_hindthigh" || p.joint == "r_hindthigh")) ||
           (p.model == "p_hk47" && p.limb == KJA_CUT_HEAD && p.integrated);
}
inline bool log_event() {
    static uint64_t window = 0;
    static unsigned count = 0;
    if (!dism::diag) return false;
    const auto now = GetTickCount64();
    if (now - window >= 1000) {
        window = now;
        count = 0;
    }
    if (count >= 48) return false;
    ++count;
    return true;
}
// One previous primary branch per authored model. Only committed death batches advance it.
inline std::map<std::string, std::string> previous;
inline size_t weighted(const std::vector<Candidate>& candidates, const std::string& exclude, uint32_t seed,
                       unsigned draw) {
    auto weight = [](const Candidate& c) { return c.profile->limb == KJA_CUT_HEAD ? 1u : 2u; };
    unsigned sum = 0;
    for (const auto& c : candidates)
        if (c.profile->joint != exclude) sum += weight(c);
    if (!sum) return 0;
    auto pick = kja_dismdroid::mix(seed, draw) % sum;
    for (size_t i = 0; i < candidates.size(); ++i)
        if (candidates[i].profile->joint != exclude) {
            const auto w = weight(candidates[i]);
            if (pick < w) return i;
            pick -= w;
        }
    return 0;
}
inline unsigned part_count(Cause cause, uint32_t weapon, int before, int damage, int max_hp, bool plane) {
    if (cause == Cause::saber) return plane ? dism::droidparts53_max_parts : 1u;
    unsigned count = cause == Cause::explosion ? 3u : 1u;
    if (cause == Cause::blaster && (weapon == KJA_W_HEAVY || weapon == KJA_W_REPEATER || weapon == KJA_W_SNIPER))
        count = 2;
    if (before > 0 && damage > before) {
        const int over = damage - before;
        if (over >= std::max(4, max_hp / 4)) ++count;
        if (over >= std::max(8, max_hp / 2)) ++count;
    }
    return std::min(count, dism::droidparts53_max_parts);
}
inline bool overlap(const Candidate& a, const Candidate& b, const std::vector<int>& parents) {
    if (kja_dismloc13p::ancestor(parents, a.node, b.node) || kja_dismloc13p::ancestor(parents, b.node, a.node))
        return true;
    return std::any_of(a.hides.begin(), a.hides.end(),
                       [&](uintptr_t v) { return std::find(b.hides.begin(), b.hides.end(), v) != b.hides.end(); });
}
inline bool commit(uint32_t session, const kja_cb_k2& host, kja_cut_event event, const Candidate& part, Cause cause,
                   V origin, V forward, const Plane& plane, bool alive, unsigned ordinal) {
    const V up{0, 0, 1};
    V away = part.at - origin;
    away.z = 0;
    away = length(away) > .05 ? unit(away) : forward;
    const auto seed = kja_dismdroid::mix(event.target, unsigned(part.node) + 1);
    auto jitter = [&](unsigned index) { return double(kja_dismdroid::mix(seed, index) & 0xffff) / 65535.; };
    const V tangent = unit(cross(up, away));
    V direction = away + tangent * ((jitter(1) - .5) * .85);
    V axis = tangent + up * (.25 + .55 * jitter(2));
    double speed = 0, lift = 0, spin = 0;
    switch (cause) {
        case Cause::saber:
            if (plane.known) {
                direction = plane.normal * (dot(plane.normal, away) < 0 ? -1. : 1.);
                axis = plane.axis;
            }
            speed = .45 + .35 * jitter(3);
            lift = .35 + .20 * jitter(4);
            spin = 1.2 + 1.8 * jitter(5);
            break;
        case Cause::blaster:
            direction = direction + forward * .8;
            speed = 2.4 + 1.6 * jitter(3);
            lift = 1.0 + 1.1 * jitter(4);
            spin = 7. + 7. * jitter(5);
            break;
        case Cause::explosion:
            speed = 3.1 + 1.8 * jitter(3);
            lift = 1.4 + 1.4 * jitter(4);
            spin = 10. + 7. * jitter(5);
            break;
        default:
            direction = direction + forward * .55;
            speed = 1.2 + 1.2 * jitter(3);
            lift = .30 + .55 * jitter(4);
            spin = 4. + 5. * jitter(5);
            break;
    }
    if (length(direction) < .05) direction = away;
    const auto at = wire(part.at), vel = wire(unit(direction) * speed + up * lift), spin_axis = wire(unit(axis));
    event.limb = part.profile->limb;
    if (plane.known) event.normal = wire(plane.normal);
    const dism::DroidBreak53 strike{part.profile,
                                    cause,
                                    {at.x, at.y, at.z},
                                    {vel.x, vel.y, vel.z},
                                    {spin_axis.x, spin_axis.y, spin_axis.z},
                                    float(spin),
                                    true,
                                    alive,
                                    part.weapon_mask,
                                    ordinal};
    kja_dism13m::reset_result();
    dism::accept_droid53(session, host, event, strike);
    const char* why = nullptr;
    return kja_dism13m::result(event.target, event.target_generation, why) == kja_dism13m::Outcome::Cut;
}
inline bool hit(uint32_t session, const kja_cb_k2& host, const kja_cb_event& hit, bool allow_break,
                const Evidence& evidence) {
    if (!dism::droidrag53_enabled || !session || hit.host_epoch != host.host_epoch || host.area_id != area ||
        !hit.target_generation || GetCurrentThreadId() != dism::runtime.backend.thread)
        return false;
    if (evidence.alive && (!allow_break || (!dism::droidparts53_live_cosmetic && !dism::droidparts53_live_weapon)))
        return false;
    Cause cause = Cause::none;
    if (evidence.explosion)
        cause = Cause::explosion;
    else if (hit.kind == KJA_CB_SABER && kja_dism13l::saber(hit.weapon_class))
        cause = Cause::saber;
    else if (hit.kind == KJA_CB_BLASTER)
        cause = Cause::blaster;
    else if (hit.kind == KJA_CB_MELEE || hit.kind == KJA_CB_CONTACT)
        cause = Cause::melee;
    else
        return false;
    auto* corpse = evidence.alive ? nullptr : find(hit.target, hit.target_generation);
    if (!corpse && !evidence.alive && evidence.parts_only) {
        std::string name;
        const auto source = dism::body(hit.target);
        if (source && dism::name(source, name) && kja_ragdism09::model_class(name) == kja_ragdism07::droid) {
            enroll(hit.target, hit.target_generation);
            corpse = find(hit.target, hit.target_generation);
        }
    }
    if (!evidence.alive &&
        (!corpse || corpse->fallback_start || corpse->frozen_pose || corpse->throwRevision || corpse->grip.revision ||
         corpse->cause53 != Cause::none || !kja_mdrag13s1_native::current(corpse->identity)))
        return false;
    const auto server = kja_cb_native::server();
    const auto attacker = server ? kja_cb_native::creature(server, hit.attacker) : 0;
    const auto victim = server ? kja_cb_native::creature(server, hit.target) : 0;
    if (!attacker || !victim || hit.target == host.player_id || field<uint32_t>(attacker, 0x90) != area ||
        field<uint32_t>(victim, 0x90) != area || protected_actor(victim, hit.target))
        return false;
    const auto g = corpse ? corpse->identity.track.gob : dism::body(hit.target);
    std::string model;
    if (!g || !dism::name(g, model) || kja_ragdism09::model_class(model) != kja_ragdism07::droid ||
        dism::excluded(hit.target, hit.target_generation, model))
        return false;
    const int hp = kja_cb_native::hp(victim), max_hp = kja_cb_native::hp(victim, true);
    if ((hp > 0) != evidence.alive) return false;
    const int hp_pct = max_hp > 0 ? int(std::clamp((100.0 * hp) / max_hp, 0., 100.)) : 100;
    if (evidence.alive &&
        (hp >= evidence.hp_before || hp_pct > 55 || !kja_cb_native::is_enemy(server, hit.target, hit.attacker)))
        return false;
    const V origin = cv(field<kja_vec3>(victim, 0x94));
    const V from = evidence.explosion ? cv(hit.point) : cv(field<kja_vec3>(attacker, 0x94));
    if (!kja_pose::finite(origin) || !kja_pose::finite(from)) return false;
    V forward = origin - from;
    forward.z = 0;
    forward = length(forward) > .05 ? unit(forward) : V{1, 0, 0};
    if (corpse) {
        corpse->hitPush53 = forward;
        corpse->cause53 = cause;
        const auto roll = kja_dismdroid::mix(hit.target, hit.sequence) & 0xffff;
        corpse->launchScale53 = .86 + .28 * double(roll) / 65535.;
        if (!corpse->requested) seed_droid53(*corpse);
        // Preserve a pre-existing live stump if this exact body is retired before the next visual tick observes the
        // zero HP.
        for (const auto& entry : dism::runtime.entries)
            if (entry.droid_live53 && entry.id.target == hit.target && entry.id.generation == hit.target_generation &&
                entry.id.area == area && entry.id.session == session)
                if (auto* saved = dism::runtime.backend.find(entry.id))
                    if (saved->gob == g) saved->track.droid_live53 = false;
    }
    if (!allow_break || !roomQualified || !dism::runtime.config.enabled || !(host.flags & KJA_CB_DISMEMBER_CAPABLE) ||
        !dism::cut_faces_ready || !kja_dismdroid_native::droidrag53_style(model, cause) ||
        !kja_ragdism07::enabled(kja_ragdism07::dismemberFamilies, kja_ragdism07::droid) ||
        (!evidence.alive && dism::runtime.seen.count({hit.target, hit.target_generation})))
        return false;

    kja_cut_event event{};
    event.sequence = hit.sequence + 1;
    event.host_epoch = hit.host_epoch;
    event.target = hit.target;
    event.attacker = hit.attacker;
    event.target_generation = hit.target_generation;
    event.hit_sequence = hit.sequence;
    event.kind = KJA_CB_DISMEMBER;
    event.qpc = hit.qpc;
    event.point = hit.point;
    kja_mesh_contact::Surface surface{};
    if (evidence.surface)
        surface = *evidence.surface;
    else if (!evidence.explosion && kja_mesh_contact::read_cut)
        kja_mesh_contact::read_cut(session, event, surface);
    const V measured = cv(surface.point);
    const bool impact = surface.triangle && kja_pose::finite(measured) && length(measured - origin) <= 3.;
    if (cause == Cause::saber && !surface.blade && kja_mesh_contact::read_blade)
        kja_mesh_contact::read_blade(session, event, surface);
    const V blade_center = (cv(surface.blade_a) + cv(surface.blade_b)) * 0.5;
    const bool valid_blade = surface.blade && kja_pose::finite(blade_center) && length(blade_center - origin) <= 3.;
    const V contact = impact ? measured : valid_blade ? blade_center : origin;
    const Plane plane = cause == Cause::saber && valid_blade ? measured_plane(surface, contact) : Plane{};
    // A saber without a usable measured plane takes a deterministic authored cap.
    const bool known = plane.known || (impact && cause != Cause::saber);
    if (evidence.alive && !known) return false;
    const char* basis = plane.known ? "plane" : known ? "impact" : "random";
    auto finish = [&](unsigned count, const std::string& list) {
        if (!evidence.alive && log_event())
            dism::diag("DROIDPARTS53 pick id=%08x parts=%u list=%s cause=%s basis=%s", hit.target, count,
                       list.empty() ? "-" : list.c_str(), dism::cause53(cause), basis);
        return !evidence.alive || count != 0;
    };

    std::vector<dism::Node> nodes;
    if (!dism::tree(g, nodes) || nodes.empty()) return finish(0, {});
    const auto digest = dism::hierarchy(nodes);
    const auto world = kja_mdrag13s1_native::world(g);
    const float scale = field<float>(g, 0x1e0);
    if (!std::isfinite(scale) || scale <= 0) return finish(0, {});
    std::vector<T> poses;
    std::vector<double> scales;
    std::vector<int> parents;
    poses.reserve(nodes.size());
    scales.reserve(nodes.size());
    parents.reserve(nodes.size());
    for (const auto& node : nodes) {
        const auto local = field<PartTRS>(node.part, 8);
        if (!kja_pose::unit_trs(local)) return finish(0, {});
        const int parent = node.parent_index;
        const double inherited = parent < 0 ? scale : scales[parent];
        auto t = kja_pose::from_native(local);
        t.p = t.p * inherited;
        poses.push_back(mul(parent < 0 ? world : poses[parent], t));
        scales.push_back(inherited * local.scale);
        parents.push_back(parent);
    }

    std::vector<Candidate> detached, candidates;
    bool had_cosmetic = false, had_weapon = false;
    for (const auto& e : dism::runtime.entries) {
        if (e.id.area != area || e.id.session != session || e.id.target != hit.target ||
            e.id.generation != hit.target_generation || !e.profile)
            continue;
        const auto it = e.profile->node_map.find(e.profile->joint);
        if (it == e.profile->node_map.end() || it->second >= nodes.size() || nodes[it->second].name != e.profile->joint)
            continue;
        Candidate part;
        part.node = int(it->second);
        if (!dism::hide_parts(nodes, *e.profile, part.hides)) return finish(0, {});
        detached.push_back(std::move(part));
        had_weapon = had_weapon || (e.droid_live53 && e.droid_weapon_mask53 != 0);
        had_cosmetic = had_cosmetic || (e.droid_live53 && e.droid_weapon_mask53 == 0);
    }
    char label[129]{};
    kja_dismdroid_native::route_label(hit.target, label);
    for (const auto& p : dism::runtime.config.profiles) {
        if (!p.mechanical || !p.subtree || !p.built || !p.reviewed || !p.joint_enabled || p.model != model ||
            p.hierarchy != digest || kja_dism4::resolve(dism::runtime.config, label, model, p.limb, &p.joint) != &p ||
            !dism::cut_faces_ready(p))
            continue;
        const auto map = p.node_map.find(p.joint);
        if (map == p.node_map.end() || map->second >= nodes.size()) continue;
        const auto j = map->second;
        const int parent = nodes[j].parent_index;
        if (nodes[j].name != p.joint || parent < 0) continue;
        const auto& pose = poses[j];
        const V at =
            p.queried ? rag01::point(pose, V{p.cut_center.x, p.cut_center.y, p.cut_center.z} * scales[j]) : pose.p;
        const auto delta = at - contact;
        const double score = dot(delta, delta);
        if (!std::isfinite(score) ||
            (plane.known && !crosses(plane, contact, at, poses[parent].p,
                                     p.queried ? std::clamp(p.cut_radius * scales[j], .07, .30) : .12)))
            continue;
        Candidate candidate;
        candidate.profile = &p;
        candidate.at = at;
        candidate.node = int(j);
        candidate.score = score;
        if (!dism::hide_parts(nodes, p, candidate.hides) ||
            std::any_of(detached.begin(), detached.end(),
                        [&](const Candidate& prior) { return overlap(candidate, prior, parents); }))
            continue;
        dism::BackendImpl::GuardInfo guard;
        if (!dism::runtime.backend.attachment_check(g, hit.target, p, guard)) continue;
        if (evidence.alive) {
            if (!plane.known && score > .45 * .45) continue;
            for (unsigned i = 0; i < guard.carried; ++i)
                if (guard.carry[i].hand >= 0 && guard.carry[i].hand < 2)
                    candidate.weapon_mask |= 1u << guard.carry[i].hand;
            if (candidate.weapon_mask) {
                if (!dism::droidparts53_live_weapon || had_weapon || hp_pct > 35) continue;
            } else if (!dism::droidparts53_live_cosmetic || had_cosmetic || guard.carried || !cosmetic(p))
                continue;
        }
        candidates.push_back(std::move(candidate));
    }
    std::sort(candidates.begin(), candidates.end(), [&](const Candidate& a, const Candidate& b) {
        if (known && a.score != b.score) return a.score < b.score;
        return a.profile->joint < b.profile->joint;
    });
    const unsigned count =
        evidence.alive ? 1u
                       : part_count(cause, hit.weapon_class, evidence.hp_before, evidence.damage, max_hp, plane.known);
    unsigned committed = 0, draw = 0;
    std::string list;
    // The existing exact-profile path reserves one global entry before creating any visual.
    auto& last = previous[model];
    const std::string no_exclusion;
    while (committed < count && !candidates.empty() && dism::runtime.entries.size() < dism::runtime.config.limit) {
        const auto pick = known ? 0 : weighted(candidates, committed ? no_exclusion : last, hit.target, ++draw);
        auto part = std::move(candidates[pick]);
        candidates.erase(candidates.begin() + std::ptrdiff_t(pick));
        if (!commit(session, host, event, part, cause, origin, forward, plane, evidence.alive, committed)) continue;
        if (!committed && !evidence.alive) last = part.profile->joint;
        if (committed++) list += ',';
        list += part.profile->joint;
        if (evidence.alive && log_event())
            dism::diag("DROIDPARTS53 live_loss id=%08x part=%s hp_pct=%d", hit.target, part.profile->joint.c_str(),
                       hp_pct);
        candidates.erase(std::remove_if(candidates.begin(), candidates.end(),
                                        [&](const Candidate& candidate) { return overlap(candidate, part, parents); }),
                         candidates.end());
    }
    if (corpse && !corpse->requested) park_hidden_droid_proxies53(*corpse);
    return finish(committed, list);
}
}
inline bool droid_parts_guard53(uint32_t session, const kja_cb_k2& host, const kja_cb_event& hit, bool allow_break,
                                const kja_mdrag13s1::DroidPartsHit53& evidence) {
    try {
        return droid_parts53::hit(session, host, hit, allow_break, evidence);
    } catch (...) {
        return false;
    }
}
inline bool droidparts53_disarmed_impl(const kja_cb_k2& host, uint32_t attacker, unsigned hand) {
    namespace dism = kja_dism4_native;
    if (!dism::droidparts53_enabled || !dism::droidparts53_live_weapon || hand > 1 || host.area_id != area)
        return false;
    for (const auto& e : dism::runtime.entries) {
        if (!e.droid_live53 || !(e.droid_weapon_mask53 & (1u << hand)) || e.id.target != attacker ||
            e.id.area != area || e.id.session != combat_stream.cursor.session || dism::lifecycle.holding ||
            dism::lifecycle.torn)
            continue;
        auto* saved = dism::runtime.backend.find(e.id);
        if (!saved || !saved->track.droid_live53 || !dism::runtime.backend.current(e.id)) continue;
        uintptr_t items[2]{};
        std::string refs[2];
        dism::BackendImpl::equipped_items(attacker, items, refs);
        for (unsigned i = 0; i < saved->carried_n; ++i)
            if (saved->carried[i].hand == int(hand) && items[hand] && items[hand] == saved->carried[i].gob) return true;
    }
    return false;
}
inline bool droidparts53_disarmed(const kja_cb_k2& host, uint32_t attacker, unsigned hand) {
    __try {
        return droidparts53_disarmed_impl(host, attacker, hand);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
struct DroidBlastVictim53 {
    uint32_t id = 0, generation = 0;
    uintptr_t actor = 0;
    int hp = 0;
};
inline unsigned snapshot_blast53(const kja_item_native::Use& use, kja_vec3 point, DroidBlastVictim53* victims) {
    namespace dism = kja_dism4_native;
    if (!dism::droidparts53_enabled || !dism::droidrag53_enabled || !roomQualified ||
        GetCurrentThreadId() != dism::runtime.backend.thread || use.kind != kja_items::Grenade || use.area != area ||
        !kja_items::finite(point))
        return 0;
    unsigned count = 0;
    __try {
        const auto& host = combat_stream.state;
        if (!combat_stream.dismember || combat_stream.faulted || !combat_stream.cursor.session ||
            host.area_id != area || !(host.flags & KJA_CB_ENABLED) || !(host.flags & KJA_CB_DISMEMBER_CAPABLE))
            return 0;
        const auto server = kja_cb_native::server();
        if (!server) return 0;
        for (unsigned i = 0; i < std::min(unsigned(host.entity_count), unsigned(KJA_CB_ENTITIES)); ++i) {
            const auto& e = host.entities[i];
            if (!e.generation || e.object_id == use.actor || e.object_id == host.player_id ||
                length(cv(e.feet) - cv(point)) > 12.)
                continue;
            const auto actor = kja_cb_native::creature(server, e.object_id);
            if (!actor || field<uint32_t>(actor, 0x90) != area) continue;
            const int hp = kja_cb_native::hp(actor);
            if (hp > 0) victims[count++] = {e.object_id, e.generation, actor, hp};
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return count;
}
inline void finish_blast53(const kja_item_native::Use& use, kja_vec3 point, uint32_t epoch, uint32_t session,
                           const DroidBlastVictim53& victim) {
    __try {
        const auto& host = combat_stream.state;
        if (epoch != host.host_epoch || session != combat_stream.cursor.session || host.area_id != use.area ||
            host.area_id != area)
            return;
        const auto server = kja_cb_native::server();
        const auto actor = server ? kja_cb_native::creature(server, victim.id) : 0;
        if (!actor || actor != victim.actor || field<uint32_t>(actor, 0x90) != use.area ||
            field<uint32_t>(actor, 0x184) != use.actor)
            return;
        const int hp = kja_cb_native::hp(actor);
        if (hp > 0) return;
        static uint32_t sequence = 0x48000000u;
        kja_cb_event hit{};
        hit.sequence = sequence;
        sequence += 2;
        if (sequence >= 0x4ffffff0u) sequence = 0x48000000u;
        hit.host_epoch = epoch;
        hit.target_generation = victim.generation;
        hit.attacker = use.actor;
        hit.target = victim.id;
        hit.qpc = kja_cb::now();
        hit.point = point;
        enroll(hit.target, hit.target_generation);
        droid_parts_guard53(session, host, hit, combat_stream.dismember,
                            {victim.hp, victim.hp - hp, nullptr, false, true});
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
inline bool droidparts53_grenade(const kja_item_native::Use& use, kja_vec3 point) {
    DroidBlastVictim53 victims[KJA_CB_ENTITIES]{};
    const auto epoch = combat_stream.state.host_epoch, session = combat_stream.cursor.session;
    const auto count = snapshot_blast53(use, point, victims);
    const bool applied = kja_item_native::impact(use, point);
    if (applied)
        for (unsigned i = 0; i < count; ++i) finish_blast53(use, point, epoch, session, victims[i]);
    return applied;
}
