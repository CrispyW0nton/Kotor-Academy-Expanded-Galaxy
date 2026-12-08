// "using the bash live against the wall with the plasma torch or a melee weapon shouldn't initiate a scripted animation
// like that, it should just hurt the door until it opens without any scripted or locked movements." A JA melee swing
// that touches a locked door or bashable placeable (the DOORBASH01 contact ring, fed by DOOR08 brushes and BASH02
// proxies) now applies K2's own melee damage to that object DIRECTLY, in the frame the contact arrives: no target-menu
// Bash, no INT04 hold, no lease, no K2 walk-to, no K2 Bash animation, no camera hand-off, no round wait. The wheel's
// Bash entry (INT04, holstered) is unchanged and stays native.
//
// Native path [C: swkotor2 1.0.2, disassembly] = K2's own melee attack on an object, minus the action queue and the
// animation. CSWSCreature::DispatchWeaponAttack 0x6DACF0 resolves the target as GetGameObjectByGameObjectID 0x51C0A0 ->
// AsSWSObject (vtable +0x10) for creatures, doors (+0x18) and placeables (+0x48), then ResolveMeleeAttack 0x6DEA90
// runs, per attack, ResolveAttackRoll 0x6E0B10(target, forced, result) and, on a hit, ResolveDamage 0x6E1540(target, 0,
// 0); the damage reaches the object later as a type-38 CGameEffect (ScheduleMeleeImpactEvents 0x6E0650, AI event 5 ->
// CSWSDoor/CSWSPlaceable::EventHandler -> CSWSObject::ApplyEffect 0x544210(obj, effect, 0, 0)). Here, exactly as CB01's
// live creature path (combat_native_CB01_v001.h).
//   1. a short-lived CSWSCombatRound (ctor 0x58E230, ResetCombatAttackRecord 0x58CD80) replaces the player's round
//      (+0x10DC).
//   2. ResolveAttackRoll through kja_cb_gate::original (the KJA player-round gate never forces a miss here) with
//      forced=1, result=1 (the native forced-result branch: record +0x5C = 1 "hit"); [kja] bash_live_roll=1 rolls K2's
//      d20 instead (an object has no defense: AC is read only for creature targets, so only a natural 1 misses).
//   3. ResolveDamage(target,0,0) -> CSWSCreatureStats::GetDamageRoll 0x6ADEC0: weapon dice + STR + properties, then the
//      TARGET's immunity (+0xAC), resistance (+0xA8 = the hardness effect CSWSDoor/CSWSPlaceable::PostProcess install)
//      and reduction (+0xA4); for a door/placeable target and a weapon with DoorCutting (item +0x2DC, the plasma torch)
//      the damage becomes the target's max HP (vtable +0x98); an invulnerable target (+0xFC) or g_SuppressAttackDamage
//      gives 0.
//   4. the round is restored and destroyed BEFORE any effect runs a script; the record's 15 damage values are formatted
//      by CB01's kja_cb::format_damage (int 19 = 1: already mitigated, so CSWSEffectListHandler::OnApplyDamage 0x5959E0
//      does not reduce the hit twice) into a new type-38 effect (creator = the player) and applied to the re-resolved
//      object, with any on-hit effects the record produced (record +0x88/+0x8C), as CB01 does.
//   OnApplyDamage then does what K2 does for every bash: subtracts HP, shows K2's damage feedback to the player, queues the
//   object's OnDamaged script event, and at 0 HP applies the death effect (OnDeath script, door destroyed/opened, container
//   broken). XP is never awarded by the attack path (GiveXP 0x5FE0C0 has no combat caller); the 101PER Damaged Door's
//   "XP received" comes from scripts that still run.
// Creatures never (CB01 owns them). Not done (by design): the object's OnMeleeAttacked event (AI event 0xF carries a
// pointer into the attacker's live combat round, which here is a stack object) - a swing that does no damage shows
// "Bash - no damage" once per target instead. Because that event never fires here, an object WITH an OnMeleeAttacked
// script is refused (reason=melee_script, shown once: "Bash: holster and use the wheel"; the wheel's native Bash runs
// the script). Script name = the server object's CExoString {char*, len} at CSWSDoor +0x2A0 / CSWSPlaceable +0x31C [C:
// CSWSDoor::SaveToGFF 0x61BFE0 writes "OnMeleeAttacked" from this+7*8+0x268 (lea at 0x61C604);
// CSWSPlaceable::SavePlaceable
// 0x5F18C0 from this+0x31C]. The one exception is the documented 101PER case: a door whose script is a_plasmachk (it only barks
// for a weapon without DoorCutting) with a DoorCutting right-hand item (+0x2DC) still bashes live. Engaged-module
// objects this refuses [C, module files]: 106PER BlastDoor + 232TEL TelosDoorFirst (a_compdlg), 232TEL TelosDoor2 x8 +
// 351NAR ForceField1-7 + 504OND ffield_lower/upper (a_ffield_baodur), 302NAR SerrocoDoor01 (a_compdlg2), 101PER
// MedBayDoor without the torch. The gate runs with door_bash_lease forced on. Game thread only. Every K2 call is
// SEH-guarded; no engine pointer is kept across calls that can run scripts.
#pragma once
#include "shootbash_SHOOTBASH53_v001.h"
#include "bash03_BASH03_v001.h"          // kja_bash03 -> kja_doorbash, kja_int03/04, kja_cb
#include "combat_round_gate_CB01_v001.h" // kja_cb_gate::original: K2's ResolveAttackRoll without the KJA player-round gate
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace kja_bashlive {
namespace db = kja_doorbash;
using kja_int03::Kind;
using kja_int03::field;
using kja_int03::vcast;
using db::Why;
constexpr uint32_t none = kja_int03::none;

struct Config {
    bool enabled = false;
    bool roll =
        false; // [kja] bash_live_roll (0): 0 = every touching swing hits (forced-result branch); 1 = K2's d20 roll
    bool shot =
        true; // [kja] shoot_bash_live: a bolt on a lock applies the weapon's damage directly; 0 = each bolt starts K2's own Bash
};
inline Config cfg;
inline void (*report)(const char*, ...) = nullptr;
inline uint32_t mark_serial = 0;
inline bool mark_damage = false; // One per bolt that lands on a locked door / container (AIM13N overlay)
#define BASHLIVE_LOG(...)                                                                                              \
    do {                                                                                                               \
        if (::kja_bashlive::report) ::kja_bashlive::report(__VA_ARGS__);                                               \
    } while (0)

// pure ----
struct Facts {
    db::Facts base;
    bool invulnerable = false, sabering = false;
    char melee[17]{};
    bool door_cutting = false;
}; // OnMeleeAttacked script (lower case, "" = none); right-hand DoorCutting
inline bool melee_exempt(const Facts& f) {
    return f.base.kind == Kind::door && f.door_cutting && !strcmp(f.melee, "a_plasmachk");
} // 101PER
inline Why decide(const Facts& f, const db::Config& c) {
    const auto& b = f.base;
    if (!b.resolved) return Why::not_object;
    if (b.kind == Kind::creature) return Why::creature; // never a creature (JA combat stays CB01's)
    if (b.kind != Kind::door && b.kind != Kind::placeable) return Why::not_object;
    if (!b.same_area) return Why::other_area;
    if (!(b.dist <= c.reach_m)) return Why::out_of_reach;
    if (const Why p = db::precheck(b); p != Why::ok) return p;    // open / not locked / plot / area forbids bashing
    if (f.invulnerable) return Why::plot;                         // server +0xFC: native damage would be 0
    if (b.kind == Kind::door && f.sabering) return Why::saber;    // K2 offers Use Lightsaber for this door, not Bash
    if (f.melee[0] && !melee_exempt(f)) return Why::melee_script; // The script runs only through the wheel's Bash
    return Why::ok;
}
enum class Outcome : uint8_t { destroyed, opened, damaged, no_damage, missed };
inline const char* outcome_name(Outcome o) {
    static const char* n[] = {"destroyed", "opened", "damaged", "no_damage", "missed"};
    return n[unsigned(o)];
}
// before/after are DOORBASH01 samples of the server object (hp; door open state 0 closed, 1/2 open, 3 destroyed; gone =
// hp 0 state 3).
inline Outcome classify(const db::Sample& a, const db::Sample& b, bool hit) {
    if (!hit) return Outcome::missed;
    if (b.state == 3 || (b.hp <= 0 && a.hp > 0)) return Outcome::destroyed;
    if (b.state > 0 && b.state != a.state) return Outcome::opened;
    if (b.hp >= 0 && a.hp >= 0 && b.hp < a.hp) return Outcome::damaged;
    return Outcome::no_damage;
}
// native ----
// Retail ABI (swkotor2 1.0.2). Every member is a function K2 itself calls with a door/placeable target, or that CB01
// already calls live; the ABI table (stack arguments, ret N) is checked against the retail EXE and this DLL by
// tests_BASHLIVE01_v001.
struct Api {
    using RoundCtor = uintptr_t(__thiscall*)(uintptr_t,
                                             uintptr_t); // CSWSCombatRound::CSWSCombatRound(round, creature), ret 4
    using Plain = void(__thiscall*)(uintptr_t); // ResetCombatAttackRecord / ~CSWSCombatRound / ~CGameEffect, ret
    using Roll = void(__thiscall*)(uintptr_t, uintptr_t, int,
                                   int); // CSWSCreature::ResolveAttackRoll(target, forced, result), ret 0xC
    using Damage = void(__thiscall*)(uintptr_t, uintptr_t, int,
                                     int);    // CSWSCreature::ResolveDamage(target, scripted, amount), ret 0xC
    using New = uintptr_t(__cdecl*)(size_t);  // operator new
    using Delete = void(__cdecl*)(uintptr_t); // operator delete
    using EffectCtor = uintptr_t(__thiscall*)(uintptr_t, int);       // CGameEffect::CGameEffect(1), ret 4
    using SetCreator = void(__thiscall*)(uintptr_t, uint32_t);       // CGameEffect::SetCreator, ret 4
    using SetNum = void(__thiscall*)(uintptr_t, int);                // CGameEffect::SetNumIntegers, ret 4
    using SetInt = void(__thiscall*)(uintptr_t, int, int);           // CGameEffect::SetInteger, ret 8
    using Apply = void(__thiscall*)(uintptr_t, uintptr_t, int, int); // CSWSObject::ApplyEffect(effect, 0, 0), ret 0xC
    RoundCtor round_ctor = reinterpret_cast<RoundCtor>(0x58e230);
    Plain record_reset = reinterpret_cast<Plain>(0x58cd80);
    Plain round_dtor = reinterpret_cast<Plain>(0x58e520);
    Roll roll = nullptr; // null: kja_cb_gate::original when the CB01 gate is installed, else 0x6E0B10 itself
    Damage resolve_damage = reinterpret_cast<Damage>(0x6e1540);
    New op_new = reinterpret_cast<New>(0x919723);
    Delete op_delete = reinterpret_cast<Delete>(0x9196fd);
    EffectCtor effect_ctor = reinterpret_cast<EffectCtor>(0x5e4920);
    Plain effect_dtor = reinterpret_cast<Plain>(0x5e4ca0);
    SetCreator set_creator = reinterpret_cast<SetCreator>(0x5e5ea0);
    SetNum set_num = reinterpret_cast<SetNum>(0x5e4dd0);
    SetInt set_int = reinterpret_cast<SetInt>(0x5e4e80);
    Apply apply = reinterpret_cast<Apply>(0x544210);
};
inline Api api;
// Field offsets (retail; CB01 uses the same ones live).
constexpr unsigned cr_round = 0x10dc, cr_inventory = 0x1150, obj_area = 0x90, obj_invulnerable = 0xfc,
                   round_size = 0xb30, round_offhand = 0xac0, rec = 4, rec_target = 0xc, rec_ranged = 0x40,
                   rec_feat = 0x64, rec_result = 0x5c, rec_damage = 0x1c, rec_total = 0x38, rec_extra = 0x88,
                   rec_extra_n = 0x8c, rec_natural = 0xc1, item_door_saber = 0x2e0, slot_right = 0x10,
                   item_door_cut = 0x2dc, slot_srv_door = 0x18, slot_srv_placeable = 0x48, door_melee_script = 0x2a0,
                   placeable_melee_script = 0x31c;
inline Api::Roll roll_fn() {
    if (api.roll) return api.roll;
    return kja_cb_gate::original ? reinterpret_cast<Api::Roll>(kja_cb_gate::original)
                                 : reinterpret_cast<Api::Roll>(0x6e0b10);
}
struct Strike {
    int result = -1, natural = 0, total = 0, extras = 0;
    bool hit = false, forced = false, applied = false;
};
// The server object (AsSWSObject) for an id, only in the given area. Re-resolved before every call that can run
// scripts.
inline uintptr_t object_in(uint32_t id, uint32_t area) {
    const auto app = field<uintptr_t>(kja_int03::api.app_global, 0);
    const auto srv = app ? field<uintptr_t>(app, 8) : 0;
    if (!srv) return 0;
    const auto so = vcast(kja_int03::api.server_object(srv, id), kja_int03::slot_server_object);
    return so && field<uint32_t>(so, obj_area) == area ? so : 0;
}
inline void destroy_effect(uintptr_t e) {
    if (e) {
        api.effect_dtor(e);
        api.op_delete(e);
    }
}
inline uintptr_t make_effect(uint32_t creator, const kja_cb::DamageEffect& d) {
    const auto mem = api.op_new(0x8c);
    if (!mem) return 0;
    api.effect_ctor(mem, 1);
    field<uint16_t>(mem, 8) = 0x26;
    field<uint16_t>(mem, 10) =
        uint16_t(field<uint16_t>(mem, 10) & 0xfff8u); // type 38 damage, instant (ScheduleMeleeImpactEvents)
    api.set_creator(mem, creator);
    api.set_num(mem, 22);
    for (int i = 0; i < 22; ++i) api.set_int(mem, i, d.ints[i]);
    return mem;
}
// Returns 1 = hit and applied, 0 = K2's roll missed (bash_live_roll=1 only), -1 = rejected (gone, other area, dead, no
// effect).
__declspec(noinline) inline int strike_body(uint32_t pid, uint32_t target, uint32_t area, uint32_t hand, bool rolled,
                                            Strike& s) {
    const auto app = field<uintptr_t>(kja_int03::api.app_global, 0);
    const auto srv = app ? field<uintptr_t>(app, 8) : 0;
    if (!srv) return -1;
    const uintptr_t a = kja_int03::api.server_creature(srv, pid), t = object_in(target, area);
    if (!a || field<uint32_t>(a, 4) != pid || a == t || field<uint32_t>(a, obj_area) != area ||
        !kja_cb_native::attack_recipient(t, target, pid, area))
        return -1;
    alignas(8) unsigned char round[round_size]{};
    const uintptr_t r = reinterpret_cast<uintptr_t>(round), record = r + rec;
    const uintptr_t original = field<uintptr_t>(a, cr_round);
    bool constructed = false, switched = false;
    uintptr_t dmg = 0;
    uintptr_t extra[32]{};
    int extras = 0;
    s.forced = !rolled;
    __try {
        api.round_ctor(r, a);
        constructed = true;
        api.record_reset(record);
        field<uintptr_t>(a, cr_round) = r;
        switched = true;
        field<uint32_t>(r, round_offhand) = hand ? 1u : 0u;
        field<uint32_t>(record, rec_target) = target;
        field<uint32_t>(record, rec_ranged) = 0;
        field<uint16_t>(record, rec_feat) = 0;
        roll_fn()(a, t, rolled ? 0 : 1, rolled ? 0 : 1);
        s.result = field<uint8_t>(record, rec_result);
        s.natural = field<uint8_t>(record, rec_natural);
        s.hit = s.result >= 1 && s.result <= 3;
        if (s.hit) {
            api.resolve_damage(a, t, 0, 0);
            s.total = field<int16_t>(record, rec_total);
            kja_cb::DamageEffect formatted{};
            if (kja_cb::format_damage(reinterpret_cast<int16_t*>(record + rec_damage), s.total, formatted))
                dmg = make_effect(pid, formatted);
            const int count = field<int>(record, rec_extra_n);
            if (count >= 0 && count <= 32) {
                const auto list = field<uintptr_t>(record, rec_extra);
                for (int i = 0; i < count && list; ++i) {
                    extra[extras++] = field<uintptr_t>(list, unsigned(i) * 4);
                    field<uintptr_t>(list, unsigned(i) * 4) = 0;
                }
                field<int>(record, rec_extra_n) = 0;
            }
        }
    } __finally {
        if (switched) field<uintptr_t>(a, cr_round) = original;
        if (constructed) api.round_dtor(r);
    }
    s.extras = extras;
    if (!s.hit) {
        for (int i = 0; i < extras; ++i) destroy_effect(extra[i]);
        return 0;
    }
    if (!dmg) {
        for (int i = 0; i < extras; ++i) destroy_effect(extra[i]);
        return -1;
    }
    // Applying an effect can run scripts (OnDamaged is queued; OnDeath runs inside): re-resolve the object for every
    // effect.
    for (int i = -1; i < extras; ++i) {
        const uintptr_t e = i < 0 ? dmg : extra[i];
        const uintptr_t o = object_in(target, area);
        if (e && kja_cb_native::attack_recipient(o, target, pid, area)) {
            api.apply(o, e, 0, 0);
            if (i < 0) s.applied = true;
        } else {
            destroy_effect(e);
            if (i < 0) {
                for (int j = 0; j < extras; ++j) destroy_effect(extra[j]);
                return -1;
            }
        }
    }
    return s.applied ? 1 : -1;
}
inline int strike(uint32_t pid, uint32_t target, uint32_t area, uint32_t hand, bool rolled, Strike& s, bool& fault) {
    __try {
        return strike_body(pid, target, area, hand, rolled, s);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = true;
        return -1;
    }
}
// The plain facts, without any focus edge or menu rebuild, plus the server invulnerable flag and the right-hand
// DoorSabering property. A CExoString {char* text, int length} copied lower case (resref length, 16) into out; "" when
// unset.
inline void script_name(uintptr_t o, unsigned off, char* out, size_t cap) {
    out[0] = 0;
    const auto text = field<const char*>(o, off);
    const int len = field<int>(o, off + 4);
    if (!text || len <= 0) return;
    size_t i = 0;
    for (; i + 1 < cap && i < size_t(len) && text[i]; ++i) {
        const char c = text[i];
        out[i] = c >= 'A' && c <= 'Z' ? char(c + 32) : c;
    }
    out[i] = 0;
}
inline bool read_facts(const kja_int03::Native& n, uint32_t id, Facts& f) {
    f = Facts{};
    kja_int04::Choice unused;
    db::FocusSave save;
    if (!db::read_facts(n, id, f.base, unused, false, save)) return false;
    __try {
        const auto raw = kja_int03::api.server_object(n.srv, id);
        const auto so = vcast(raw, kja_int03::slot_server_object);
        f.invulnerable = so && field<int>(so, obj_invulnerable) != 0;
        if (f.base.kind == Kind::door) {
            const auto inv = field<uintptr_t>(n.player, cr_inventory);
            const auto item = inv ? kja_int04::api.item_in_slot(inv, slot_right) : 0;
            f.sabering = item && field<uint32_t>(item, item_door_saber) != 0;
            f.door_cutting = item && field<uint32_t>(item, item_door_cut) != 0;
            if (const auto sd = vcast(raw, slot_srv_door)) script_name(sd, door_melee_script, f.melee, sizeof f.melee);
        } else if (f.base.kind == Kind::placeable) {
            if (const auto sp = vcast(raw, slot_srv_placeable))
                script_name(sp, placeable_melee_script, f.melee, sizeof f.melee);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
struct Stats {
    unsigned contacts = 0, hits = 0, destroyed = 0, opened = 0, damaged = 0, no_damage = 0, missed = 0, refused = 0,
             cooldown = 0, rejected = 0, faults = 0, shown = 0, scripted = 0;
    uint32_t last = none;
    int last_damage = 0;
};
inline Stats stats;
inline db::ShownOnce once;
inline void show_no_damage(uint32_t target, uint64_t now) {
    if (!once.first(target, Why::ok)) return;
    _snprintf_s(db::banner.text, sizeof db::banner.text, _TRUNCATE, "Bash - no damage");
    db::banner.until = now + db::cfg.show_ms;
    ++stats.shown;
}
// One contact that passed DOORBASH01's gate.
inline void hit_object(const db::Contact& c, uint64_t now) {
    kja_int03::Native n;
    if (!kja_int03::native_safe(n)) {
        db::refuse(c, Why::native, 0, nullptr, now);
        ++stats.refused;
        return;
    }
    Facts f;
    if (!read_facts(n, c.object_id, f)) {
        ++stats.faults;
        db::refuse(c, Why::native, 0, nullptr, now);
        ++stats.refused;
        return;
    }
    const Why w = decide(f, db::cfg);
    if (w == Why::melee_script) {
        ++stats.scripted; // The script the live swing would skip.
        BASHLIVE_LOG(
            "BASHLIVE01 scripted obj=%08x kind=%s script=%s door_cutting=%d seq=%u swing=%u -> refused (holster and use the wheel)",
            c.object_id, kja_int03::kind_name(f.base.kind), f.melee, int(f.door_cutting), c.seq, c.swing);
    }
    if (w != Why::ok) {
        db::refuse(c, w, 0, &f.base, now);
        ++stats.refused;
        return;
    }
    db::Sample before;
    db::read_sample(n, c.object_id, f.base.kind, before);
    Strike s;
    bool fault = false;
    const int r = strike(n.pid, c.object_id, n.area, c.hand, cfg.roll, s, fault);
    if (r < 0) {
        if (fault)
            ++stats.faults;
        else
            ++stats.rejected;
        BASHLIVE_LOG("BASHLIVE01 contact obj=%08x weapon=%u action=%s kind=%s dist=%.2f result=%d seq=%u swing=%u",
                     c.object_id, c.weapon_class, fault ? "fault" : "rejected", kja_int03::kind_name(f.base.kind),
                     double(f.base.dist), s.result, c.seq, c.swing);
        return;
    }
    db::Sample after = before;
    {
        kja_int03::Native m;
        if (kja_int03::native_safe(m)) db::read_sample(m, c.object_id, f.base.kind, after);
    }
    const Outcome o = classify(before, after, r == 1);
    ++stats.hits;
    stats.last = c.object_id;
    stats.last_damage = s.total;
    switch (o) {
        case Outcome::destroyed: ++stats.destroyed; break;
        case Outcome::opened: ++stats.opened; break;
        case Outcome::damaged: ++stats.damaged; break;
        case Outcome::no_damage: ++stats.no_damage; break;
        case Outcome::missed: ++stats.missed; break;
    }
    BASHLIVE_LOG(
        "BASHLIVE01 hit obj=%08x kind=%s weapon=%u hand=%u dist=%.2f hp %d->%d state=%d->%d dmg=%d result=%d nat=%d forced=%d extras=%d "
        "outcome=%s seq=%u swing=%u",
        c.object_id, kja_int03::kind_name(f.base.kind), c.weapon_class, c.hand, double(f.base.dist), before.hp,
        after.hp, before.state, after.state, s.total, s.result, s.natural, int(s.forced), s.extras, outcome_name(o),
        c.seq, c.swing);
    if (o == Outcome::no_damage) show_no_damage(c.object_id, now);
}
// One blaster bolt that reached a locked door or container. The same direct damage as a live swing (K2's own damage
// roll for the weapon in the right hand against the object's hardness), with no reach limit and no prompt-line
// refusals: a bolt that strays onto an unlocked or open object is simply ignored.
inline void shot_object(const db::Contact& c, uint64_t now) {
    kja_int03::Native n;
    if (!kja_int03::native_safe(n)) {
        ++stats.refused;
        return;
    }
    Facts f;
    if (!read_facts(n, c.object_id, f)) {
        ++stats.faults;
        return;
    }
    f.base.dist = 0.f;
    const Why w = decide(f, db::cfg);
    if (w != Why::ok) {
        ++stats.refused;
        if (w != Why::not_locked && w != Why::open && once.first(c.object_id, w))
            BASHLIVE_LOG("SHOOTBASH53 refused obj=%08x kind=%s reason=%s", c.object_id,
                         kja_int03::kind_name(f.base.kind), db::why_name(w));
        return;
    }
    db::Sample before;
    db::read_sample(n, c.object_id, f.base.kind, before);
    Strike s;
    bool fault = false;
    const int r = strike(n.pid, c.object_id, n.area, 0, true, s, fault); // rolled: K2's own d20
    if (r < 0) {
        if (fault)
            ++stats.faults;
        else
            ++stats.rejected;
        BASHLIVE_LOG("SHOOTBASH53 hit obj=%08x action=%s result=%d", c.object_id, fault ? "fault" : "rejected",
                     s.result);
        return;
    }
    db::Sample after = before;
    {
        kja_int03::Native m;
        if (kja_int03::native_safe(m)) db::read_sample(m, c.object_id, f.base.kind, after);
    }
    const Outcome o = classify(before, after, r == 1);
    ++stats.hits;
    stats.last = c.object_id;
    stats.last_damage = s.total;
    mark_damage = o == Outcome::destroyed || o == Outcome::opened || o == Outcome::damaged;
    ++mark_serial;
    BASHLIVE_LOG(
        "SHOOTBASH53 hit obj=%08x kind=%s weapon=%u hp %d->%d state=%d->%d dmg=%d roll=%d result=%d outcome=%s",
        c.object_id, kja_int03::kind_name(f.base.kind), c.weapon_class, before.hp, after.hp, before.state, after.state,
        s.total, s.natural, s.result, outcome_name(o));
    if (o == Outcome::no_damage) show_no_damage(c.object_id, now);
}
// One ring contact (the frame loop body; tests call it directly). DOORBASH01's gate decides, with one difference: the
// per-target cooldown runs from the last swing that reached the object and is never restarted by a cooldown refusal.
inline Why on_contact(const db::Contact& c, db::Context x, uint64_t now) {
    x.busy = x.busy || db::pending.active;
    db::Config gc = db::cfg;
    gc.lease = true; // No lease here; door_bash_lease=0 must not turn live bash off
    const Why g = db::gate(c, x, gc, db::limiter);
    if (g == Why::duplicate || g == Why::stale) {
        ++db::stats.ignored;
        return g;
    }
    if (g == Why::cooldown) {
        db::limiter.any = true;
        db::limiter.last_swing = c.swing;
        ++stats.cooldown;
        ++stats.refused;
        db::refuse(c, g, 0, nullptr, now);
        return g;
    }
    db::limiter.note(c, now);
    if (g != Why::ok) {
        db::refuse(c, g, 0, nullptr, now);
        ++stats.refused;
        return g;
    }
    hit_object(c, now);
    return g;
}
// Replaces kja_bash03::doorbash_frame in the bridge. bash_live=0: that frame itself.
inline void melee_frame(const db::Frame& fr, unsigned clicks) {
    if (!cfg.enabled) {
        kja_bash03::doorbash_frame(fr, clicks);
        return;
    }
    const uint64_t now = fr.x.now_ms;
    kja_bash03::track(
        now, fr.x.scene); // a native Bash still pending from before (never started by a swing while bash_live=1)
    if (!db::cfg.enabled) return;
    auto& ch = db::channel;
    if (ch.data && ch.bad && !ch.writer) {
        const auto* m = ch.data;
        if (m->magic == KJA_DOORBASH_MAGIC && m->version == KJA_DOORBASH_VERSION &&
            m->total_size == sizeof(kja_doorbash_shared)) {
            ch.bad = false;
            ++db::stats.reopens;
        } else if (m->magic == 0) {
            ch.close();
            ch.bad = false;
            ++db::stats.reopens;
        }
    }
    if (!ch.open(false, now)) return;
    kja_doorbash_ja b;
    if (!ch.read(b)) return;
    if (b.producer != db::producer) {
        db::producer = b.producer;
        db::cursor = 0;
        db::limiter.reset(db::producer);
        DOORBASH_LOG("DOORBASH01 producer=%08x head=%u (JA session)", db::producer, b.head);
    }
    if (b.head == db::cursor) return;
    if (b.head - db::cursor > KJA_DOORBASH_RING) {
        db::stats.ignored += b.head - db::cursor - KJA_DOORBASH_RING;
        db::cursor = b.head - KJA_DOORBASH_RING;
    }
    while (db::cursor != b.head) {
        const kja_doorbash_contact& rc = b.contacts[db::cursor % KJA_DOORBASH_RING];
        ++db::cursor;
        if (rc.sequence != db::cursor) {
            ++db::stats.ignored;
            continue;
        }
        ++db::stats.contacts;
        ++stats.contacts;
        db::Contact c;
        c.seq = rc.sequence;
        c.swing = rc.swing;
        c.object_id = rc.object_id;
        c.kind = rc.kind;
        c.weapon_class = rc.weapon_class;
        c.item_id = rc.item_id;
        c.player_id = rc.player_id;
        c.hand = rc.hand;
        c.age_ms = fr.qpc_now >= rc.qpc ? (fr.qpc_now - rc.qpc) * 1000 / (fr.qpc_freq ? fr.qpc_freq : 1) : 0;
        on_contact(c, fr.x, now);
    }
}
inline void doorbash_frame(const db::Frame& fr, unsigned clicks) {
    const bool was_pending = db::pending.active;
    melee_frame(fr, clicks);

    const auto receipt = kja_shootbash53::relay.take();
    if (!receipt.hit.object || was_pending || db::pending.active || !kja_vfx::fresh(receipt.hit.qpc)) return;
    const uint64_t now = fr.x.now_ms;
    if (db::last_shot_start && now - db::last_shot_start < 250) return;

    db::Contact contact{};
    contact.seq = receipt.sequence;
    contact.object_id = receipt.hit.object;
    contact.player_id = receipt.player;
    contact.weapon_class = receipt.weapon;
    if (cfg.shot) { // The bolt itself hurts the lock; no Bash action, no hold
        db::Config gc = db::cfg;
        gc.lease = true;
        if (db::gate(contact, fr.x, gc, db::limiter, true) != Why::ok) return;
        db::last_shot_start = now;
        shot_object(contact, now);
        return;
    }
    if (db::gate(contact, fr.x, db::cfg, db::limiter, true) != Why::ok) return;
    const Kind kind = receipt.hit.kind == kja_vfx_hit::door ? Kind::door : Kind::placeable;
    db::handle(contact, now, kind, receipt.area);
    if (db::pending.active && db::pending.shot) {
        db::last_shot_start = now;
        db::last_shot_target = contact.object_id;
    }
}
inline void status() {
    BASHLIVE_LOG(
        "BASHLIVE01 v001 status enabled=%d roll=%d contacts=%u hits=%u destroyed=%u opened=%u damaged=%u no_damage=%u missed=%u "
        "refused=%u cooldown=%u rejected=%u faults=%u shown=%u last=%08x last_dmg=%d gate=%d scripted=%u",
        int(cfg.enabled), int(cfg.roll), stats.contacts, stats.hits, stats.destroyed, stats.opened, stats.damaged,
        stats.no_damage, stats.missed, stats.refused, stats.cooldown, stats.rejected, stats.faults, stats.shown,
        stats.last, stats.last_damage, int(kja_cb_gate::original != nullptr), stats.scripted);
}
}
