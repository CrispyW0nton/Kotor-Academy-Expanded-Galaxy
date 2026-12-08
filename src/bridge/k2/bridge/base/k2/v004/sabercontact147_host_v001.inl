// Included inside the paid-throw owner. Census addresses never leave this thread.
namespace contact = sabercontact147;
struct PhysicalBody {
    uintptr_t creature, stats;
    uint32_t id, body_generation, opponent;
    throwdamage159::Admission admission;
    uint16_t appearance;
    contact::Vec feet;
    float radius, height;
};
contact::Channel contact_channel;
contact::Cursor contact_cursor{};
uint64_t contact_opened = 0;
unsigned samples_tested = 0, bodies_last = 0, occluded = 0, bad_samples = 0, max_census = 0;

constexpr unsigned body_frames = 16;
constexpr float search_m = 48.f; // 36 m paid throw plus moving caster and body margins
struct BodyFrame {
    uint64_t qpc;
    unsigned count;
    bool complete;
    PhysicalBody bodies[KJA_CB_ENTITIES];
};
BodyFrame census[body_frames]{};
unsigned census_head = 0, body_generation = 0, history_missing = 0, narrow_tests = 0;
unsigned jetfix50_substeps = 0;
unsigned denied_hostile = 0, denied_protected = 0, denied_body = 0;
uint32_t reported_bodies[16]{};
unsigned reported_count = 0;
bool held_hit = false;

uint32_t combat_generation(uint32_t id) {
    const auto& state = combat_stream.state;
    for (unsigned i = 0; i < state.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& e = state.entities[i];
        if (e.object_id == id && in_scope(e, {id, e.generation})) return e.generation;
    }
    return 0;
}

void report_body(uint32_t id, const PhysicalBody& body, const char* outcome) {
    if (reported_count >= 16) return;
    for (unsigned i = 0; i < reported_count; ++i)
        if (reported_bodies[i] == id) return;
    reported_bodies[reported_count++] = id;
    log("THROWDAMAGE159 body token=%u actor=%08x item=%08x target=%08x opponent=%08x body_gen=%u gen=%u admission=%u result=%s feet=%.3f,%.3f,%.3f radius=%.3f height=%.3f",
        grant.token, grant.player, grant.item, id, body.opponent, body.body_generation, combat_generation(id),
        unsigned(body.admission), outcome, body.feet.x, body.feet.y, body.feet.z, body.radius, body.height);
}

void summarize_contact(End reason) {
    log("JETFIX50 throw_sweep token=%u spans=%u substeps=%u narrow=%u history_miss=%u resolved=%d", grant.token,
        samples_tested, jetfix50_substeps, narrow_tests, history_missing, int(contact_cursor.paid));
    log("SABERCONTACT147 settle token=%u epoch=%u session=%u phase=%s samples=%u invalid=%u max_bodies=%u wall_refused=%u consumed=%d channel=%d",
        grant.token, epoch, session, name(reason), samples_tested, bad_samples, max_census, occluded,
        int(contact_cursor.paid), int(contact_channel.slot != nullptr));
    log("THROWDAMAGE159 pass token=%u actor=%08x item=%08x epoch=%u session=%u phase=%s samples=%u bodies=%u denied_hostile=%u denied_protected=%u denied_body=%u history_miss=%u narrow=%u wall=%u resolved=%d hp_hit=%d",
        grant.token, grant.player, grant.item, epoch, session, name(reason), samples_tested, max_census, denied_hostile,
        denied_protected, denied_body, history_missing, narrow_tests, occluded, int(contact_cursor.paid),
        int(held_hit));
}

void reset_contact() {
    contact_opened = kja_cb::now();
    contact_cursor = {};
    census_head = 0;
    samples_tested = bodies_last = occluded = bad_samples = max_census = jetfix50_substeps = 0;
    body_generation = history_missing = narrow_tests = denied_hostile = denied_protected = denied_body =
        reported_count = 0;
    held_hit = false;
}

bool same_body(const PhysicalBody& a, const PhysicalBody& b) {
    return a.id == b.id && a.creature && a.creature == b.creature && a.stats && a.stats == b.stats &&
           a.appearance == b.appearance;
}

int reputation(uintptr_t actor, uint32_t other) {
    const auto object = kja_interact::vcast(actor, 0x10);
    if (!object) return -1;
    using Get = int(__thiscall*)(uintptr_t, uint32_t, int);
    return reinterpret_cast<Get>(0x5e13c0)(object, other, 0);
}

