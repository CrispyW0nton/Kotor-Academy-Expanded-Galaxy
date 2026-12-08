#pragma once
// A K2 mind-tricked enemy fights for the player while K2 keeps it turned. Included by beast_tame_native_TAME01_v001.h
// (before kja_tame_native::member, which asks member below first), so a turned creature rides the existing tamed-ally
// path end to end: companion_native::member -> CB01 Party flag -> ENEMY01 COMP01 ally grant with the creature's own
// ENEMY profile/body (actor_config / brain / follow slot 400 cm / no COMPANION13N rejoin), JA ally team, COMPAI13O
// targeting. Nothing here decides the turn: kja_mt_cast (K2) applies and removes it; this file only observes K2's own
// state (kja_mindtrick::turned) every [kja] mind_trick_cadence_ms on the game thread. Natives (all already used live by
// the bridge, called only on the game thread under SEH).
//   0x0051C100 GetCreatureByGameObjectID (kja_cb_native::creature), 0x005453C0 creature -> area, area +0x194/+0x198 object ids.
//   creature +0x90 area id, hp vtable (kja_cb_native::hp), 0x005476C0 CSWSObject::HasSpellEffect(this,int) (nat::has_spell_effect).
//   kja_cb_native::is_enemy (GetIsEnemy), creature +0x18 tag (kja_companion_native::tag), NWScript 580/581 Get/SetGlobalNumber
//   through the pinned stock handlers 0x67db70 / 0x691750 only (same gate as TAME01).
#include "../../protocol/kja_mindtrick_MINDTRICK13O_v001.h"
#include "testkit_native_TESTKIT01_v001.h"
namespace kja_mindtrick_native {
namespace mt = kja_mindtrick;
namespace mtn = kja_testkit_native;
inline bool enabled = true,
            turn = true; // [kja] mind_trick_ally (bridge ally path) / mind_trick_turn (kja_mt_cast via KJA_MT_OFF)
inline uint32_t cadence_ms = 200,
                flip_window_ms = 3000; // [kja] mind_trick_cadence_ms 50..1000 / mind_trick_flip_window_ms 0..10000
inline void (*logf)(const char*, ...) = nullptr;
inline mt::Set set;
inline mt::Flips flips;
inline uint32_t area = 0;
inline uint64_t next = 0, next_switch = 0;
inline int switch_seen = -2;
inline bool fault_logged = false;
inline bool member(uint32_t id) {
    return enabled && id && id != 0x7f000000u && set.has(id);
}
inline void configure(const wchar_t* ini, void (*log)(const char*, ...)) {
    logf = log;
    enabled = GetPrivateProfileIntW(L"kja", L"mind_trick_ally", 1, ini) != 0;
    turn = GetPrivateProfileIntW(L"kja", L"mind_trick_turn", 1, ini) != 0;
    int c = int(GetPrivateProfileIntW(L"kja", L"mind_trick_cadence_ms", 200, ini));
    cadence_ms = uint32_t(c < 50 ? 50 : c > 1000 ? 1000 : c);
    int w = int(GetPrivateProfileIntW(L"kja", L"mind_trick_flip_window_ms", 3000, ini));
    flip_window_ms = uint32_t(w < 0 ? 0 : w > 10000 ? 10000 : w);
    if (log)
        log("MINDTRICK13O config v001 ally=%d turn=%d cadence_ms=%u flip_window_ms=%u spells=181,200 cap=%u (kja_mt_cast: 10/15/20 s)",
            int(enabled), int(turn), cadence_ms, flip_window_ms, mt::MaxTurned);
}
inline bool has_spell(uintptr_t c, uint32_t spell) {
    return reinterpret_cast<int(__thiscall*)(uintptr_t, int)>(0x5476c0)(c, int(spell)) != 0;
}
inline void tag_of(uintptr_t c, char (&out)[32]) {
    out[0] = 0;
    __try {
        const char* t = c ? kja_cb_native::field<const char*>(c, 0x18) : nullptr;
        if (!t) return;
        for (unsigned i = 0; i < 31; ++i) {
            out[i] = t[i];
            out[i + 1] = 0;
            if (!t[i]) break;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out[0] = 0;
    }
}
// Raw K2 reads for one object id (called inside refresh_raw's SEH frame).
inline void observe_raw(uintptr_t srv, uint32_t id, uint32_t player, uint32_t ar, bool (*party)(uint32_t), mt::Obs& o) {
    o = mt::Obs{};
    o.id = id;
    const uintptr_t c = kja_cb_native::creature(srv, id);
    if (!c) return;
    o.exists = true;
    o.alive = kja_cb_native::hp(c) > 0;
    o.in_area = kja_cb_native::field<uint32_t>(c, 0x90) == ar;
    if (has_spell(c, mt::SpellConfusion))
        o.spell = mt::SpellConfusion;
    else if (has_spell(c, mt::SpellMindTrick))
        o.spell = mt::SpellMindTrick;
    o.effect = o.spell != 0;
    if (o.effect) {
        o.hostile = kja_cb_native::is_enemy(srv, id, player) || kja_cb_native::is_enemy(srv, player, id);
        o.party = party && party(id);
    }
}
inline void left(unsigned i, int why, uint64_t now) {
    const mt::Entry e = set.e[i];
    set.remove_at(i);
    if (why == mt::EffectGone || why == mt::HostileAgain) flips.arm(e.id, mt::ToEnemy, now + flip_window_ms);
    if (logf)
        logf("MINDTRICK13O expire id=%08x spell=%u reason=%s held_ms=%llu count=%u", e.id, e.spell,
             mt::reason_name(why), (unsigned long long)(now - e.since), set.n);
}
inline void joined(uintptr_t c, const mt::Obs& o, uint64_t now) {
    if (!set.add(o.id, o.spell, now)) {
        if (logf) logf("MINDTRICK13O overflow id=%08x spell=%u count=%u (stays K2-native)", o.id, o.spell, set.n);
        return;
    }
    flips.arm(o.id, mt::ToAlly, now + flip_window_ms);
    char tag[32]{};
    tag_of(c, tag);
    int hp = 0, hpm = 0;
    __try {
        hp = kja_cb_native::hp(c);
        hpm = kja_cb_native::hp(c, true);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        hp = hpm = 0;
    }
    if (logf)
        logf("MINDTRICK13O turn id=%08x spell=%u tag=%s hp=%d/%d area=%08x count=%u (ally until K2 ends the effect)",
             o.id, o.spell, tag, hp, hpm, area, set.n);
}
// Exact-EXE-gated idle game thread (root, next to kja_tame_native::refresh). POD SEH body.
inline void refresh_raw(uint32_t player, uint32_t ar, bool (*party)(uint32_t), uint64_t now) {
    __try {
        const uintptr_t srv = kja_cb_native::server(), a = srv ? kja_cb_native::creature(srv, player) : 0;
        const uintptr_t ap = a ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(a) : 0;
        if (!ap) return;
        const uintptr_t ids = kja_cb_native::field<uintptr_t>(ap, 0x194);
        const int n = kja_cb_native::field<int>(ap, 0x198);
        if (n < 0 || n > 65536 || (!ids && n)) return;
        for (int i = int(set.n) - 1; i >= 0; --i) {
            mt::Obs o{};
            observe_raw(srv, set.e[i].id, player, ar, party, o);
            if (!mt::turned(o)) left(unsigned(i), mt::why_left(o), now);
        }
        for (int i = 0; i < n; ++i) {
            const uint32_t id = kja_cb_native::field<uint32_t>(ids, unsigned(i) * 4);
            if (id == player || set.has(id)) continue;
            const uintptr_t c = kja_cb_native::creature(srv, id);
            if (!c) continue;
            if (kja_cb_native::field<uint32_t>(c, 0x90) != ar || kja_cb_native::hp(c) <= 0) continue;
            if (!has_spell(c, mt::SpellConfusion) && !has_spell(c, mt::SpellMindTrick)) continue; // cheap pre-filter
            mt::Obs o{};
            observe_raw(srv, id, player, ar, party, o);
            if (mt::turned(o)) joined(c, o, now);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (set.n && logf)
            logf("MINDTRICK13O refresh fault: %u turned allies dropped (they fight as K2 enemies again)", set.n);
        else if (!fault_logged && logf)
            logf("MINDTRICK13O refresh fault");
        fault_logged = true;
        set.clear();
        flips.clear();
    }
}
inline bool vm_number(const mtn::Vm& v, const char* name, int& out, bool write) {
    char b[33];
    mtn::ExoStr s{};
    mtn::copy_name(b, name, s);
    const int depth = mtn::depth(v);
    bool ok = false;
    __try {
        ok = (!write || mtn::push_int(v, out)) && mtn::push_string(v, &s) &&
             mtn::run(v, write ? 581 : 580, write ? 2 : 1) >= 0;
        if (ok && !write) ok = reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &out) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    mtn::restore(v, depth);
    return ok;
}
// kja_mt_cast reads KJA_MT_OFF (0 = turn, the default even without a bridge; 1 = stock k_sp1_generic Mind Trick /
// Confusion).
inline void sync_switch() {
    mtn::Vm v{};
    if (mtn::open(v) != mtn::Open::ok) return;
    const auto h = reinterpret_cast<const uintptr_t*>(v.table);
    if (h[580] != 0x67db70 || h[581] != 0x691750) return; // no dispatch through a foreign/unknown handler
    int cur = -1;
    if (!vm_number(v, "KJA_MT_OFF", cur, false)) return;
    const int want = turn ? 0 : 1;
    if (cur == want) {
        if (switch_seen != cur && logf) logf("MINDTRICK13O script_switch KJA_MT_OFF=%d turn=%d", cur, int(turn));
        switch_seen = cur;
        return;
    }
    int w = want;
    const bool ok = vm_number(v, "KJA_MT_OFF", w, true);
    int back = -1;
    vm_number(v, "KJA_MT_OFF", back, false);
    if (switch_seen != back && logf)
        logf("MINDTRICK13O script_switch KJA_MT_OFF old=%d want=%d now=%d write=%d%s", cur, want, back, int(ok),
             back != want ? " (globalcat.2da row KJA_MT_OFF missing: kja_mt_cast stays on)" : "");
    switch_seen = back;
}
// party(id): a real K2 party member (root passes the native party list). skip(id): disarm an armed ENEMY01 regrant
// backoff, true when it did (root passes kja_enemy::runtime.owner.backoff). Both may be null.
inline void refresh(uint32_t player, uint32_t ar, bool loading, bool paused, bool (*party)(uint32_t),
                    bool (*skip)(uint32_t)) {
    const uint64_t now = GetTickCount64();
    if (loading || ar != area) {
        if (set.n && logf)
            for (unsigned i = 0; i < set.n; ++i)
                logf("MINDTRICK13O expire id=%08x spell=%u reason=%s held_ms=%llu count=0", set.e[i].id, set.e[i].spell,
                     mt::reason_name(loading ? mt::Load : mt::Area), (unsigned long long)(now - set.e[i].since));
        set.clear();
        flips.clear();
        area = ar;
        next = 0;
        next_switch = 0;
    }
    if (loading || paused || player == 0x7f000000u || !ar) return;
    if (now >= next_switch) {
        next_switch = now + 2000;
        sync_switch();
    }
    if (!enabled) return;
    if (skip && flip_window_ms)
        flips.service(now, skip, [](const mt::Flip& x) {
            if (logf)
                logf("MINDTRICK13O backoff_skip id=%08x side=%s (regrant on the new side now)", x.id,
                     x.side == mt::ToAlly ? "ally" : "enemy");
        });
    if (now < next) return;
    next = now + cadence_ms;
    refresh_raw(player, ar, party, now);
}
}
