// KOTOR Critical Strike / Flurry / Power Attack exchanges in the JKA duel (saber and unarmed). Included INSIDE
// namespace duelfx02_native right after dueldmg_DUELDMG13O_v001.inl. Game thread only. Docstring:
// enemy53/featduel57_v001/patch_featduel57_v001.py.
namespace fd57 {
namespace tn = kja_testkit_native;
bool on = true;
unsigned chance = 40;
bool fam_on[3]{true, true, true}, k1 = false;
// family 0 Critical Strike (clip K 1), 1 Flurry (K 2), 2 Power Attack (K 3); tier base / Improved / Master (clip letter
// a / b / c)
constexpr uint16_t feats[3][3] = {{8, 19, 81}, {11, 91, 53}, {28, 17, 83}};
const char* const names[3] = {"critical_strike", "flurry", "power_attack"};
const char* const tiers[3] = {"base", "improved", "master"};
int def_crit = 5, def_flurry[3] = {2, 1, 0};
struct State {
    uint32_t event = 0, attacker = 0, target = 0;
    int fam = -1, tier = 0;
    uint16_t feat = 0;
    char atk[8]{}, par[8]{};
    float hit1 = 0, hit2 = 0;
    bool begun = false, second = false;
    int def = 0;
    unsigned rolls = 0;
};
State st{};
uint32_t rng = 0x9e3779b9u;
uint32_t next() {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}
// First / last "Hit" event (s) of each attack clip, K2 test copy models.
struct Hit {
    const char* n;
    float h1, h2;
};
const Hit hits[] = {
    {"f2a1a", 0.900f, 0.900f},  {"f2a1b", 0.933f, 0.933f},  {"f2a1c", 0.867f, 0.867f},  {"f2a2a", 0.200f, 0.800f},
    {"f2a2b", 0.967f, 0.967f},  {"f2a2c", 0.633f, 0.633f},  {"f2a3a", 0.867f, 0.867f},  {"f2a3b", 0.867f, 0.867f},
    {"f2a3c", 0.867f, 0.867f},  {"f3a1a", 0.900f, 0.900f},  {"f3a1b", 0.933f, 0.933f},  {"f3a1c", 0.867f, 0.867f},
    {"f3a2a", 0.200f, 0.767f},  {"f3a2b", 0.000f, 0.000f},  {"f3a2c", 0.233f, 0.800f},  {"f3a3a", 0.867f, 0.867f},
    {"f3a3b", 0.867f, 0.867f},  {"f3a3c", 0.867f, 0.867f},  {"f4a1a", 0.900f, 0.900f},  {"f4a1b", 0.867f, 0.867f},
    {"f4a1c", 0.867f, 0.867f},  {"f4a2a", 0.200f, 0.767f},  {"f4a2b", 0.167f, 0.967f},  {"f4a2c", 0.233f, 0.800f},
    {"f4a3a", 0.867f, 0.867f},  {"f4a3b", 0.833f, 0.833f},  {"f4a3c", 0.867f, 0.867f},  {"f10a1a", 0.900f, 0.900f},
    {"f10a1b", 0.933f, 0.933f}, {"f10a1c", 0.867f, 0.867f}, {"f10a2a", 0.833f, 0.833f}, {"f10a2b", 0.967f, 0.967f},
    {"f10a2c", 0.000f, 0.000f}, {"f10a3a", 0.833f, 0.833f}, {"f10a3b", 0.867f, 0.867f}, {"f10a3c", 0.833f, 0.833f}};
void hit_times(const char* clip, float& h1, float& h2) {
    h1 = h2 = 0;
    for (const auto& e : hits)
        if (!_stricmp(e.n, clip)) {
            h1 = e.h1;
            h2 = e.h2;
            return;
        }
}
// GetHasFeat (VM 285) with the MELEE02 pins, for any creature (KOTOR rules: whoever has the feat uses it).
bool has(uint32_t actor, uint16_t feat, bool& owned) {
    owned = false;
    tn::Vm v{};
    if (tn::open(v) != tn::Open::ok) return false;
    bool ok = false;
    __try {
        if (tn::depth(v) != 0) return false;
        if (reinterpret_cast<uintptr_t*>(v.table)[285] != 0x67e1b0 ||
            memcmp(reinterpret_cast<void*>(0x67e1b0), "\x55\x8b\xec\x83\xec\x2c\x89\x4d", 8) != 0)
            return false;
        int result = 0;
        if (tn::push_object(v, actor) && tn::push_int(v, int(feat)) && tn::run(v, 285, 2) == 0 &&
            kja_race_native::pop_int(v, result) && tn::depth(v) == 0) {
            owned = result != 0;
            ok = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return kja_race_native::finish_stack(v) && ok;
}
// ApplyEffectToObject(DURATION_TYPE_TEMPORARY, EffectACDecrease(value, AC_DODGE_BONUS, AC_VS_DAMAGE_TYPE_ALL), actor,
// seconds): VM 450 + 220 with the HK stun staging (command mode 1, OBJECT_SELF = the attacker).
bool defence(uint32_t actor, int value, float seconds) {
    if (value <= 0) return true;
    tn::Vm v{};
    if (tn::open(v) != tn::Open::ok) return false;
    uint32_t mode = 0, self = 0;
    bool staged = false, ok = false;
    __try {
        __try {
            const auto* t = reinterpret_cast<const uintptr_t*>(v.table);
            if (tn::depth(v) != 0 || t[450] < 0x401000 || t[450] >= 0x900000 || t[220] != 0x66d780 ||
                memcmp(reinterpret_cast<const void*>(0x66d780), "\x55\x8b\xec\x83\xec\x5c\x89\x4d", 8) ||
                memcmp(reinterpret_cast<const void*>(0x6fda00), "\x55\x8b\xec\x51\x89\x4d\xfc\x51", 8))
                return false;
            mode = tn::at<uint32_t>(v.cmds, 4);
            self = tn::at<uint32_t>(v.cmds, 8);
            staged = true;
            tn::at<uint32_t>(v.cmds, 4) = 1;
            tn::at<uint32_t>(v.cmds, 8) = actor;
            using PushFloat = int(__thiscall*)(uintptr_t, float);
            ok = reinterpret_cast<PushFloat>(0x6fda00)(v.vm, seconds) && tn::push_object(v, actor) &&
                 tn::push_int(v, 8199) && tn::push_int(v, 0) && tn::push_int(v, value) && tn::run(v, 450, 3) >= 0 &&
                 tn::push_int(v, 1) && tn::run(v, 220, 4) >= 0;
        } __finally {
            if (staged) {
                tn::at<uint32_t>(v.cmds, 4) = mode;
                tn::at<uint32_t>(v.cmds, 8) = self;
            }
            tn::restore(v, 0);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return ok;
}
bool adoptable(uint32_t a, uint32_t t) { // the DUELDMG13O adopt test, as dmg13o_begin will run it this tick
    const auto& d = dmg13o;
    if (!d.on) return false;
    const uint64_t now = kja::now(), win = kja::frequency() * d.adopt_ms / 1000;
    for (const auto& r : d.ring)
        if (r.qpc && r.attacker == a && r.target == t && r.qpc <= now && now - r.qpc <= win) return true;
    return false;
}
void skip(const char* why, uint32_t a, int fam) {
    log("FEATDUEL57 skip event=%u attacker=%08x target=%08x feat=%s reason=%s shape=%u", request.event, a,
        request.side[1].key.id, fam >= 0 ? names[fam] : "none", why, unsigned(request.side[0].shape));
}
// preflight(i): side 0 picks the feat (or nothing); side 1 takes the matching parry clip. Nullptr = the stock cNaV /
// cNpV pair.
const char* pick(unsigned i, uintptr_t gob) {
    if (i == 1) return st.event == request.event && st.fam >= 0 && !st.begun ? st.par : nullptr;
    st = {};
    if (!on || !chance || !dmg13o.on) return nullptr;
    const unsigned shape = unsigned(request.side[0].shape);
    if (shape != 2 && shape != 3 && shape != 4 && shape != 10) return nullptr;
    const uint32_t a = request.side[0].key.id, t = request.side[1].key.id;
    if (next() % 100u >= chance) return nullptr;
    int owned_tier[3]{-1, -1, -1}, pick[3]{};
    unsigned n = 0;
    for (int f = 0; f < 3; ++f) {
        if (!fam_on[f]) continue;
        for (int k = 0; k < 3; ++k) {
            bool o = false;
            if (has(a, feats[f][k], o) && o) owned_tier[f] = k;
        }
        if (owned_tier[f] >= 0) pick[n++] = f;
    }
    if (!n) return nullptr; // no feat: the stock exchange, nothing logged
    const int f = pick[next() % n];
    if (kja_echani_native::runtime.s.active) {
        skip("echani", a, f);
        return nullptr;
    }
    if (adoptable(a, t)) {
        skip("adopt", a, f);
        return nullptr;
    }
    Resolved r1{};
    if (!resolve(request.side[1].key, r1)) {
        skip("defender_resolve", a, f);
        return nullptr;
    }
    static const char letter[3] = {'a', 'b', 'c'};
    static const int order[3][3] = {{0, 1, 2}, {1, 2, 0}, {2, 1, 0}};
    for (int j = 0; j < 3; ++j) {
        const int k = order[owned_tier[f]][j];
        char atk[8]{}, pa[8]{};
        sprintf_s(atk, "f%ua%d%c", shape, f + 1, letter[k]);
        sprintf_s(pa, "f%up%d%c", shape, f + 1, letter[k]);
        if (!lookup(gob, atk) || !lookup(r1.gob, pa)) continue;
        st.event = request.event;
        st.attacker = a;
        st.target = t;
        st.fam = f;
        st.tier = owned_tier[f];
        st.feat = feats[f][owned_tier[f]];
        strcpy_s(st.atk, atk);
        strcpy_s(st.par, pa);
        float h1 = 0, h2 = 0;
        hit_times(atk, h1, h2);
        if (!(h1 > 0)) {
            h1 = .867f;
            h2 = 0;
        }
        st.hit1 = h1;
        st.hit2 = f == 1 ? (h2 > h1 + .1f ? h2 : std::min(h1 + .33f, 1.40f)) : 0.f;
        st.def = f == 0 ? def_crit : f == 1 ? def_flurry[owned_tier[f]] : 0;
        return st.atk;
    }
    skip("clip_missing", a, f);
    return nullptr;
}
// dmg13o_begin, after the clip's contact is set: a feat exchange rolls at the feat clip's Hit and pays its defence
// cost.
void begin(uint32_t event, float& contact) {
    kja_cb_native::featduel57_melee = 0;
    if (st.event != event || st.fam < 0 || st.begun || _stricmp(sides[0].clip, st.atk)) {
        st.fam = -1;
        return;
    }
    st.begun = true;
    st.second = st.fam == 1;
    st.rolls = 0;
    contact = st.hit1;
    const bool applied = defence(st.attacker, st.def, float(clip13o_s) + 3.f);
    log("FEATDUEL57 feat=%s id=%u tier=%s attacker=%08x target=%08x shape=%u clips=%s/%s def=-%d def_applied=%d hit_s=%.3f/%.3f chance=%u",
        names[st.fam], unsigned(st.feat), tiers[st.tier], st.attacker, st.target, unsigned(request.side[0].shape),
        st.atk, st.par, st.def, int(st.def > 0 && applied), double(st.hit1), double(st.hit2), chance);
}
uint16_t feat_now(uint32_t event) {
    return st.begun && st.fam >= 0 && st.event == event ? st.feat : uint16_t(0);
}
void rolled(uint32_t event, const char* when, const kja_cb::NativeVerdict& v, int result, bool fault) {
    if (!st.begun || st.fam < 0 || st.event != event) return;
    ++st.rolls;
    log("FEATDUEL57 roll event=%u feat=%u n=%u when=%s rolled=%d d20=%u bonus=%d def=%u result=%u hit=%d damage=%d fault=%d",
        event, unsigned(st.feat), st.rolls, when, int(v.rolled && result >= 0), unsigned(v.natural), int(v.bonus),
        unsigned(v.defense), unsigned(v.result), int(v.result >= 1 && v.result <= 3), int(v.damage), int(fault));
}
// Flurry: the extra attack at the clip's last Hit, after the first roll is done.
bool second_due(bool ready, uint32_t event, float cursor) {
    if (!ready || !st.second || !st.begun || st.event != event || cursor + .0005f < st.hit2) return false;
    st.second = false;
    return true;
}
bool end_exchange(uint32_t event, bool normal) {
    if (!st.second || !st.begun || st.event != event) return false;
    st.second = false;
    if (normal) return true;
    log("FEATDUEL57 flurry2 dropped event=%u reason=interrupted", event);
    return false;
}
void configure(const wchar_t* ini) {
    st = {};
    kja_cb_native::featduel57_melee = 0;
    on = integer(ini, L"featduel57", 1, 0, 1) != 0;
    chance = integer(ini, L"featduel57_chance", 40, 0, 100);
    fam_on[0] = integer(ini, L"featduel57_crit", 1, 0, 1) != 0;
    fam_on[1] = integer(ini, L"featduel57_flurry", 1, 0, 1) != 0;
    fam_on[2] = integer(ini, L"featduel57_power", 1, 0, 1) != 0;
    wchar_t c[16]{};
    GetPrivateProfileStringW(L"kja", L"campaign", L"k2", c, 16, ini);
    k1 = _wcsicmp(c, L"k1") == 0;
    def_crit = int(integer(ini, L"featduel57_def_crit", 5, 0, 20));
    def_flurry[0] = int(integer(ini, L"featduel57_def_flurry", k1 ? 4 : 2, 0, 20));
    def_flurry[1] = int(integer(ini, L"featduel57_def_flurry_improved", k1 ? 2 : 1, 0, 20));
    def_flurry[2] = int(integer(ini, L"featduel57_def_flurry_master", k1 ? 1 : 0, 0, 20));
    rng ^= uint32_t(kja::now());
    if (!rng) rng = 0x9e3779b9u;
    log("FEATDUEL57 config v001 enabled=%d chance=%u crit=%d flurry=%d power=%d campaign=%s def_crit=%d def_flurry=%d/%d/%d feats=8/19/81,11/91/53,28/17/83 clips=fNaKt/fNpKt",
        int(on), chance, int(fam_on[0]), int(fam_on[1]), int(fam_on[2]), k1 ? "k1" : "k2", def_crit, def_flurry[0],
        def_flurry[1], def_flurry[2]);
}
} // namespace fd57
const char* fd57_clip(unsigned i, uintptr_t gob) {
    return fd57::pick(i, gob);
}
void fd57_begin(uint32_t event, float& contact) {
    fd57::begin(event, contact);
}
uint16_t fd57_feat(uint32_t event) {
    return fd57::feat_now(event);
}
void fd57_rolled(uint32_t event, const char* when, const kja_cb::NativeVerdict& v, int result, bool fault) {
    fd57::rolled(event, when, v, result, fault);
}
bool fd57_second(bool ready, uint32_t event, float cursor) {
    return fd57::second_due(ready, event, cursor);
}
bool fd57_end(uint32_t event, bool normal) {
    return fd57::end_exchange(event, normal);
}
void fd57_configure(const wchar_t* ini) {
    fd57::configure(ini);
}
