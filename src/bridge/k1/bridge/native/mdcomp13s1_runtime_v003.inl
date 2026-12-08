#include "mdcomp13s1_native_v001.inl"
namespace mdcomp13s1_game {
namespace S = kja_mdcomp13s1;
namespace P = kja_mdcomp13s1_policy;
namespace N = mdcomp13s1_native;
constexpr int Tab = 13; // Existing tabs and key compiler stay unchanged
bool configured = false, key_owned = false;
int selected = 0;
uint64_t difficulty_at = 0;
devcon_native::Position scope{};
uint32_t scope_epoch = 0;
void result(const std::string& text) {
    console02_result("MDCOMP13S1 " + text);
}
bool safe(devcon_native::Position& p) {
    const auto s = kja_script::read();
    return !S::quarantined && !strcmp(measured_exe_sha, EXPECTED_SHA) && GetCurrentThreadId() == game_thread &&
           !s.fault && !s.loading && !s.no_world && !s.party && !s.movie && !s.cutscene && !s.stunt &&
           !s.server_dialogue && !s.client_dialogue && !s.approach && devcon_native::idle() &&
           devcon_native::position(p) && p.valid;
}
void configure() {
    if (configured) return;
    configured = true;
    wchar_t ini[MAX_PATH]{};
    path(ini, L"kja_bridge.ini");
    S::orders = GetPrivateProfileIntW(L"kja", L"md13s1_companion_orders", 0, ini) != 0;
    S::difficulty = GetPrivateProfileIntW(L"kja", L"md13s1_difficulty", 0, ini) != 0;
    if (strcmp(measured_exe_sha, EXPECTED_SHA)) {
        S::orders = S::difficulty = false;
    }
    // The same native movement hook already used by COMP01. Failure disables orders, not a new hook bypass.
    if (S::orders && !kja_companion_move::install()) {
        S::orders = false;
        result("orders disabled: COMP01 movement preimage/install refused");
    }
    log("MDCOMP13S1 config orders=%d difficulty=%d defaults=0 source_candidate_no_native_compile", int(S::orders),
        int(S::difficulty));
}
bool owned(uint32_t id) {
    return kja_enemy::runtime.owner.find_owning(id) >= 0;
}
uint32_t generation(uint32_t id) {
    const auto& cb = combat_stream.state;
    for (uint32_t n = 0; n < cb.entity_count && n < KJA_CB_ENTITIES; ++n)
        if (kja_cb::valid(cb.entities[n]) && cb.entities[n].object_id == id) return cb.entities[n].generation;
    return 0;
}
bool current(const S::Entry& e, const devcon_native::Position& p) {
    if (e.generation && generation(e.id) != e.generation) return false;
    if (e.id == P::Invalid || e.id == p.actor || !e.identity || kja_enemy_native::creature(e.id) != e.identity ||
        !kja_companion_native::member(e.id))
        return false;
    kja_enemy_native::Facts f{};
    return kja_enemy_native::facts(e.id, f, false) && f.valid && f.area == p.area && f.hp > 0 && f.commandable &&
           !f.scripted_queue && f.dialog_owner == P::Invalid;
}
bool native_order(S::Entry& e, const kja_testkit_native::Vm& vm) {
    // Consumed before dispatch. Never retry a possibly partially applied native request.
    e.native_sent = true;
    if ((e.mode == P::Attack || e.mode == P::Follow) && !N::qualified(vm, e.mode == P::Attack ? 37 : 22)) return false;
    if (!kja_enemy_native::clear_actions(e.identity)) return false;
    if (e.mode == P::Hold || e.mode == P::Auto) return true;
    const N::Arg args[] = {N::o(e.mode == P::Attack ? S::target : S::leader), N::i(e.mode == P::Attack ? 0 : 1)};
    uint32_t ignored = 0;
    return N::call(vm, e.id, e.mode == P::Attack ? 37 : 22, args, 2, N::Ret::None, ignored);
}
bool hostile(uint32_t id, const devcon_native::Position& p) {
    kja_enemy_native::Facts f{};
    return id != P::Invalid && id != p.actor && !kja_companion_native::member(id) &&
           kja_enemy_native::facts(id, f, false) && f.valid && f.hp > 0 && f.area == p.area &&
           kja_enemy_native::is_enemy(id, p.actor);
}
bool target(const devcon_native::Position& p, const kja_testkit_native::Vm& vm, uint32_t& id, uint32_t& gen) {
    id = P::Invalid;
    gen = 0;
    if (!control.active) {
        const N::Arg arg[] = {N::o(p.actor)};
        if (!N::call(vm, p.actor, 316, arg, 1, N::Ret::Object, id)) return false;
        if (!hostile(id, p) && !N::call(vm, p.actor, 361, nullptr, 0, N::Ret::Object, id)) return false;
    }
    if (!hostile(id, p)) id = kja_target02::force_target();
    const auto& cb = combat_stream.state;
    auto generation = [&](uint32_t object) {
        for (uint32_t n = 0; n < cb.entity_count && n < KJA_CB_ENTITIES; ++n)
            if (kja_cb::valid(cb.entities[n]) && cb.entities[n].object_id == object) return cb.entities[n].generation;
        return 0u;
    };
    if (hostile(id, p)) {
        gen = generation(id);
        return !control.active || gen != 0;
    }
    // JKA's rendered view, same source as the existing Force/interaction aim. Original 12-degree, 25-m pick.
    if (control.active && shared) {
        kja_ja_block j{};
        if (kja::read(shared->ja, j) && kja::age_ms(j.qpc, kja::now(), kja::frequency()) <= KJA_STALE_MS) {
            const auto view = kja_cam03_pick::view(j);
            const float fx = view.cam_forward.x, fy = view.cam_forward.y;
            const float fl = std::sqrt(fx * fx + fy * fy);
            float best = .9781476f;
            for (uint32_t n = 0; fl > .01f && n < cb.entity_count && n < KJA_CB_ENTITIES; ++n) {
                const auto& e = cb.entities[n];
                if (!kja_cb::valid(e) || !hostile(e.object_id, p)) continue;
                const float dx = e.feet.x - j.feet_k2.x, dy = e.feet.y - j.feet_k2.y, d = std::sqrt(dx * dx + dy * dy);
                if (d < .01f || d > 25.f) continue;
                const float dot = (dx * fx + dy * fy) / (d * fl);
                if (dot > best) {
                    best = dot;
                    id = e.object_id;
                    gen = e.generation;
                }
            }
        }
    }
    return hostile(id, p) && (!control.active || gen != 0);
}
void menu() {
    if (!S::orders || !console02_active()) {
        result("orders disabled or CONSOLE02 unavailable");
        return;
    }
    if (!InterlockedCompareExchange(&devcon_open, 0, 0)) devcon_toggle(true);
    console02_changed_tab(Tab);
    selected = 0;
}
void tick() {
    configure();
    // Reserve F2 only after INPUT01 and persisted bindings have loaded. A remapped/occupied key is refused.
    if (S::orders && !key_owned && console02_active()) {
        static bool attempted = false;
        if (!attempted) {
            attempted = true;
            std::string why;
            if (console02_bindings[1].empty() && console02_binding_free(VK_F2, why) &&
                !spawnpick_scan(MapVirtualKeyW(VK_F2, MAPVK_VK_TO_VSC)) &&
                !(spawnui02 && spawnui02_hotkey && spawnui02_key == VK_F2)) {
                console02_bindings[1] = "orders";
                key_owned = true;
                log("MDCOMP13S1 key=F2 free=Action,Classic,GUI signature_unchanged=1");
            } else
                result("F2 not reserved: " + (why.empty() ? std::string("existing user console binding") : why) +
                       "; use orders menu");
        }
    }
    devcon_native::Position p{};
    if (!safe(p)) {
        S::armed = false;
        S::difficulty_raw = -1;
        const auto s = kja_script::read();
        if (s.fault || s.loading || s.no_world || s.party || s.movie || s.cutscene || s.stunt || s.server_dialogue ||
            s.client_dialogue || s.approach) {
            S::clear();
            scope = {};
        }
        return;
    }
    const auto ident = kja_enemy_native::creature(p.actor);
    if (!scope.valid || !console01_same(p, scope) || ident != S::leader_identity ||
        scope_epoch != combat_stream.state.host_epoch) {
        S::clear();
        scope = p;
        scope_epoch = combat_stream.state.host_epoch;
        S::leader = p.actor;
        S::area = p.area;
        S::leader_identity = ident;
    }
    S::armed = S::orders && ident != 0;
    if (S::target != P::Invalid &&
        (!hostile(S::target, p) || kja_enemy_native::creature(S::target) != S::target_identity ||
         (S::target_generation && generation(S::target) != S::target_generation))) {
        for (auto& e : S::entry)
            if (e.mode == P::Attack) e = {};
        S::target = P::Invalid;
        S::target_generation = 0;
        S::target_identity = 0;
    }
    kja_testkit_native::Vm vm{};
    const bool vmok = kja_testkit_native::open(vm) == kja_testkit_native::Open::ok;
    const uint64_t now = GetTickCount64();
    if (S::difficulty && now >= difficulty_at) {
        difficulty_at = now + 250;
        uint32_t raw = 0xffffffffu;
        const bool ok = vmok && N::call(vm, p.actor, 513, nullptr, 0, N::Ret::Int, raw) && raw <= 2;
        const int next = ok ? int(raw) : -1;
        if (next != S::difficulty_raw)
            log("MDCOMP13S1 difficulty source=K2_GetGameDifficulty raw=%d JA_skill=%d", next, next >= 0 ? next : 1);
        S::difficulty_raw = next;
    }
    for (auto& e : S::entry) {
        if (!current(e, p)) {
            e = {};
            continue;
        }
        if (!e.generation) e.generation = generation(e.id);
        if (e.mode == P::Follow) {
            kja_enemy_native::Facts me{}, pc{};
            if (kja_enemy_native::facts(e.id, me, false) && kja_enemy_native::facts(p.actor, pc, false)) {
                const float dx = me.feet.x - pc.feet.x, dy = me.feet.y - pc.feet.y, dz = me.feet.z - pc.feet.z;
                const float want = std::max(2.5f, float(kja_companion_native::formation_cm(e.id)) * .01f);
                if (dx * dx + dy * dy + dz * dz <= want * want) {
                    log("MDCOMP13S1 regroup complete id=%08x resume=party_AI", e.id);
                    e = {};
                    continue;
                }
            }
        }
        if (owned(e.id)) {
            e.native_sent = false;
            continue;
        }
        if (!e.native_sent && vmok && !native_order(e, vm)) {
            result("native order refused/partial; not retried id=" + std::to_string(e.id));
            e = {};
        }
    }
    if (S::quarantined) {
        S::clear();
        S::difficulty_raw = -1;
    }
}
bool execute(const std::string& text) {
    const auto p = kja_devcon::parse(text);
    if (p.words.empty()) return false;
    const auto word = kja_devcon::lower(p.words[0]);
    if (word == "help" && p.words.size() == 2 && kja_devcon::lower(p.words[1]) == "orders") {
        result(
            "orders [menu|attack|follow|regroup|hold|auto|status]; F2 quick menu when free; K2 solo/stay and scripted ownership take priority");
        return true;
    }
    if (word != "orders") return false;
    configure();
    if (!p.error.empty() || p.words.size() > 2) {
        result("usage: orders [menu|attack|follow|regroup|hold|auto|status]");
        return true;
    }
    const auto cmd = p.words.size() == 1 ? std::string("menu") : kja_devcon::lower(p.words[1]);
    if (cmd == "menu") {
        menu();
        return true;
    }
    if (cmd == "status") {
        result("orders=" + std::to_string(S::orders) + " armed=" + std::to_string(S::armed) +
               " difficulty_from_K2=" + std::to_string(S::difficulty_raw));
        for (const auto& e : S::entry)
            if (e.id != P::Invalid) result(std::to_string(e.id) + " " + P::name(e.mode));
        return true;
    }
    P::Mode mode = P::Auto;
    if (cmd == "attack")
        mode = P::Attack;
    else if (cmd == "follow" || cmd == "regroup")
        mode = P::Follow;
    else if (cmd == "hold")
        mode = P::Hold;
    else if (cmd != "auto") {
        result("unknown order; use help orders");
        return true;
    }
    tick();
    devcon_native::Position pos{};
    kja_testkit_native::Vm vm{};
    if (!S::orders || !S::armed || !safe(pos) || kja_testkit_native::open(vm) != kja_testkit_native::Open::ok) {
        result("refused: enabled orders, current party and stable idle K2 required");
        return true;
    }
    if ((mode == P::Attack || mode == P::Follow) && kja_companion_native::solo()) {
        result("refused: K2 solo/stay is active; turn it off in K2 first");
        return true;
    }
    uint32_t id = P::Invalid, gen = 0;
    if (mode == P::Attack && !target(pos, vm, id, gen)) {
        result("refused: no current hostile attack/selected/aim target");
        return true;
    }
    // Each order applies to this exact current party; previous per-member directives are replaced.
    for (auto& old : S::entry) old = {};
    S::target = id;
    S::target_generation = gen;
    S::target_identity = id == P::Invalid ? 0 : kja_enemy_native::creature(id);
    unsigned accepted = 0, refused = 0;
    for (int n = 1; n < 3; ++n) {
        S::Entry next{};
        next.id = kja_companion_native::member_raw(n);
        next.identity = kja_enemy_native::creature(next.id);
        next.generation = generation(next.id);
        next.mode = mode;
        if (!current(next, pos)) {
            S::entry[n - 1] = {};
            ++refused;
            continue;
        }
        if (mode == P::Attack && !kja_enemy_native::is_enemy(id, next.id)) {
            S::entry[n - 1] = {};
            ++refused;
            continue;
        }
        S::entry[n - 1] = next;
        auto& e = S::entry[n - 1];
        if (!owned(e.id) && !native_order(e, vm)) {
            e = {};
            ++refused;
            continue;
        }
        ++accepted;
        if (mode == P::Auto) e = {};
    }
    result(std::string("order=") + P::name(mode) + " accepted=" + std::to_string(accepted) +
           " refused=" + std::to_string(refused) + " target=" + std::to_string(id) + " rolls=K2");
    return true;
}
void choose(int n) {
    const char* commands[] = {"orders attack", "orders follow", "orders hold", "orders auto"};
    if (n >= 0 && n < 4) console02_queue(commands[n]);
}
bool message(UINT m, WPARAM wp, LPARAM lp) {
    if (console02_tab != Tab) return false;
    if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN) {
        if (wp == VK_UP)
            selected = (selected + 3) % 4;
        else if (wp == VK_DOWN)
            selected = (selected + 1) % 4;
        else if (wp == VK_RETURN && !(lp & (1L << 30)))
            choose(selected);
        else if (wp == VK_ESCAPE)
            devcon_toggle(false);
        return true;
    }
    return m == WM_CHAR || m == WM_SYSCHAR;
}
}
bool mdcomp13s1_execute(const std::string& s) {
    return mdcomp13s1_game::execute(s);
}
void mdcomp13s1_tick() {
    mdcomp13s1_game::tick();
}
void mdcomp13s1_choose(int n) {
    mdcomp13s1_game::choose(n);
}
bool mdcomp13s1_message(UINT m, WPARAM wp, LPARAM lp) {
    return mdcomp13s1_game::message(m, wp, lp);
}
