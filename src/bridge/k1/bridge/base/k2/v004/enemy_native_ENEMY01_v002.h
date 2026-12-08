#pragma once
// (implementer K): native wrappers for owned creatures. Game thread only (the runtime checks the thread). Every
// function has its own SEH frame, re-resolves what it needs and keeps no pointer across frames. A structured exception
// sets `faulted` (ENEMY01 latches off in the runtime) and returns a neutral value. Retail EXE sha256 306f3cf9...
// (exact-EXE gate in bridge_v004.cpp). Tags: (C) code read (disassembly or retail bytes or live project code), (I)
// inferred. Names: disassembly tables/known_functions.tsv.
//   0x0051C100 CServerExoApp::GetCreatureByGameObjectID (C, kja_cb_native::creature)
//   0x00541080 CSWSObject::ClearAllActions(this,int) thiscall ret 4 (C decomp_0003.c:18044)
//   0x0057A560 CSWSCreature::SetCombatState(this,int,char,int) thiscall ret 0xC (C decomp_0003.c:49919)
//   0x0053F560 CSWSObject::FindQueuedActionById(this,ushort) thiscall ret 4, returns the node record or 0 (C decomp_0003.c:16764)
//   0x0058BBE0 CSWSCreature::HasEffectType(this,uint) thiscall ret 4: u16 at effect+8 (C decomp_0003.c:60267)
//   0x005476C0 CSWSObject::HasSpellEffect(this,int spell) thiscall ret 4: int at effect+0x1C (C decomp_0003.c:22044)
//   0x0058AE90 CSWSCreature::GetClientCreature(this) thiscall (C index.tsv)
//   0x00543F50 CSWSObject::SetPosition(this,vec*,int,int,int) thiscall ret 0x10 (C call shape decomp_0003.c:152)
//   0x00543F10 CSWSObject::SetOrientationVector(this,vec*) thiscall ret 4: copies to +0xA0, update bit 2 (C decomp_0003.c:19490)
//   0x0054BDC0 CSWSArea::FindNearbyValidPosition(this,vec*,float,pathfind*,int,vec* out) ret 0x14, 0 = failed (C decomp_0003.c:9513,13233)
//   0x006A4E00 CSWSCreatureStats::GetEffectiveTotalLevel(this,int) -> uint8 (C decomp_0005.c:63464)
//   0x006B83F0 CSWSCreatureStats::HasFeat(this,ushort) ret 4 (C VERT01 live use)
//   0x0057ECA0 CSWSCreature::CalculateMaxForcePoints(this), no stack args (C decomp_0003.c:52543)
//   0x006A5110 CSWSCreatureStats::GetArmorClassVersus(this,creature*,int touch) ret 8 (C design retail epilogue; diagnostics only)
//   class id byte stats+0xAB+i*0x28 (C decomp_0005.c:63408/74268 read it per class slot; meaning = classes.2da row is I)
//   client: cc+0x24 position, cc+0x30 orientation (C CSWCCreature::SetOrientation 0x007EF240 decomp_0007.c:79904).
//   cc+0x1E4 network target position and cc+0x1F0 its interpolation timer (C FUN_00768440 decomp_0007.c:10456.
//   timer 0 => SetPosition(target)), cc+0x1CC/+0x1D8 orientation targets read by FUN_00768610 (I: offsets C, contents I).
#include <windows.h>
#include <cmath>
#include "stun_native_STUN01_v001.h"
#include "force_power_status_FORCEPWR13J_v001.h"
#include "combat_native_CB01_v001.h"
#include "equipment_v001.h"
#include "../../protocol/kja_enemy03_ENEMY03_v001.h"
#include "../../protocol/kja_npc_core_ENEMY01_v002.h"
namespace kja_enemy_native {
using kja_cb_native::field;
inline bool faulted = false;
inline const char* fault_site = "";
inline uint32_t faults = 0;
inline void fail(const char* site) {
    faulted = true;
    fault_site = site;
    ++faults;
}
constexpr uint32_t OBJECT_INVALID = 0x7f000000u;

// SPEED01's retail-supported native movement factor, re-resolved per sample.
inline float movement_factor(uint32_t id) {
    __try {
        auto srv = kja_cb_native::server();
        auto c = srv ? kja_cb_native::creature(srv, id) : 0;
        if (!c) return 1.f;
        float f = reinterpret_cast<float(__thiscall*)(uintptr_t, int)>(0x576610)(c, 1);
        return std::isfinite(f) && f >= .125f && f <= 1.5f ? f : 1.f;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("movement_factor");
        return 1.f;
    }
}
struct Facts {
    bool valid = false;
    uint32_t area = OBJECT_INVALID;
    int hp = 0, max_hp = 0;
    int commandable = 0;
    uint32_t dialog_owner = 0;
    int combat_state = 0;
    kja_vec3 feet{};
    float yaw = 0.f;
    uint32_t head = kja_npc_core::HEAD_EMPTY;
    bool scripted_queue = false;
    uint32_t level = 1;
    int fp = 0, max_fp = 0;
    uint32_t form = 0;
    uint32_t last_damager = OBJECT_INVALID;
    float personal = 0.f;
};
inline uintptr_t creature(uint32_t id) {
    __try {
        const uintptr_t s = kja_cb_native::server();
        return s && id != OBJECT_INVALID ? kja_cb_native::creature(s, id) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("creature");
        return 0;
    }
}
// Action list embedded at c+0x100: internal=*(c+0x100); node=*internal; record=*(node+8); id=*record (C:
// GetLinkedListHeadData 0x00521060, FindQueuedActionById 0x0053F560, design 5.3).
inline uint32_t queue_head_raw(uintptr_t c) {
    const uintptr_t internal = field<uintptr_t>(c, 0x100);
    if (!internal) return kja_npc_core::HEAD_EMPTY;
    const uintptr_t node = *reinterpret_cast<uintptr_t*>(internal);
    if (!node) return kja_npc_core::HEAD_EMPTY;
    const uintptr_t record = *reinterpret_cast<uintptr_t*>(node + 8);
    if (!record) return kja_npc_core::HEAD_EMPTY;
    return *reinterpret_cast<uint32_t*>(record);
}
inline uint32_t queue_head(uintptr_t c) {
    __try {
        return c ? queue_head_raw(c) : kja_npc_core::HEAD_EMPTY;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("queue_head");
        return kja_npc_core::HEAD_EMPTY;
    }
}
inline bool queued(uintptr_t c, uint16_t action) {
    __try {
        return c && reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x53f560)(c, action) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("queued");
        return false;
    }
}
// Lifts a stuck script lock on a party member (the commandable field facts reads, CSWSObject +0xEC).
inline bool set_commandable(uint32_t id) {
    __try {
        const uintptr_t s = kja_cb_native::server();
        const uintptr_t c = s ? kja_cb_native::creature(s, id) : 0;
        if (!c) return false;
        field<int>(c, 0xec) = 1;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("set_commandable");
        return false;
    }
}
inline int fp_current_raw(uintptr_t stats) {
    return int(field<int16_t>(stats, 0x130)) + int(field<int16_t>(stats, 0x132));
}
// A party follower's finished-conversation dialog owner (scene_bridge_SCENESAFE01 follow58_owner_closed); read-only.
inline bool (*follow58_stale_owner)(uint32_t, uintptr_t, const Facts&) = nullptr;
// full=false skips the level/FP/max-FP calls (CalculateMaxForcePoints is ~1.6 KB of code): candidates use the light
// read.
inline bool facts(uint32_t id, Facts& f, bool full) {
    f = Facts{};
    __try {
        const uintptr_t s = kja_cb_native::server();
        const uintptr_t c = s ? kja_cb_native::creature(s, id) : 0;
        if (!c) return false;
        f.area = field<uint32_t>(c, 0x90);
        f.hp = kja_cb_native::hp(c);
        f.max_hp = kja_cb_native::hp(c, true);
        f.commandable = field<int>(c, 0xec);
        f.dialog_owner = field<uint32_t>(c, 0x54);
        f.combat_state = field<int>(c, 0x520);
        f.feet = field<kja_vec3>(c, 0x94);
        const kja_vec3 o = field<kja_vec3>(c, 0xa0);
        f.yaw = std::atan2(o.y, o.x);
        f.head = queue_head_raw(c);
        f.form = field<uint32_t>(c, 0x1110);
        f.last_damager = field<uint32_t>(c, 0x184);
        // AddDoCommandAction 0x5E1340 queues 0x25; RunActions 0x5D56B0 executes it. FindQueuedActionById walks the
        // complete queue. All are retail MATCH100; no new detour.
        f.scripted_queue = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x53f560)(c, 0x25) != 0;
        const uintptr_t pf = field<uintptr_t>(c, 0x380);
        if (pf) f.personal = field<float>(pf, 8); // ComputeSpellRange mirror (design 5.9)
        const uintptr_t stats = field<uintptr_t>(c, 0x1198);
        if (stats && full && f.hp > 0) {
            f.level = reinterpret_cast<uint8_t(__thiscall*)(uintptr_t, int)>(0x6a4e00)(stats, 0);
            f.fp = fp_current_raw(stats);
            f.max_fp = int(reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x57eca0)(c));
        }
        if (f.dialog_owner != OBJECT_INVALID && follow58_stale_owner && follow58_stale_owner(id, c, f))
            f.dialog_owner = OBJECT_INVALID;
        f.valid = true;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("facts");
        f.valid = false;
        return false;
    }
}
inline bool clear_actions(uintptr_t c) {
    __try {
        if (!c) return false;
        reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(0x541080)(c, 1);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("clear_actions");
        return false;
    }
}
inline bool set_combat(uintptr_t c, int state) {
    __try {
        if (!c) return false;
        reinterpret_cast<void(__thiscall*)(uintptr_t, int, char, int)>(0x57a560)(c, state, 0, 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("set_combat");
        return false;
    }
}
// L6 round flush: (c,0,0,0) runs ClearAttacks, RemoveAllActions and EndCombatRound(0) (which skips the end-round
// script), then (c,1,0,0) re-enters combat (+0x524=8000, +0x528=0) without battle cry or client call (C, design 5.2).
inline bool flush_round(uintptr_t c) {
    return set_combat(c, 0) && set_combat(c, 1);
}
inline bool hold_endround_timer(uintptr_t c, int ms) {
    __try {
        if (!c) return false;
        field<int>(c, 0x570) = ms;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("timer570");
        return false;
    }
}
inline bool has_effect_type(uintptr_t c, uint16_t type) {
    __try {
        return c && reinterpret_cast<int(__thiscall*)(uintptr_t, uint32_t)>(0x58bbe0)(c, type) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("has_effect_type");
        return false;
    }
}
inline uint32_t effects(uintptr_t c, const uint16_t* knock, int nk, const uint16_t* slow, int ns, const uint16_t* haste,
                        int nh, const uint16_t* helpless, int nhelp, const uint16_t* fear, int nfear) {
    uint32_t m = 0;
    for (int i = 0; i < nk; ++i)
        if (has_effect_type(c, knock[i])) m |= KJA_NPC_E_KNOCKDOWN;
    for (int i = 0; i < ns; ++i)
        if (has_effect_type(c, slow[i])) m |= KJA_NPC_E_SLOWED;
    for (int i = 0; i < nh; ++i)
        if (has_effect_type(c, haste[i])) m |= KJA_NPC_E_HASTED;
    uint32_t disable = 0;
    if (!kja_stun_native::read(c, helpless, nhelp, fear, nfear, disable)) {
        fail("STUN01 status");
        return 0;
    }
    m |= disable;
    m |= kja_forcepwr13::whirlwind_mask(c);
    return m;
}
inline bool has_spell_effect(uint32_t id, uint32_t spell) {
    __try {
        const uintptr_t c = creature(id);
        return c && reinterpret_cast<int(__thiscall*)(uintptr_t, int)>(0x5476c0)(c, int(spell)) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("has_spell_effect");
        return false;
    }
}
inline int fp_current(uintptr_t c) {
    __try {
        const uintptr_t st = c ? field<uintptr_t>(c, 0x1198) : 0;
        return st ? fp_current_raw(st) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("fp");
        return 0;
    }
}
inline bool has_feat(uintptr_t stats, uint16_t feat) {
    __try {
        return stats && reinterpret_cast<int(__thiscall*)(uintptr_t, uint16_t)>(0x6b83f0)(stats, feat) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("has_feat");
        return false;
    }
}
// Feats of interest only (saber tiers + VERT01 jump feats 101..103): no feat-list layout is assumed.
inline int feats(uint32_t id, const uint16_t* wanted, int nw, uint16_t* out, int cap) {
    int n = 0;
    __try {
        const uintptr_t c = creature(id);
        const uintptr_t st = c ? field<uintptr_t>(c, 0x1198) : 0;
        if (!st) return 0;
        for (int i = 0; i < nw && n < cap; ++i)
            if (reinterpret_cast<int(__thiscall*)(uintptr_t, uint16_t)>(0x6b83f0)(st, wanted[i])) out[n++] = wanted[i];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("feats");
        return 0;
    }
    return n;
}
inline int classes(uint32_t id, uint32_t* out, int cap) {
    int n = 0;
    __try {
        const uintptr_t c = creature(id);
        const uintptr_t st = c ? field<uintptr_t>(c, 0x1198) : 0;
        if (!st) return 0;
        const int count = field<uint8_t>(st, 0x8d);
        for (int i = 0; i < count && i < 8 && n < cap; ++i) out[n++] = field<uint8_t>(st, 0xab + i * 0x28);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("classes");
        return 0;
    }
    return n;
}
inline int level_of(uint32_t id) {
    __try {
        const uintptr_t c = creature(id);
        const uintptr_t st = c ? field<uintptr_t>(c, 0x1198) : 0;
        return st ? int(reinterpret_cast<uint8_t(__thiscall*)(uintptr_t, int)>(0x6a4e00)(st, 0)) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("level");
        return 0;
    }
}
inline int defense_vs(uint32_t id, uint32_t versus) {
    __try {
        const uintptr_t c = creature(id), v = creature(versus);
        const uintptr_t st = c ? field<uintptr_t>(c, 0x1198) : 0;
        return st && v ? reinterpret_cast<int(__thiscall*)(uintptr_t, uintptr_t, int)>(0x6a5110)(st, v, 0) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("defense");
        return 0;
    }
}
// THROWNATIVE's verified accessors (throw_native_THROWNATIVE_v001.h): known (HasSpell list 0, affordable 0) and
// castable class (known list 0x006A41C0 + cost 0x006B8F40).
inline bool knows_spell(uint32_t id, uint32_t spell) {
    __try {
        const uintptr_t c = creature(id);
        const uintptr_t st = c ? field<uintptr_t>(c, 0x1198) : 0;
        return st && kja_throw::stats_has_spell(st, spell, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("knows_spell");
        return false;
    }
}
inline int castable_class(uint32_t id, uint32_t spell) {
    __try {
        const uintptr_t c = creature(id);
        const uintptr_t st = c ? field<uintptr_t>(c, 0x1198) : 0;
        return st ? kja_throw::class_index(st, spell) : -1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("castable");
        return -1;
    }
}
inline uint32_t window_ms(uint32_t spell) {
    __try {
        return kja_throw::window_ms(spell);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("window");
        return 3600;
    }
}
// AddCastSpellActions 0x00565310 (thiscall, 18 dwords, ret 0x48). THROWNATIVE recipe: p16 (bInstantSpell) is ALWAYS 0;
// direct = p19 1 (cast action now) instead of 0 (combat-round entry). Returns the native result or -1 on a fault.
inline int add_cast(uint32_t caster, uint32_t spell, int cls, uint32_t target, bool direct) {
    __try {
        const uintptr_t c = creature(caster);
        if (!c) return 0;
        if (field<int>(c, 0x520) != 1) reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(0x563c90)(c, 1);
        using Add =
            int(__thiscall*)(uintptr_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, float, float, float, uint32_t,
                             uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
        return reinterpret_cast<Add>(0x565310)(c, spell, uint32_t(cls), 0, 0, 0, 0.f, 0.f, 0.f, target, 1, 0, 1, 0, 0,
                                               /*p16 instant*/ 0, 0xffffffffu, 0xffu, /*p19*/ direct ? 1u : 0u);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("add_cast");
        return -1;
    }
}
inline uintptr_t client_creature(uintptr_t c) {
    __try {
        return c ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x58ae90)(c) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("client_creature");
        return 0;
    }
}
// NPC body Gob: *(*(cc+0x68)+0xB8) (C: 0x00861150/0x00861240 read +0xB8; FLOURISH live log). Caller validates it.
inline uintptr_t gob_of(uintptr_t cc) {
    __try {
        if (!cc) return 0;
        const uintptr_t a = field<uintptr_t>(cc, 0x68);
        return a ? field<uintptr_t>(a, 0xb8) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    } // unreadable chain = no Gob this frame (not a fault)
}
inline kja_vec3 client_pos(uintptr_t cc) {
    __try {
        return cc ? field<kja_vec3>(cc, 0x24) : kja_vec3{NAN, NAN, NAN};
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return kja_vec3{NAN, NAN, NAN};
    }
}
inline bool write_server(uintptr_t c, const kja_vec3& feet, float yaw) {
    __try {
        if (!c) return false;
        kja_vec3 p = feet, d{std::cos(yaw), std::sin(yaw), 0.f};
        reinterpret_cast<void(__thiscall*)(uintptr_t, kja_vec3*, int, int, int)>(0x543f50)(c, &p, 1, 0, 1);
        reinterpret_cast<void(__thiscall*)(uintptr_t, kja_vec3*)>(0x543f10)(c, &d);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("write_server");
        return false;
    }
}
// Render-time re-application (the player takeover's direct-write pattern): K2's height snap ran since the commit.
inline bool write_server_raw(uintptr_t c, const kja_vec3& feet, float yaw) {
    __try {
        if (!c) return false;
        field<kja_vec3>(c, 0x94) = feet;
        field<kja_vec3>(c, 0xa0) = kja_vec3{std::cos(yaw), std::sin(yaw), 0.f};
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("write_server_raw");
        return false;
    }
}
inline bool write_client(uintptr_t cc, const kja_vec3& feet, float yaw) {
    __try {
        if (!cc) return false;
        const kja_vec3 d{std::cos(yaw), std::sin(yaw), 0.f};
        field<kja_vec3>(cc, 0x24) = feet;
        field<kja_vec3>(cc, 0x30) = d;
        field<kja_vec3>(cc, 0x1e4) = feet;
        field<uint32_t>(cc, 0x1f0) = 0;
        field<kja_vec3>(cc, 0x1cc) = d;
        field<kja_vec3>(cc, 0x1d8) = d;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("write_client");
        return false;
    }
}
inline bool write_gob(uintptr_t gob, const kja_vec3& feet, const float q[4]) {
    __try {
        if (!gob) return false;
        field<kja_vec3>(gob, 0xa4) = feet;
        memcpy(reinterpret_cast<void*>(gob + 0xb0), q, 16);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("write_gob");
        return false;
    }
}
inline bool read_byte(uintptr_t p, unsigned off, uint8_t& v) {
    __try {
        v = field<uint8_t>(p, off);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool write_byte(uintptr_t p, unsigned off, uint8_t v) {
    __try {
        *reinterpret_cast<volatile uint8_t*>(p + off) = v;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("write_byte");
        return false;
    }
}
// The NPC's client item for an equipment slot (0x10 right, 0x20 left): 0x0076E610(cc,slot) -> client item id ->
// 0x0073F530(client,id) (C for the player, bridge_v004.cpp saber block; I for NPC items until live step L2).
inline uintptr_t client_item(uintptr_t cc, int slot) {
    __try {
        if (!cc) return 0;
        const uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
        const uintptr_t cl = app ? field<uintptr_t>(app, 4) : 0;
        if (!cl) return 0;
        const uint32_t id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t, int)>(0x76e610)(cc, slot);
        return reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x73f530)(cl, id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("client_item");
        return 0;
    }
}
inline int item_powered(uintptr_t item) {
    __try {
        return item ? field<int>(item, 0x19c) : -1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
// ENEMY03 reuses BLASTER01's loaded GetBaseItem lookup (Override wins), under SEH.
inline bool melee_damage_flags(const kja_equipped_weapon& w, uint32_t& flags) {
    flags = 0;
    if (kja_enemy03::empty(w)) {
        flags = 1;
        return true;
    }
    __try {
        const uintptr_t rules = *reinterpret_cast<uintptr_t*>(0xa1b4d0);
        if (!rules) return false;
        const uintptr_t base = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x6d5200)(
            field<uintptr_t>(rules, 0x34), w.base_item);
        if (!base) return false;
        flags = field<uint32_t>(base, 0xc);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("ENEMY03 base damage flags");
        return false;
    }
}
inline bool loadout(uint32_t id, kja_loadout& out) {
    const uintptr_t c = creature(id);
    return c && kja_equip::read(c, id, out); // kja_equip::read has its own SEH
}
// Walkmesh height under p for creature id (VERT01 project recipe generalised to any creature, design 5.10).
inline bool walk_height(uint32_t id, const kja_vec3& p, float& z) {
    __try {
        const uintptr_t c = creature(id);
        if (!c) return false;
        const uintptr_t a = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(c);
        if (!a) return false;
        kja_vec3 q = p;
        int face = -1, room_index = -1;
        const uintptr_t room = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, const kja_vec3*, int*, int*)>(
            0x54b1d0)(a, &q, &face, &room_index);
        if (!room || face < 0 || room_index < 0) return false;
        uintptr_t hr = 0;
        int hint = room_index;
        const float h = reinterpret_cast<float(__thiscall*)(uintptr_t, const kja_vec3*, int, uintptr_t*, int*)>(
            0x54b130)(a, &q, 1, &hr, &hint);
        if (hr != room || !std::isfinite(h)) return false;
        z = h;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("walk_height");
        return false;
    }
}
// COMPFOLLOW01 checks the projected point before handing ownership back or moving the actor.
inline bool find_placement(uint32_t id, const kja_vec3& hint, float radius, kja_vec3& out) {
    __try {
        const uintptr_t c = creature(id);
        if (!c) return false;
        const uintptr_t a = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(c);
        if (!a) return false;
        const uintptr_t pf = field<uintptr_t>(c, 0x380);
        kja_vec3 in = hint;
        using Find = int(__thiscall*)(uintptr_t, kja_vec3*, float, uintptr_t, int, kja_vec3*);
        return reinterpret_cast<Find>(0x54bdc0)(a, &in, radius, pf, 1, &out) != 0 && kja_cb::finite(out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("find_placement");
        return false;
    }
}
// FindNearbyValidPosition(area,&hint,5.0,pathfind,1,&out) then SetPosition(c,&pos,1,1,0) + SetOrientationVector,
// exactly what 0x00538C50 does (C). Returns false (creature unchanged) when no position was found.
inline bool place(uint32_t id, const kja_vec3& hint, float yaw, bool search, kja_vec3& placed) {
    __try {
        const uintptr_t c = creature(id);
        if (!c) return false;
        kja_vec3 pos = hint;
        if (search && !find_placement(id, hint, 5.f, pos)) return false;
        kja_vec3 d{std::cos(yaw), std::sin(yaw), 0.f};
        reinterpret_cast<void(__thiscall*)(uintptr_t, kja_vec3*, int, int, int)>(0x543f50)(c, &pos, 1, 1, 0);
        reinterpret_cast<void(__thiscall*)(uintptr_t, kja_vec3*)>(0x543f10)(c, &d);
        placed = pos;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("place");
        return false;
    }
}
inline bool is_enemy(uint32_t target, uint32_t source) {
    __try {
        const uintptr_t s = kja_cb_native::server();
        return s && kja_cb_native::is_enemy(s, target, source);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("is_enemy");
        return false;
    }
}
} // namespace kja_enemy_native
