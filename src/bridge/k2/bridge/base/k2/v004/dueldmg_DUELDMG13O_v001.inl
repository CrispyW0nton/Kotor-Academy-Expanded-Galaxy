// Included INSIDE namespace duelfx02_native by duelfx02_native_v002.inl (just before end). Game thread only. Every duel
// exchange presents K2's attack outcome exactly once, attacker = side 0 (the cNaV clip), target = side 1.
//  - adopted: the JA contact that started the exchange was already rolled by CB01 (same attacker -> target, from
//    dueldmg13o_adopt_ms before the exchange began until its contact moment): that roll IS the exchange's outcome,
//    nothing is rolled again (never doubled).
//  - rolled: otherwise K2 rolls once at the clip's contact moment (the attack clip's own "Hit" event time, read from
//    the installed K2 models, reached by the native cursor) through the same native path as every melee contact
//    (kja_cb_native::damage: K2 d20 + attack bonus vs defense, K2 damage, K2 effects). A miss or parry deals none.
//  - an exchange that ends before its contact moment rolls nothing (no blow was shown; JA contacts resume after
//    release).
// The suppressed native "Hit" callback (0x7631d0) stays suppressed (it is K2's client hit presentation, never damage).
// Rolls run from the DUELFX02 tick (right after CB01's tick, same KjaFrame) or the next tick, never from a render
// callback. [kja] dueldmg13o=1 (0 = 13n: exchanges deal no damage of their own), dueldmg13o_adopt_ms=150,
// dueldmg13o_feedback=1. One log line per exchange: DUELDMG13O exchange event=... Rolled=... Hit=... Damage=...
// hp_before=... hp_after=...
struct Dmg13oRoll {
    uint64_t qpc = 0;
    uint32_t attacker = 0, target = 0;
    int result = 0, natural = 0, bonus = 0, defense = 0, damage = 0, hp_after = 0;
    bool manual_guard = false;
};
struct Dmg13o {
    bool on = true, feedback = true, active = false, done = false, deferred = false, own = false;
    unsigned adopt_ms = 150;
    uint32_t event = 0, attacker = 0, target = 0, added = 0;
    char clip[8]{};
    float contact_s = 0;
    uint64_t qpc0 = 0;
    const char* when = "none";
    bool npc13p = false, finish13p = false;
    int damage13p = 0;
    char reason13p[96]{};
    Dmg13oRoll ring[8]{};
    unsigned ring_next = 0;
} dmg13o;
// The attack clips' "Hit" event (seconds), KOTOR II S_Male02 / S_Female02 (tools_v001/k2_clip_events_v001.json).
float dmg13o_contact(const char* clip) {
    static const struct {
        const char* n;
        float s;
    } t[] = {{"c2a1", 1.23333f}, {"c2a2", .96667f},  {"c2a3", 1.2f},      {"c2a4", .83333f},   {"c2a5", .8f},
             {"c3a1", 1.23333f}, {"c3a2", .96667f},  {"c3a3", 1.2f},      {"c3a4", .93333f},   {"c3a5", .8f},
             {"c10a1", .76667f}, {"c10a2", .93333f}, {"c10a3", 1.16667f}, {"c10a4", 1.16667f}, {"c10a5", .76667f},
             {"c4a1", .73333f},  {"c4a2", .96667f},  {"c4a3", 1.2f},      {"c4a4", .93333f},   {"c4a5", .8f}};
    for (const auto& e : t)
        if (!_stricmp(e.n, clip)) return e.s;
    return 0.f;
}
unsigned dmg13o_added() {
    return dmg13o.added;
}
double dmg13o_ms(uint64_t q) {
    const auto f = kja::frequency();
    return f && q >= dmg13o.qpc0 ? double(q - dmg13o.qpc0) * 1000.0 / double(f) : 0.0;
}
void dmg13p_finish() {
    auto& d = dmg13o;
    if (!d.npc13p || d.finish13p || d.active || !d.done || !d.reason13p[0]) return;
    d.finish13p = true;
    ++npc13p_finished;
    if (cfg.trace)
        log("DUELNPC13P finish side=k2 event=%u pair=%08x:%08x damage=%d outcome=%s dispatches=%u reason=%s restore=ordinary_ai_compai_follow",
            d.event, d.attacker, d.target, d.damage13p, d.when, d.added, d.reason13p);
    npc13p_status("finish");
}
void dmg13o_log_adopt(const Dmg13oRoll& r) {
    auto& d = dmg13o;
    d.done = true;
    d.when = "adopted";
    const bool hit = !r.manual_guard && r.result >= 1 && r.result <= 3;
    d.damage13p = hit ? r.damage : 0;
    const int before = r.hp_after + (hit ? r.damage : 0);
    log("DUELDMG13O exchange event=%u attacker=%08x target=%08x clip=%s contact_s=%.3f when=adopted at_ms=%.0f rolled=1 source=starting_contact d20=%d bonus=%d def=%d result=%d hit=%d damage=%d hp_before=%d hp_after=%d native_hit=%u",
        d.event, d.attacker, d.target, d.clip, double(d.contact_s),
        kja::frequency() ? (double(r.qpc) - double(d.qpc0)) * 1000.0 / double(kja::frequency()) : 0.0, r.natural,
        r.bonus, r.defense, r.result, int(hit), hit ? r.damage : 0, before, r.hp_after, hit_suppressed - hit_at_begin);
}
// Fed by kja_cb_native::damage for every native roll (CB01 contacts included). Our own roll is ignored here.
void dmg13o_observe(const kja_cb::DamageRequest& req, const kja_cb::NativeVerdict& v, int) {
    auto& d = dmg13o;
    if (d.own || !v.rolled) return;
    Dmg13oRoll r{};
    r.qpc = kja::now();
    r.attacker = req.attacker;
    r.target = req.target;
    r.result = v.result;
    r.natural = v.natural;
    r.bonus = v.bonus;
    r.manual_guard = (v.flags & guard_runtime149::Verdict) != 0;
    r.defense = v.defense;
    r.damage = v.result >= 1 && v.result <= 3 ? v.damage : 0;
    r.hp_after = v.target_hp;
    d.ring[d.ring_next++ % 8] = r;
    if (d.on && d.active && !d.done && !d.deferred && r.attacker == d.attacker && r.target == d.target)
        dmg13o_log_adopt(r);
}
void dmg13o_service();
void dmg13o_begin() {
    dmg13o_service(); // a previous exchange's deferred roll (ended this same tick) is never overwritten
    auto& d = dmg13o;
    d.active = false;
    d.done = false;
    d.deferred = false;
    d.added = 0;
    d.when = "none";
    d.npc13p = npc13p_pair();
    d.finish13p = false;
    d.damage13p = 0;
    d.reason13p[0] = 0;
    if (!d.on) return;
    d.event = request.event;
    d.attacker = sides[0].key.id;
    d.target = sides[1].key.id;
    strcpy_s(d.clip, sides[0].clip);
    d.contact_s = dmg13o_contact(d.clip);
    fd57_begin(d.event, d.contact_s);
    d.qpc0 = kja::now();
    d.active = true;
    const uint64_t f = kja::frequency(), win = f * d.adopt_ms / 1000;
    for (const auto& r : d.ring)
        if (r.qpc && r.attacker == d.attacker && r.target == d.target && r.qpc <= d.qpc0 && d.qpc0 - r.qpc <= win) {
            dmg13o_log_adopt(r);
            break;
        }
}
// One K2 roll for the exchange through CB01's native path (the same checks, roll, damage, effects and ENEMY01/DAMAGE01
// hooks).
void dmg13o_roll(const char* when) {
    auto& d = dmg13o;
    d.done = true;
    d.deferred = false;
    d.when = when;
    auto& cs = combat_stream;
    const auto& st = cs.state;
    const char* why = nullptr;
    kja_cb::DamageRequest req{};
    kja_cb_native::DamageOptions opt{};
    kja_cb::NativeVerdict v{};
    bool fault = false;
    int result = -1, before = 0;
    kja_loadout eq{};
    kja_cb_event cut_hit{};
    kja_mesh_contact::Surface cut_surface{};
    uintptr_t cut_token = 0;
    kill364::Body cut_body51{};
    bool have_cut_contact = false;
    if (!cs.enabled || !cs.native_damage || cs.faulted || !(st.flags & KJA_CB_ENABLED))
        why = "combat_off";
    else if (!cs.current_identity())
        why = "player_identity";
    else if (d.npc13p)
        why = npc13p_reason(); // Full live keys, effects and K2 hostility also protect deferred rolls
    else if (kja_companion_native::member(d.attacker) && kja_companion_native::member(d.target))
        why = "party_on_party";
    if (!why) {
        __try {
            const uintptr_t srv = kja_cb_native::server();
            const uintptr_t a = srv ? kja_cb_native::creature(srv, d.attacker) : 0,
                            t = srv ? kja_cb_native::creature(srv, d.target) : 0;
            if (!a || !t || kja_cb_native::field<uint32_t>(a, 0x90) != st.area_id ||
                kja_cb_native::field<uint32_t>(t, 0x90) != st.area_id)
                why = "actor_area";
            else if (kja_cb_native::hp(a) <= 0 || kja_cb_native::hp(t) <= 0)
                why = "fighter_dead";
            else if (!kja_equip::read(a, d.attacker, eq))
                why = "attacker_equipment";
            else {
                const bool right = eq.right.object_id != KJA_ITEM_NONE && kja_cb::kind(eq.right.weapon_class) != 0 &&
                                   kja_cb::kind(eq.right.weapon_class) != KJA_CB_BLASTER;
                const bool left = eq.left.object_id != KJA_ITEM_NONE && kja_cb::kind(eq.left.weapon_class) != 0 &&
                                  kja_cb::kind(eq.left.weapon_class) != KJA_CB_BLASTER;
                const bool hand355 = duelhand355 && !right && !left && eq.right.object_id == KJA_ITEM_NONE &&
                                     eq.left.object_id == KJA_ITEM_NONE;
                if (!right && !left && !hand355)
                    why = "attacker_weapon";
                else {
                    const auto& w = right || hand355 ? eq.right : eq.left;
                    const auto fa = kja_cb_native::field<kja_vec3>(a, 0x94),
                               ft = kja_cb_native::field<kja_vec3>(t, 0x94);
                    float dx = fa.x - ft.x, dy = fa.y - ft.y;
                    const float n = std::sqrt(dx * dx + dy * dy);
                    if (n > 1e-3f) {
                        dx /= n;
                        dy /= n;
                    } else
                        dx = dy = 0;
                    req.attacker = d.attacker;
                    req.target = d.target;
                    req.item_id = w.object_id;
                    req.hand = right || hand355 ? 0u : 1u;
                    req.critical_hint = 0;
                    req.kind = kja_cb::kind(w.weapon_class);
                    req.location = KJA_CB_TORSO;
                    req.point = {ft.x + dx * .25f, ft.y + dy * .25f, ft.z + 1.1f};
                    req.ranged_family = 0;
                    req.source = KJA_ITEM_NONE;
                    const auto* te = kja_npc_core::snapshot_entity(st, d.target);
                    req.target_flags = te ? te->flags : 0;
                    req.target_weapon = te ? te->weapon_class : 0;
                    opt.incoming = kja_companion::direction(st, d.attacker, d.target) == 2;
                    opt.target_posed = d.target == st.player_id ||
                                       (kja_cb_native::enemy.owns_id && kja_cb_native::enemy.owns_id(d.target));
                    before = kja_cb_native::hp(t);
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            why = "actor_read_fault";
        }
    }
    if (!why) {
        cs.cancel_pending(req.target);
        const auto* cut_target = kja_npc_core::snapshot_entity(st, req.target);
        const auto& equipped = req.hand ? eq.left : eq.right;
        cut_body51 = kill364::resolve(req.target);
        cut_token = cs.death_token(req.target);
        have_cut_contact =
            cut_token && cut_target &&
            cs.capture_exchange_cut(d.event, req, equipped.weapon_class, cut_target->generation, cut_hit, cut_surface);
        d.own = true;
        kja_cb_native::featduel57_melee = fd57_feat(d.event);
        result = kja_cb_native::damage(req, st.area_id, fault, v, opt);
        kja_cb_native::featduel57_melee = 0;
        d.own = false;
        fd57_rolled(d.event, when, v, result, fault);
        if (fault) {
            cs.faulted = true;
            ++cs.state.faults;
            cs.state.flags = 0;
            why = "native_fault";
        } else if (!v.rolled || result < 0)
            why = "native_refused";
    }
    const bool hit = !why && v.result >= 1 && v.result <= 3;
    d.damage13p = hit ? int(v.damage) : 0;
    if (!why) {
        ++d.added;
        // ENEMY01 explains the HP drop (no unexplained-drop pain) and releases a killed slot the same frame, as for CB01
        // verdicts.
        kja_cb_event ev{};
        ev.attacker = req.attacker;
        ev.target = req.target;
        ev.hand = req.hand;
        ev.kind = req.kind;
        ev.item_id = req.item_id;
        ev.point = req.point;
        ev.host_epoch = st.host_epoch;
        const auto* te = kja_npc_core::snapshot_entity(st, d.target);
        ev.target_generation = te ? te->generation : 0;
        auto verdict = kja_cb::build_verdict(ev, st.host_epoch, cs.cursor.session, true, true, false, false, true,
                                             result, v, kja_cb::now());
        if (opt.incoming) verdict.flags |= KJA_CB_VF_INCOMING;
        uint32_t damager51 = KJA_ITEM_NONE;
        // Adopted starting contacts already own their CB01 receipt.
        if (have_cut_contact && kill364::current(cut_body51))
            cs.finish_exchange_cut(cut_hit, cut_surface, cut_token, before, v, result,
                                   (req.hand ? eq.left : eq.right).color);
        else if (!have_cut_contact && hit && result > 0 && v.damage > 0 && before > 0 && v.target_hp <= 0 &&
                 cut_token && cs.death_token(req.target) == cut_token && kill364::current(cut_body51) &&
                 cs.current_identity() && cs.death_observation(req.target, st.area_id, damager51) == 1 &&
                 damager51 == req.attacker && kja_dism13l::saber((req.hand ? eq.left : eq.right).weapon_class)) {
            log("DISMFIX01 exchange_refused event=%u target=%08x reason=no_preimpact_blade_receipt fallback=nearest_part",
                d.event, req.target);
            cs.present_exchange_nearest(req, (req.hand ? eq.left : eq.right).weapon_class, ev.target_generation,
                                        (req.hand ? eq.left : eq.right).color);
        }
        if (hit && before > 0 && v.target_hp <= 0) cs.poll_assist51(cs.cursor.session, req.target);
        if (kja_cb_native::enemy.verdict) kja_cb_native::enemy.verdict(verdict);
        if (hit && req.target == st.player_id && kja_lethality::after_in_hit)
            kja_lethality::after_in_hit(req.attacker, req.target, before, int(v.target_hp), int(v.damage));
        if (d.feedback && kja_fb::confirmed_feedback(true, false, result, v.rolled)) {
            kja_fb::Contact c{req.attacker,
                              req.target,
                              req.hand,
                              req.kind,
                              req.item_id,
                              (req.hand ? eq.left : eq.right).base_item,
                              ev.target_generation,
                              req.point,
                              int(v.result)};
            c.posed = opt.target_posed;
            c.slice = false;
            c.audio_token = d.event | 0x80000000u;
            kja_fb::runtime.play(c, st.area_id);
        }
    }
    if (why)
        log("DUELDMG13O exchange event=%u attacker=%08x target=%08x clip=%s contact_s=%.3f when=%s rolled=0 reason=%s native_hit=%u",
            d.event, d.attacker, d.target, d.clip, double(d.contact_s), when, why, hit_suppressed - hit_at_begin);
    else
        log("DUELDMG13O exchange event=%u attacker=%08x target=%08x clip=%s contact_s=%.3f when=%s at_ms=%.0f cursor=%.3f rolled=1 source=exchange dir=%s d20=%u bonus=%d def=%u result=%u hit=%d damage=%d hp_before=%d hp_after=%d native_hit=%u",
            d.event, d.attacker, d.target, d.clip, double(d.contact_s), when, dmg13o_ms(kja::now()),
            double(sides[0].cursor), opt.incoming ? "IN" : "OUT", unsigned(v.natural), int(v.bonus),
            unsigned(v.defense), unsigned(v.result), int(hit), hit ? int(v.damage) : 0, before, int(v.target_hp),
            hit_suppressed - hit_at_begin);
}
// tick_raw, after both sides sampled cleanly: the attack clip's cursor reached its contact moment.
void dmg13o_step() {
    auto& d = dmg13o;
    if (fd57_second(d.on && d.active && d.done && !d.deferred, d.event, sides[0].cursor)) {
        dmg13o_roll("flurry2");
        return;
    }
    if (!d.on || !d.active || d.done || d.deferred || !(d.contact_s > 0)) return;
    if (kja_dismloc13p::enabled && kja_dismloc13p::sample_exchange)
        kja_dismloc13p::sample_exchange(d.event, d.attacker, d.target);
    if (sides[0].cursor + .0005f >= d.contact_s) dmg13o_roll("contact");
}
// end: every exchange gets its one line. A complete exchange (or one past the contact) that has not rolled rolls on the
// next tick.
void dmg13o_end(const char* why, bool normal) {
    auto& d = dmg13o;
    if (!d.on || !d.active) return;
    d.active = false;
    strcpy_s(d.reason13p, why ? why : "unknown");
    if (d.done) {
        if (fd57_end(d.event, normal)) {
            d.done = false;
            d.deferred = true;
            d.when = "flurry2_end";
            return;
        }
        dmg13p_finish();
        return;
    }
    if (normal || (d.contact_s > 0 && sides[0].cursor + .0005f >= d.contact_s)) {
        d.deferred = true;
        d.when = normal ? "end_complete" : "end_past_contact";
        return;
    }
    d.done = true;
    log("DUELDMG13O exchange event=%u attacker=%08x target=%08x clip=%s contact_s=%.3f when=none rolled=0 reason=ended_before_contact.%s cursor=%.3f native_hit=%u",
        d.event, d.attacker, d.target, d.clip, double(d.contact_s), why ? why : "unknown", double(sides[0].cursor),
        hit_suppressed - hit_at_begin);
    dmg13p_finish();
}
// Top of tick_raw: a deferred roll (from end) runs here, in the game-update context.
void dmg13o_service() {
    auto& d = dmg13o;
    if (d.deferred && !d.done) {
        __try {
            dmg13o_roll(d.when);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            d.done = true;
            d.deferred = false;
            faulted = true;
            d.when = "native_exception";
        }
        dmg13p_finish();
    }
}
unsigned integer(const wchar_t* ini, const wchar_t* key, int def, int lo,
                 int hi); // defined below in duelfx02_native_v002.inl
void dmg13o_configure(const wchar_t* ini) {
    auto& d = dmg13o;
    d.on = integer(ini, L"dueldmg13o", 1, 0, 1) != 0;
    d.adopt_ms = integer(ini, L"dueldmg13o_adopt_ms", 150, 0, 500);
    d.feedback = integer(ini, L"dueldmg13o_feedback", 1, 0, 1) != 0;
    d.active = d.done = d.deferred = false;
    kja_cb_native::roll_observer = dmg13o_observe;
    log("DUELDMG13O config on=%d adopt_ms=%u feedback=%d contact=clip_hit_event(c2a1..c4a5) roll=kja_cb_native::damage once_per_exchange=1 native_hit_gate=kept",
        int(d.on), d.adopt_ms, int(d.feedback));
}