PhysicalBody physical_body(uintptr_t srv, uintptr_t pc, uintptr_t creature, uint32_t id) {
    PhysicalBody result{};
    result.creature = creature;
    result.id = id;
    result.stats = field<uintptr_t>(creature, 0x1198);
    result.appearance = field<uint16_t>(creature, 0x1184);
    const auto feet = field<kja_vec3>(creature, 0x94); // same KOTOR world metres as the live CB01 proxy
    result.feet = {feet.x, feet.y, feet.z};
    if (kja_speeder40_state::id && id == kja_speeder40_state::id &&
        kja_speeder40_state::have_pos) // The speeder's body is where it is drawn
        result.feet = {kja_speeder40_state::pos[0], kja_speeder40_state::pos[1], kja_speeder40_state::pos[2]};
    if (!result.stats || !contact::finite(result.feet)) return result;

    auto opponent = field<uint32_t>(creature, 0x548);
    if (!opponent || opponent == invalid || opponent == KJA_ITEM_NONE) opponent = field<uint32_t>(creature, 0x550);
    result.opponent = opponent;
    const bool direct = kja_cb_native::is_enemy(srv, id, grant.player);
    if (direct) {
        result.admission = throwdamage159::Admission::direct;
    } else if (field<int>(creature, 0x398)) {
        const bool companion = opponent != grant.player && opponent != id && kja_companion_native::member(opponent) &&
                               (field<int>(creature, 0x520) || kja_enemy_native::queued(creature, 0x3f));
        const auto ally = companion ? kja_cb_native::creature(srv, opponent) : 0;
        const bool active_ally = ally && field<uint32_t>(ally, 0x90) == grant.area && kja_cb_native::hp(ally) > 0;
        result.admission =
            throwdamage159::admit(false, reputation(creature, grant.player), reputation(pc, id), active_ally,
                                  active_ally && kja_cb_native::is_enemy(srv, id, opponent));
    }
    return result;
}

const PhysicalBody* lookup_body(const BodyFrame& frame, uint32_t id) {
    for (unsigned i = 0; i < frame.count; ++i)
        if (frame.bodies[i].id == id) return &frame.bodies[i];
    return nullptr;
}

uintptr_t native_area(uintptr_t pc) {
    return reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(pc);
}

void capture_bodies(uintptr_t srv, uintptr_t pc, uintptr_t area) {
    const auto* prior = census_head ? &census[(census_head - 1) % body_frames] : nullptr;
    auto& next = census[census_head++ % body_frames];
    next.qpc = kja_cb::now();
    next.count = 0;
    next.complete = false;
    const auto ids = field<uintptr_t>(area, 0x194);
    const int size = field<int>(area, 0x198);
    if (size < 0 || size > 65536 || (!ids && size)) return;
    const auto center = field<kja_vec3>(pc, 0x94);
    for (int i = 0; i < size; ++i) {
        const auto id = field<uint32_t>(ids, i * 4);
        if (!id || id == grant.player || id == invalid || id == KJA_ITEM_NONE) continue;
        const auto c = kja_cb_native::creature(srv, id);
        if (!c || field<uint32_t>(c, 0x90) != grant.area || kja_cb_native::hp(c) <= 0) continue;
        auto p = field<kja_vec3>(c, 0x94);
        if (kja_speeder40_state::id && id == kja_speeder40_state::id && kja_speeder40_state::have_pos)
            p = kja_vec3{kja_speeder40_state::pos[0], kja_speeder40_state::pos[1], kja_speeder40_state::pos[2]};
        const contact::Vec offset{p.x - center.x, p.y - center.y, p.z - center.z};
        if (!(contact::dot(offset, offset) <= search_m * search_m)) continue;
        auto body = physical_body(srv, pc, c, id);
        if (body.admission == throwdamage159::Admission::none) {
            ++denied_hostile;
            report_body(id, body, "hostility");
            continue;
        }
        if (protected_target(c, id) &&
            !(kja_speeder40_state::id && id == kja_speeder40_state::id)) { // Min1HP only holds it for its death scene
            ++denied_protected;
            report_body(id, body, "protected");
            continue;
        }
        if (next.count == KJA_CB_ENTITIES) return;
        const auto* old = prior && prior->complete ? lookup_body(*prior, id) : nullptr;
        if (old && same_body(*old, body)) {
            body.radius = old->radius;
            body.height = old->height;
            body.body_generation = old->body_generation;
        } else {
            uint32_t tag = 0;
            if (!body.stats || !kja_hb::size(c, body.radius, body.height, tag) ||
                !(std::isfinite(body.radius) && std::isfinite(body.height) && body.radius > 0 && body.height > 0)) {
                ++denied_body;
                report_body(id, body, "body_size");
                continue;
            }
            body.body_generation = ++body_generation;
        }
        if (kja_speeder40_state::id && id == kja_speeder40_state::id) {
            body.radius = std::max(body.radius, 2.8f);
            body.height = std::max(body.height, 2.8f);
        } // The hull
        report_body(id, body, "admitted");
        next.bodies[next.count++] = body;
    }
    next.complete = true;
    bodies_last = next.count;
    max_census = std::max(max_census, next.count);
}

