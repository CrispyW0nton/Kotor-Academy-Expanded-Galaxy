// Exact enrolled roles. The coordinator's fit receipt supplies the winning body and pair for each row. BHGEAR02
// supplies the live slot/feat witness.
struct CombatFit {
    const char* module;
    const char* utc;
    unsigned profile;
    char tag[32]{}, body[17]{}, idle[17]{}, thrust[17]{}, hook[32]{};
    char classicFlight[3][33]{};
    unsigned appearance = 65535;
    uint32_t abilities = 0;
    hc::TRS mount{};
};
constexpr uint32_t fitFlight = 32u;
constexpr unsigned extraFits = 32;
CombatFit combatFits[10 + extraFits] = {
    {"tar_m02ae", "hi144_bendak021", 3},   {"tat_m18ac", "bp_calo_ambush_2", 3}, {"tat_m18aa", "hi144j", 3},
    {"kja_foundry", "tm02_calo", 2},       {"kja_foundry", "br02_bendak", 2},    {"351nar", "zhugdogad1", 2},
    {"kja_foundry", "br03_mandalore", 2},  {"kja_foundry", "br03_flyer", 2},     {"kja_foundry", "br03_stealth", 2},
    {"kja_foundry", "br03_dxun_scout", 2},
};

char flyerModule[extraFits][17]{}, flyerUtc[extraFits][17]{};

void configureFlightRoster(const wchar_t* ini) {
    for (unsigned i = 0; i < extraFits; ++i) combatFits[10 + i] = {};
    wchar_t rows[4096]{};
    const auto count = GetPrivateProfileSectionW(L"bobaflight139_flyers", rows, 4096, ini);
    if (!count || count >= 4094) return;
    unsigned added = 0;
    for (const wchar_t* line = rows; *line && added < extraFits; line += wcslen(line) + 1) {
        wchar_t module[17]{}, utc[17]{}, tail = 0;
        unsigned profile = 0;
        if (swscanf_s(line, L"%16[a-zA-Z0-9_].%16[a-zA-Z0-9_]=%u%lc", module, 17u, utc, 17u, &profile, &tail, 1u) !=
                3 ||
            (profile != 2 && profile != 3))
            continue;
        auto& m = flyerModule[added];
        auto& u = flyerUtc[added];
        for (unsigned j = 0; j < 17; ++j) {
            m[j] = char(module[j]);
            u[j] = char(utc[j]);
        }
        bool duplicate = false;
        for (const auto& row : combatFits)
            if (row.module && row.profile == profile && !_stricmp(row.module, m) && !_stricmp(row.utc, u))
                duplicate = true;
        if (!duplicate) combatFits[10 + added++] = {m, u, profile};
    }
}

void configureCombatFits(const wchar_t* ini) {
    configureFlightRoster(ini);
    for (auto& row : combatFits) {
        if (!row.module) continue;
        row.tag[0] = 0;
        row.classicFlight[0][0] = 0;
        wchar_t key[48]{};
        char raw[256]{};
        wchar_t pending[256]{};
        swprintf_s(key, L"%hs.%hs", row.module, row.utc);
        const auto count = GetPrivateProfileStringW(L"bhabilclass02_fit", key, L"", pending, 256, ini);
        if (!count || count >= 255) continue;
        bool lexical = true;
        for (unsigned i = 0; i < count; ++i) {
            const auto c = pending[i];
            if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'_' ||
                  c == L',' || c == L'.' || c == L'-'))
                lexical = false;
            raw[i] = char(c);
        }
        unsigned app = 65535, abilities = 0;
        double x = 0., y = 0., z = 0.;
        char tail = 0;
        if (!lexical ||
            sscanf_s(raw, "%31[^,],%u,%16[^,],%16[^,],%16[^,],%31[^,],%u,%lf,%lf,%lf%c", row.tag, 32u, &app, row.body,
                     17u, row.idle, 17u, row.thrust, 17u, row.hook, 32u, &abilities, &x, &y, &z, &tail, 1u) != 10 ||
            app >= 65535 || !abilities || (abilities & ~(fitFlight | kja_bhkitbeta::abilities)) ||
            !(std::fabs(x) <= 1. && std::fabs(y) <= 1. && std::fabs(z) <= 1.)) {
            row.tag[0] = 0;
            continue;
        }
        row.appearance = app;
        row.abilities = abilities;
        row.mount = {{x, y, z}, {1, 0, 0, 0}};
        char clips[128]{}, extra = 0;
        wchar_t names[128]{};
        const auto nameCount = GetPrivateProfileStringW(L"bobaflight139_classic", key, L"", names, 128, ini);
        if (nameCount && nameCount < 127) {
            bool valid = true;
            for (unsigned i = 0; i < nameCount; ++i) {
                const auto c = names[i];
                if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'_' ||
                      c == L','))
                    valid = false;
                clips[i] = char(c);
            }
            if (!valid || sscanf_s(clips, "%32[^,],%32[^,],%32[^,]%c", row.classicFlight[0], 33u, row.classicFlight[1],
                                   33u, row.classicFlight[2], 33u, &extra, 1u) != 3)
                row.classicFlight[0][0] = 0;
        } else if (!nameCount && !_stricmp(row.body, "n_calonord")) {
            strcpy_s(row.classicFlight[0], "kja_cn_ignite");
            strcpy_s(row.classicFlight[1], "kja_cn_hover");
            strcpy_s(row.classicFlight[2], "kja_cn_land");
        }
    }
}

bool tarisFight(uint32_t id, uint32_t player, uintptr_t creature, bool ownedFlight = false) {
    if (!nat::is_enemy(id, player) || !nat::is_enemy(player, id)) return false;
    __try {
        const auto p = nat::field<kja_vec3>(creature, 0x94);
        if (!(p.x >= 186.f && p.x <= 214.f && p.y >= 88.46f && p.y <= 111.49f && p.z >= -.10f &&
              p.z <= (ownedFlight ? 6.f : .25f)))
            return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    kja_testkit_native::Vm vm{};
    int duel = -1;
    return kja_testkit_native::open(vm) == kja_testkit_native::Open::ok &&
           kja_sabergui_native::vm_get_number(vm, "Tar_Duel", duel) && duel == 6;
}

const CombatFit* companionFit(kja_enemy::Runtime& rt, unsigned i) {
    const auto& s = rt.slot[i];
    const auto& g = s.grant;
    if (companionkit181::identify(g.object_id) != companionkit181::Role::Mandalore ||
        !companionkit181::ai_owns(g.object_id) ||
        !companionkit181::ai(companionkit181::Role::Mandalore, g.object_id, rt.player,
                             kja_companion::ally(g) && kja_companion_native::member(g.object_id),
                             !rt.in.loading && rt.peer_fresh && rt.in.pose && s.active_echo && !s.transform_only &&
                                 rt.owner.slot[i].state == KJA_NPC_OWNED && g.generation && g.owner_epoch &&
                                 g.hp > 0) ||
        !betaActorSafe(rt, g.object_id, nat::creature(g.object_id)))
        return nullptr;
    const auto body = mdjet13s1::body_now(g.object_id);
    char model[33]{};
    if (!body || !hn::model_name(body, model)) return nullptr;
    // The fitted body is a presentation check. The party table already chose the role.
    static const CombatFit fits[] = {
        {"party",
         "p_mand",
         2,
         "Mand",
         "P_MandaloreBB",
         "hp151_bd_idle",
         "hp151_bd_thrust",
         "torsoupr_g",
         {},
         462,
         fitFlight | kja_bhkitbeta::flame | kja_bhkitbeta::rocket,
         {{0., -.167476918, .145925439}, {1., 0., 0., 0.}}},
        {"party",
         "p_mand",
         2,
         "Mand",
         "P_MandaloreBD",
         "hp151_bd_idle",
         "hp151_bd_thrust",
         "torsoupr_g",
         {},
         462,
         fitFlight | kja_bhkitbeta::flame | kja_bhkitbeta::rocket,
         {{0., -.167476918, .145925439}, {1., 0., 0., 0.}}},
    };
    for (const auto& fit : fits)
        if (!_stricmp(model, fit.body)) return &fit;
    return nullptr;
}

const CombatFit* combatFit(kja_enemy::Runtime& rt, unsigned i) {
    if (!betaEnabled || !bhgear02_host::enabled || bhgear02_host::fault || !rt.live() || !rt.in.pose ||
        !rt.nm_cfg.enabled || nat::faulted)
        return nullptr;
    if (const auto* fit = companionFit(rt, i)) return fit;
    const auto& s = rt.slot[i];
    const auto& g = s.grant;
    if (rt.owner.slot[i].state != KJA_NPC_OWNED || !s.active_echo || s.transform_only || !g.generation ||
        !g.owner_epoch || g.hp <= 0 || !rt.peer_fresh || g.object_id == rt.player || kja_companion::ally(g) ||
        kja_companion_native::member(g.object_id) || kja_tame_native::member(g.object_id) ||
        !nat::is_enemy(g.object_id, rt.player) || rt.suppression_slot02(g.object_id) != int(i))
        return nullptr;
    const auto c = nat::creature(g.object_id);
    if (!betaActorSafe(rt, g.object_id, c)) return nullptr;
    char tag[32]{}, body[33]{};
    kja_companion_native::tag(g.object_id, tag);
    if (!kja_dm01_k2::model_of(c, body)) return nullptr;
    const auto appearance = kja_dm01_k2::appearance_row(c);
    const CombatFit* match = nullptr;
    // A fit is a physical body/mount recipe. An exact authored placement resolves ambiguity. Other actors reuse
    // compatible geometry on live gear.
    bool ambiguous = false;
    for (const auto& row : combatFits) {
        if (!row.tag[0] || _stricmp(body, row.body) || !(row.abilities & fitFlight)) continue;
        if (row.appearance == unsigned(appearance) && !_stricmp(rt.module, row.module) && !_stricmp(tag, row.tag)) {
            match = &row;
            ambiguous = false;
            break;
        }
        if (match && (_stricmp(match->hook, row.hook) || _stricmp(match->idle, row.idle) ||
                      _stricmp(match->thrust, row.thrust) || match->mount.p.x != row.mount.p.x ||
                      match->mount.p.y != row.mount.p.y || match->mount.p.z != row.mount.p.z))
            ambiguous = true;
        if (!match) match = &row;
    }
    if (ambiguous) return nullptr;
    if (match && !_stricmp(rt.module, "tar_m02ae") && !_stricmp(tag, "bendakstar021")) {
        kja_calo::Status peer{};
        const kja_calo::Key key{rt.out.host_epoch, g.object_id, g.generation, g.owner_epoch};
        const bool ownedFlight = channel.data && packs[i].key.same(key) && kja_calo::read(channel.data->ja[i], peer) &&
                                 peer.key.same(key) && kja_calo::fresh(peer.qpc, kja::now(), kja::frequency()) &&
                                 (peer.pad & 1u);
        if (!tarisFight(g.object_id, rt.player, c, ownedFlight)) return nullptr;
    }
    return match;
}

uint32_t fitGear(const CombatFit& fit, uint32_t actor, uint32_t area, bool pack) {
    using namespace kja_bhkitbeta;
    bhgear02_host::Worn gear{};
    if (!bhgear02_host::sample(actor, area, gear, companionkit181::identify(actor) != companionkit181::Role::None))
        return 0;
    uint32_t worn = 0;
    if (gear.left == bhwire::Flame) worn |= flame;
    if (gear.right == bhwire::Rocket) worn |= rocket;
    if (gear.right == bhwire::Bolt) worn |= bolt;
    if (gear.left == 2 || gear.right == 2) worn |= hook;
    if (gear.belt == 1 && pack && kja_mandjet50::allowsInArea(actor, area)) worn |= fitFlight;
    if (!(fit.abilities & fitFlight)) worn &= fit.abilities;
    return worn | ((worn & hook) && gear.left == 2 ? leftHook : 0u);
}

bool samePackFit(const CombatFit& a, const CombatFit& b) {
    return hc::ieq(a.body, b.body) && hc::ieq(a.hook, b.hook) && hc::ieq(a.idle, b.idle) &&
           hc::ieq(a.thrust, b.thrust) && a.mount.p.x == b.mount.p.x && a.mount.p.y == b.mount.p.y &&
           a.mount.p.z == b.mount.p.z && a.mount.q.w == b.mount.q.w && a.mount.q.x == b.mount.q.x &&
           a.mount.q.y == b.mount.q.y && a.mount.q.z == b.mount.q.z;
}

hc::Socket packSocket(const CombatFit& fit) {
    hc::Socket socket{};
    socket.ok = true;
    socket.hook = fit.hook;
    socket.trs = fit.mount;
    return socket;
}

packstall241::Disposition genericPack(kja_enemy::Runtime& rt, unsigned i, const CombatFit& fit, Pack& p, uint64_t stamp,
                                      uint64_t frequency, kja_calo::Host& host) {
    using packstall241::Disposition;
    if (!(fit.abilities & fitFlight) || !(fitGear(fit, rt.slot[i].grant.object_id, rt.area, true) & fitFlight) ||
        !native_enabled || !hn::guard())
        return Disposition::absent;
    const auto& s = rt.slot[i];
    const auto& g = s.grant;
    const kja_calo::Key key{rt.out.host_epoch, g.object_id, g.generation, g.owner_epoch};
    const bool ownerChanged = !p.key.same(key) || p.area != rt.area;
    const bool fitChanged = p.fit && p.fit != &fit && !samePackFit(*p.fit, fit);
    if (p.body && fitChanged) {
        const auto display = p.display;
        clear(p, true, "native_fit_changed");
        p.display = display;
    }
    if (ownerChanged || p.displayOnly) {
        markPackReady(p, false);
        resetPackCombat(p);
        if (p.body)
            log("PACKVIS242 join actor=%08x area=%08x belt=%08x slot=%u gen=%u epoch=%u child=%p", key.id, rt.area,
                p.display.beltId, i, key.generation, key.epoch, reinterpret_cast<void*>(p.registry.rec[0].child));
    }
    p.displayOnly = false;

    const auto body = packBody(mdjet13s1::body_now(g.object_id));
    // A missing client root/scene is a blocked sample. Keep only the record; no native write can take place until a
    // current body is witnessed again.
    if (!body.valid()) {
        ++packstall241::counts.parked;
        return Disposition::parked;
    }
    char model[33]{};
    if (!hn::model_name(body.gob, model) || _stricmp(model, fit.body)) return Disposition::absent;
    const bool newBody = !body.same(p.identity);
    p.key = key;
    p.area = rt.area;
    p.gear = g.loadout_revision;
    p.fit = &fit;
    p.mount = fit.mount;
    if (newBody) {
        rebuildPackBody(p, body);
        packEvent(p, "identity", "live_body", model, fit.hook, false);
    }
    kja_calo::Status peer{};
    const bool fresh = channel.data && kja_calo::read(channel.data->ja[i], peer) &&
                       kja_calo::fresh(peer.qpc, stamp, frequency) && peer.key.same(key);
    const bool holding = kja_stun::held(s.effects.mask) || (s.status.flags & (KJA_NPC_S_KNOCKDOWN | KJA_NPC_S_HELD));
    const bool flight = fresh && !holding && (peer.pad & 1u);
    const bool power = flight && (peer.pad & 2u);
    if (holding) ++packstall241::counts.held;
    if (!bindPack(p, packSocket(fit), fit.idle, fit.thrust, power)) return Disposition::parked;
    p.lastFeet = s.feet;
    const auto cue = bobaflight139::flightCue(peer.pad);
    if (flight && cue) p.lastCue = cue;
    setThrust(p, power);
    if (newBody)
        log("BHABILCLASS02 jet grant module=%s actor=%08x gen=%u epoch=%u model=%s", rt.module, g.object_id,
            g.generation, g.owner_epoch, model);
    if (flight && cue && p.cueAck != cue && rt.nm_slot < 0 && !rt.devices08.pending.active &&
        sound("k18_click", s.feet))
        p.cueAck = cue;
    if (flight) host.cueAck = p.cueAck;
    return holding ? Disposition::parked : Disposition::ready;
}