bool clear_segment(uintptr_t area, contact::Vec a, contact::Vec b, uint32_t id) {
    if (contact::length(b - a) < .001f) return true;
    const float from[]{a.x, a.y, a.z}, to[]{b.x, b.y, b.z};
    float hit[3]{};
    uint32_t blocker = invalid;
    return kja_los::trace(area, from, to, hit, &blocker, grant.player, id, 0, 0) != 0;
}

bool feet_at(const PhysicalBody& current, uint64_t sample, uint64_t max_gap, contact::Vec& feet) {
    const BodyFrame* after = nullptr;
    const PhysicalBody* later = nullptr;
    for (unsigned i = 0; i < std::min(census_head, body_frames); ++i) {
        const auto& frame = census[(census_head - 1 - i) % body_frames];
        const auto* body = lookup_body(frame, current.id);
        if (!frame.complete || !body || body->body_generation != current.body_generation || !same_body(*body, current))
            return false;
        if (frame.qpc <= sample) {
            if (sample - frame.qpc > max_gap) return false;
            if (sample == frame.qpc) {
                feet = body->feet;
                return true;
            }
            if (!after || after->qpc - frame.qpc > max_gap || contact::length(later->feet - body->feet) > 1.5f)
                return false;
            feet = contact::lerp(body->feet, later->feet, float(sample - frame.qpc) / float(after->qpc - frame.qpc));
            return true;
        }
        after = &frame;
        later = body;
    }
    return false;
}

void damage(Target target, const Contact& hit, const PhysicalBody* body = nullptr);

struct FirstContact {
    const PhysicalBody* body;
    contact::Span span;
    contact::Witness witness;
    double ticks_since_open;
};

void service_span(const contact::Span& span, uintptr_t area, uint64_t frequency, FirstContact& first) {
    const auto& current = census[(census_head - 1) % body_frames];
    if (!current.complete) return;
    const auto arc = contact::sweep_arc(span);
    contact::Pose poses[contact::max_sweep_steps + 1];
    for (unsigned i = 0; i <= arc.steps; ++i) poses[i] = contact::sweep_pose_at(span, arc, float(i) / float(arc.steps));
    jetfix50_substeps += arc.steps;
    const float bladeReach =
        contact::length(span.to.root - span.from.root) +
        std::max(contact::length(span.from.tip - span.from.root), contact::length(span.to.tip - span.to.root));
    for (unsigned i = 0; i < current.count; ++i) {
        const auto& body = current.bodies[i];
        const auto dx = body.feet.x - span.from.root.x, dy = body.feet.y - span.from.root.y;
        const float reach = bladeReach + body.radius + 1.5f;
        if (dx * dx + dy * dy > reach * reach) continue;
        contact::Vec a{}, b{};
        if (!feet_at(body, span.from.qpc, frequency / 10, a) || !feet_at(body, span.to.qpc, frequency / 10, b)) {
            ++history_missing;
            continue;
        }
        ++narrow_tests;
        if (contact::length(b - a) > 1.5f) {
            ++history_missing;
            continue;
        }
        for (unsigned step = 0; step < arc.steps; ++step) {
            const contact::Span sub{poses[step], poses[step + 1], span.ordinal, span.blade};
            const float t0 = float(step) / float(arc.steps), t1 = float(step + 1) / float(arc.steps);
            contact::Witness candidate{};
            if (!contact::sweep(sub, contact::lerp(a, b, t0), contact::lerp(a, b, t1), body.radius, body.height,
                                candidate))
                continue;
            const double when =
                double(sub.from.qpc - contact_opened) + candidate.time * double(sub.to.qpc - sub.from.qpc);
            if (first.body &&
                (when > first.ticks_since_open || (when == first.ticks_since_open && body.id >= first.body->id)))
                break;
            if (!clear_segment(area, span.from.root, candidate.root, body.id) ||
                !clear_segment(area, candidate.root, candidate.blade, body.id) ||
                !clear_segment(area, candidate.blade, candidate.axis, body.id)) {
                ++occluded;
            } else {
                first = {&body, sub, candidate, when};
            }
            break;
        }
    }
}

void dispatch_contact(const FirstContact& first) {
    Echo latest{};
    if (!first.body || !current(latest) || latest.token != grant.token ||
        !contact_cursor.accept_phase(latest.outbound != 0, latest.terminal != End::none, grant.stop != 0) ||
        !contact_cursor.consume())
        return;
    const PhysicalBody settled_body = *first.body;
    const auto* best = &settled_body;
    const auto& span = first.span;
    const auto generation = combat_generation(best->id);
    const auto point = [](contact::Vec v) { return Point{v.x, v.y, v.z}; };
    const Contact hit{span.to.qpc,
                      point(first.witness.blade),
                      point(span.from.root),
                      point(span.from.tip),
                      point(span.to.root),
                      point(span.to.tip),
                      span.blade & contact::cut_allowed ? 1u : 0u};
    log("SABERCONTACT147 witness token=%u epoch=%u session=%u target=%08x generation=%u qpc=%llu span=%u blade=%u toi=%.4f census=%u",
        grant.token, epoch, session, best->id, generation, static_cast<unsigned long long>(span.to.qpc), span.ordinal,
        span.blade & ~contact::cut_allowed, double(first.witness.time), bodies_last);
    log("THROWDAMAGE159 contact token=%u actor=%08x item=%08x target=%08x gen=%u body_gen=%u opponent=%08x pass=outbound span=%u toi=%.4f radius=%.3f height=%.3f",
        grant.token, grant.player, grant.item, best->id, generation, best->body_generation, best->opponent,
        span.ordinal, double(first.witness.time), best->radius, best->height);
    const auto token = grant.token;
    damage({best->id, generation}, hit, best);
    if (grant.token == token && held_hit) grant.live_targets = 1;
}

void report_alignment(const contact::Span& span, uint64_t frequency) {
    kja_vec3 hilt{}, root{}, tip{};
    uint64_t draw_qpc = 0;
    uint32_t saber = 0;
    const unsigned blade = span.blade & ~contact::cut_allowed;
    const bool drawn = sabervfx03c::throw_contact_display(grant.host, grant.token, grant.player, grant.item, grant.area,
                                                          blade, hilt, root, tip, draw_qpc, saber);
    const auto span_qpc = span.to.qpc;
    const auto gap = draw_qpc > span_qpc ? draw_qpc - span_qpc : span_qpc - draw_qpc;
    const bool paired = drawn && frequency && gap <= frequency / 12;
    log("THROWDAMAGE159 sweep token=%u actor=%08x item=%08x span=%u blade=%u from_qpc=%llu to_qpc=%llu root=%.3f,%.3f,%.3f tip=%.3f,%.3f,%.3f draw=%d saber=%u draw_qpc=%llu hilt=%.3f,%.3f,%.3f draw_root=%.3f,%.3f,%.3f draw_tip=%.3f,%.3f,%.3f",
        grant.token, grant.player, grant.item, span.ordinal, blade, static_cast<unsigned long long>(span.from.qpc),
        static_cast<unsigned long long>(span_qpc), span.to.root.x, span.to.root.y, span.to.root.z, span.to.tip.x,
        span.to.tip.y, span.to.tip.z, int(paired), saber, static_cast<unsigned long long>(draw_qpc), hilt.x, hilt.y,
        hilt.z, root.x, root.y, root.z, tip.x, tip.y, tip.z);
}

void service_contact() {
    const bool outbound = contact_cursor.accept_phase(echo.outbound != 0, echo.terminal != End::none, grant.stop != 0);
    if (contact_cursor.retired || contact_cursor.paid) return;
    __try {
        const auto srv = kja_cb_native::server();
        const auto pc = srv ? kja_cb_native::creature(srv, grant.player) : 0;
        const auto area = pc ? native_area(pc) : 0;
        if (!area || field<uint32_t>(pc, 0x90) != grant.area || !combat_stream.current_identity()) return;
        const bool firstCensus = !census_head;
        capture_bodies(srv, pc, area);
        if (firstCensus)
            log("JETFLIGHT50 census token=%u search_m=%.1f complete=%d bodies=%u", grant.token, double(search_m),
                int(census[0].complete), census[0].count);
        if (!outbound) return;
        contact::Stream stream{};
        const contact::Scope expected{grant.host, grant.token, grant.player, grant.area, grant.item, epoch, session};
        if (!contact_channel.slot || !read(*contact_channel.slot, stream) ||
            !contact::same_scope(expected, stream.scope) || stream.reserved || stream.head <= contact_cursor.seen)
            return;
        const auto now = kja_cb::now(), frequency = kja_cb::frequency();
        if (stream.head - contact_cursor.seen > contact::slots) {
            // Earliest spans are irretrievable. Do not pay a later body's contact.
            contact_cursor.retired = true;
            ++bad_samples;
            return;
        }
        FirstContact first{};
        while (contact_cursor.seen < stream.head) {
            const auto index = contact_cursor.seen;
            const auto& span = stream.spans[index % contact::slots];
            if (span.to.qpc > census[(census_head - 1) % body_frames].qpc) break;
            ++contact_cursor.seen;
            if (span.ordinal != index + 1 || !contact::valid(span, contact_opened, now, frequency)) {
                ++bad_samples;
                continue;
            }
            ++samples_tested;
            if ((samples_tested - 1) % 4 == 0) report_alignment(span, frequency);
            service_span(span, area, frequency, first);
        }
        dispatch_contact(first);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        settle(End::peer_lost);
    }
}
