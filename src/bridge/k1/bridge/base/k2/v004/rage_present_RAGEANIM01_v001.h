#pragma once
// K2 facts:
//  - feat.2da 231/232/233 WOOKIEE_RAGE_I..III (the KJA creator gives every Wookiee PC row feats 95 + 231,
//    c4_wookiee_rules_v020.h). CSWCCreature::AppendFeatE7ToE9SpellAction 0x00779E00 (from AppendCategory3Actions
//    0x00779510 = quick-slot group 0 of BuildCreatureActionListByCategory 0x0077E650) adds the highest one as
//    spells.2da 271/272/273
//    (entry id spell|0x20000000); ExecuteSpellMenuAction sends 0x10F..0x111 as a class-0 self cast (key 2 in JKA mode).
//  - spells.2da 271-273: castanim "fury", casttime 1330, impact k_sp1_generic = the Force Fury I-III effect (STR
//    +2/+4/+6, saves, VP per level, extra attacks for II/III, 30/45/60 s; k_inc_force.nss case
//    FORCE_POWER_WOOKIEE_RAGE_*).
//  - CSWSCreature::AIActionCastSpell 0x005B96F0 (spell id = action +0x38): castanim 10 (fury) -> SetAnimationState
//    (server vtable +0x7C) 0x28AE for the cast window; the state lands at server creature +0xD8 (ITEMANIM02).
//    CSWCAnimBase::ResolveAnimationRow 0x00863650: 0x28AE -> animations.2da row 461 "forcerage" (Perform_Force_Rage,
//    fireforget).
//  - Every Wookiee body (kja_w2m_* -> S_Female02, kja_w2f_* -> S_Female03, N_WookieM/F, P_Hanharr) and N_DarthSion
//    inherit "forcerage" (1.6667 s, transition 0.25) from S_Male02: there is no Wookiee-only roar clip.
//  - Sion: SION01 kja_si_rev = retail k_sion_ud: Wait 1 / ActionPlayAnimation(ANIMATION_LOOPING_RAGE = 41, 1, 1.5) /
//    Wait 2, heal at +2.5 s; ExecuteCommandActionPlayAnimation 0x0068DB00 maps 41 (case 0x29) to the same 0x28AE.
// Why nothing shows in JKA mode:
//  1 Player: the cast itself runs natively (round action 0x0F; K2 applies the effect), but the JA pose stream keeps writing every
//    mapped Part at blend 1. The only native-clip yields are the X flourish, the native saber throw, IT02 item holds and
//    (Lightning castout* upper body only). The client also drains fire-and-forget states only while its current
//    animation loops (ITEMANIM02 / FLOURISH02), so K2 may not start "forcerage" on the body at all.
//  2 Wookiee Rage is Excluded in kja_force_map_FP02 (no JA power, no FP02 event); INPUT02 / HUD03 never see it.
//  3 Sion: sion_arena_native_SION01_v001.h treats plcaa AND kja_foundry as arenas, but the shipped kja_si_rev.ncs accepts
//    GetModuleFileName=="plcaa" only. In the Foundry (FOUNDRY02 roster) the revival never runs: ENEMY01 releases him at
//    1 HP (Min1HP), revive re-runs the no-op script on every grant pass, and he neither roars nor heals
//    this feature accepts both modules).
// Fix (this file):
//  - Player: while the player's server creature is in state 0x28AE with a Wookiee Rage cast (271-273) at the head of
//    its action queue, play the mapped row on the K2 body as a 0x4B priority one-shot (the ITEMANIM02 recipe),
//    crossfade the JA pose out over in_ms once the run is evaluated, hold, and crossfade back over the clip's last
//    out_ms (clip time, so a pause freezes it). JA keys and mouse buttons are withheld and the root yaw is latched
//    while K2's clip shows (FLOURISH04 rules). Third person only. Force Fury (164-166) keeps JA's FP_RAGE presentation.
//  - Sion: SION01 revive arms a watch; when his server state becomes 0x28AE (the retail rage action) and K2 has not
//    started the clip itself within grace_ms, the same one-shot is submitted on his (released, native) body.
//    Presentation only: no server state, action queue, effect or AI flag is touched, so the retail timing (heal +2.5 s,
//    resume +4.5 s) is kept, and one submission per revival with bounded repairs cannot loop.
// [kja] rage_anim=0 restores h26e behaviour exactly (nothing read or played); rage_anim_npc=0 keeps only the player
// half; rage_anim_in_ms / rage_anim_out_ms (150 / 250) tune the crossfade.
#include <cstdint>
#include <cstring>
#include <cmath>
#include <algorithm>

namespace kja_rageanim {
// pure policy (no Win32, no engine address; the offline check compiles this half with KJA_RAGEANIM01_OFFLINE) ----------
constexpr uint32_t rage_state =
    0x28aeu; // server SetAnimationState id; ResolveAnimationRow -> animations.2da 461 "forcerage"
constexpr uint32_t cast_opcode = 0x0fu; // action-queue opcode of a spell cast (CM01 combat_action)
constexpr unsigned run_flags = 0x4bu; // Gob::PlayAnimation: 01 one-shot, 02 no native transition, 08 priority, 40 fresh
inline bool rage_spell(uint32_t s) {
    return s >= 271u && s <= 273u;
} // spells.2da WOOKIEE_RAGE_I..III
enum Phase : int { idle = 0, pending = 1, blend_in = 2, hold = 3, blend_out = 4, tail = 5 };
inline const char* phase_name(int p) {
    static const char* n[] = {"idle", "pending", "in", "hold", "out", "tail"};
    return p >= 0 && p < 6 ? n[p] : "?";
}
struct Config {
    bool enabled = true, npc = true;
    float in_s = .15f, out_s = .25f;
    unsigned confirm_ms = 350, grace_ms = 250, watch_ms = 8000, max_repairs = 6;
};
inline float smooth(float x) {
    if (!(x > 0.f)) return 0.f;
    if (x >= 1.f) return 1.f;
    return x * x * (3.f - 2.f * x);
}
// K2 share of the body for a one-shot of length L whose run was first seen evaluated at cursor c0, now at cursor c
// (clip seconds).
inline float k2_share(float c, float c0, float L, const Config& cfg) {
    if (!std::isfinite(c) || !std::isfinite(c0) || !std::isfinite(L) || L <= 0.f) return 0.f;
    const float in = cfg.in_s > 0.f ? smooth((c - c0) / cfg.in_s) : 1.f;
    const float out_start = L - cfg.out_s;
    const float out = c < out_start ? 0.f : (cfg.out_s > 0.f ? smooth((c - out_start) / cfg.out_s) : 1.f);
    return (std::min)((std::max)((std::min)(in, 1.f - out), 0.f), 1.f);
}
inline int phase_at(float c, float c0, float L, const Config& cfg) {
    if (c >= L - cfg.out_s) return blend_out;
    if (c - c0 < cfg.in_s) return blend_in;
    return hold;
}
// Run gone: a cursor already inside the fade-out (or the last 100 ms) is the clip's natural end, never a repair.
inline bool natural_end(float cursor, float L, const Config& cfg) {
    return cursor >= L - (std::max)(cfg.out_s, .1f);
}
// After the run ends inside the fade-out, finish the remaining JA share on wall time (no pop on a slow last frame).
inline float tail_weight(float w_from, uint64_t elapsed_ms, const Config& cfg) {
    const float span = (1.f - w_from) * cfg.out_s * 1000.f;
    if (!(span > 1.f)) return 1.f;
    return (std::min)(1.f, w_from + (1.f - w_from) * float(elapsed_ms) / span);
}
// One presentation per native cast action: a new trigger needs the rage state to drop or a different head action.
struct Trigger {
    uintptr_t action = 0;
    uint32_t actor = 0;
    bool fire(bool rage_now, uint32_t who, uintptr_t head) {
        if (!rage_now) {
            action = 0;
            actor = 0;
            return false;
        }
        if (head == action && who == actor) return false;
        action = head;
        actor = who;
        return true;
    }
};
// Root yaw latch (FLOURISH04 flourish_gob_yaw shape): follows JA while JA fully owns the body, frozen while K2's clip
// shows, back on JA's live yaw by the JA weight. W >= 1 returns body_yaw + offset exactly (h26e expression).
struct YawLatch {
    bool have = false;
    float yaw = 0.f;
    float apply(float body_yaw, float offset, float w) {
        if (!have || w >= 1.f) {
            yaw = body_yaw;
            have = true;
        }
        if (w >= 1.f) return body_yaw + offset;
        const float d = float(std::remainder(double(body_yaw) - double(yaw), 6.283185307179586));
        return yaw + (w < 0.f ? 0.f : w) * d + offset;
    }
};
} // namespace kja_rageanim

#ifndef KJA_RAGEANIM01_OFFLINE
// native side (game thread only, SEH, every engine pointer re-resolved per call) -------------------------------------
#include <windows.h>
#include "items_present_ITEMANIM02_v001.h"     // server_creature / client_creature / body / find_run / submit / remove
#include "scream_present_SCREAMANIM13O_v001.h" // Force Scream 159-161 rides the player half ([kja] scream_anim)
namespace kja_rageanim {
namespace ip = kja_item_present;
struct Lease {
    bool active = false, yield = false;
    int phase = idle;
    uint32_t actor = 0, spell = 0;
    unsigned row = 0, repairs = 0;
    float length = 0, cursor = 0, c0 = 0, w = 1.f, w_from = 1.f;
    uint64_t start_ms = 0, tail_ms = 0;
    char name[33]{}, model[33]{};
};
inline Config cfg{};
inline Lease player{}, npc{};
inline Trigger trigger{};
inline YawLatch latch{};
inline void (*diag)(const char*, ...) = nullptr;
inline uint64_t starts = 0, npc_starts = 0, npc_native = 0, refusals = 0, repairs_total = 0, faults = 0;
inline uint32_t watch_id = 0;
inline uint64_t watch_until = 0, watch_seen = 0;
inline const char* last_refusal = "none";
template <class T> inline T rd(uintptr_t a) {
    return *reinterpret_cast<T*>(a);
}

inline void configure(const wchar_t* ini) {
    cfg.enabled = GetPrivateProfileIntW(L"kja", L"rage_anim", 1, ini) != 0;
    cfg.npc = GetPrivateProfileIntW(L"kja", L"rage_anim_npc", 1, ini) != 0;
    cfg.in_s = float((std::min)(GetPrivateProfileIntW(L"kja", L"rage_anim_in_ms", 150, ini), 1000u)) * .001f;
    cfg.out_s = float((std::min)(GetPrivateProfileIntW(L"kja", L"rage_anim_out_ms", 250, ini), 1000u)) * .001f;
    if (diag)
        diag(
            "RAGEANIM01 v001 configured rage_anim=%d npc=%d in_ms=%d out_ms=%d (Wookiee Rage 271-273 + SION01 revival: "
            "native forcerage, state 0x28AE, on the K2 body)",
            int(cfg.enabled), int(cfg.npc), int(cfg.in_s * 1000.f + .5f), int(cfg.out_s * 1000.f + .5f));
    kja_screamanim::configure(ini, diag, cfg.enabled);
}
// Head of the server creature's action queue (CExoLinkedList at +0x100: first node +0, payload +8; the CM01 / IT02
// layout).
inline bool head_cast(uintptr_t c, uint32_t& spell, uintptr_t& action) {
    spell = 0;
    action = 0;
    const uintptr_t list = rd<uintptr_t>(c + 0x100);
    const uintptr_t node = list ? rd<uintptr_t>(list) : 0;
    action = node ? rd<uintptr_t>(node + 8) : 0;
    if (!action || rd<uint32_t>(action) != cast_opcode) return false;
    spell = rd<uint32_t>(action + 0x38);
    return true;
}
// Our own 0x4B run of `name` on the body (bounded walk, as kja_item_present::find_run).
inline uintptr_t find_ours(uintptr_t gob, const char* name) {
    const unsigned n = rd<unsigned>(gob + 0xe0);
    const uintptr_t runs = rd<uintptr_t>(gob + 0xdc);
    if (n > 64 || (!runs && n)) return 0;
    for (unsigned i = 0; i < n; ++i) {
        const uintptr_t run = rd<uintptr_t>(runs + 4 * i);
        if (!run || rd<unsigned>(run + 8) != run_flags) continue;
        const uintptr_t clip = rd<uintptr_t>(run);
        if (clip && !strncmp(reinterpret_cast<const char*>(clip + 8), name, 32)) return run;
    }
    return 0;
}
// IsAnimationPlaying (anim vtable +0x4C = 0x00860AC0, checked by kja_item_present::body): K2 already plays the state
// itself.
inline bool native_playing(uintptr_t anim) {
    using Playing = int(__thiscall*)(uintptr_t, uint32_t);
    return (reinterpret_cast<Playing>(0x860ac0)(anim, rage_state) & 0xff) != 0;
}
inline bool lease_body(const Lease& l, uintptr_t& anim, uintptr_t& gob) {
    const uintptr_t cc = ip::client_creature(l.actor);
    if (!cc || !ip::body(cc, anim, gob)) return false;
    return !strncmp(reinterpret_cast<const char*>(rd<uintptr_t>(gob + 0x84) + 8), l.model, 32);
}
inline bool refuse(uint32_t actor, const char* why) {
    ++refusals;
    if (diag && strcmp(last_refusal, why))
        diag("RAGEANIM01 refused actor=%08x reason=%s (K2's own request only)", actor, why);
    last_refusal = why;
    return false;
}
inline void stop(Lease& l, const char* why, bool remove_run) {
    if (l.active) {
        __try {
            uintptr_t anim = 0, gob = 0;
            if (remove_run && lease_body(l, anim, gob) && find_ours(gob, l.name)) ip::remove(gob, l.name);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            ++faults;
        }
        if (diag)
            diag("RAGEANIM01 stop actor=%08x %s name=%s cursor=%.3f/%.3f repairs=%u reason=%s", l.actor,
                 l.yield ? "player" : "npc", l.name, double(l.cursor), double(l.length), l.repairs, why);
    }
    l = {};
}
inline bool start(Lease& l, uint32_t actor, bool yield, uint32_t spell) {
    l = {};
    const uintptr_t cc = ip::client_creature(actor);
    if (!cc) return refuse(actor, "no_client_creature");
    uintptr_t anim = 0, gob = 0;
    if (!ip::body(cc, anim, gob)) return refuse(actor, "not_humanoid_anim");
    using Map = uint16_t(__thiscall*)(uintptr_t, uint32_t);
    const unsigned row = reinterpret_cast<Map>(0x863650)(anim, rage_state);
    if (!row || row == (rage_state & 0xffffu) || row >= 10000) return refuse(actor, "unmapped_state");
    using Length = float(__thiscall*)(uintptr_t, uint32_t);
    const float length_ms = reinterpret_cast<Length>(0x860610)(anim, row);
    if (!std::isfinite(length_ms) || length_ms <= 50.f) return refuse(actor, "clip_missing");
    ip::submit(anim, row, .001f);
    const uintptr_t run = ip::find_run(gob, nullptr, true);
    if (!run) return refuse(actor, "run_not_created");
    const uintptr_t clip = rd<uintptr_t>(run);
    if (!clip) return refuse(actor, "run_without_clip");
    l.active = true;
    l.yield = yield;
    l.phase = pending;
    l.actor = actor;
    l.spell = spell;
    l.row = row;
    memcpy(l.name, reinterpret_cast<const void*>(clip + 8), 32);
    l.name[32] = 0;
    memcpy(l.model, reinterpret_cast<const void*>(rd<uintptr_t>(gob + 0x84) + 8), 32);
    l.model[32] = 0;
    const float length = rd<float>(clip + 0x50);
    l.length = std::isfinite(length) && length > .05f ? length : length_ms * .001f;
    l.cursor = .001f;
    l.start_ms = GetTickCount64();
    last_refusal = "none";
    if (yield)
        ++starts;
    else
        ++npc_starts;
    if (diag)
        diag("RAGEANIM01 start actor=%08x %s spell=%u state=%04x row=%u name=%s model=%s length=%.3f", actor,
             yield ? "player" : "npc", spell, rage_state, row, l.name, l.model, double(l.length));
    if (yield && kja_screamanim::scream_spell(spell))
        kja_screamanim::started(diag, actor, spell, row, l.name, l.model, l.length);
    return true;
}
inline void maintain(Lease& l, bool paused) {
    if (l.phase == tail) {
        l.w = tail_weight(l.w_from, GetTickCount64() - l.tail_ms, cfg);
        if (l.w >= 1.f) stop(l, "clip_end", false);
        return;
    }
    uintptr_t anim = 0, gob = 0;
    if (!lease_body(l, anim, gob)) {
        stop(l, "body_changed", false);
        return;
    }
    if (const uintptr_t run = find_ours(gob, l.name)) {
        const float c = rd<float>(run + 0x10);
        if (std::isfinite(c) && c >= 0.f) {
            if (l.phase == pending) {
                if (c > l.cursor + .0001f) {
                    l.phase = blend_in;
                    l.c0 = c;
                    if (diag)
                        diag("RAGEANIM01 evaluated actor=%08x %s cursor=%.3f after_ms=%llu", l.actor,
                             l.yield ? "player" : "npc", double(c),
                             (unsigned long long)(GetTickCount64() - l.start_ms));
                } else if (!paused && GetTickCount64() - l.start_ms > cfg.confirm_ms) {
                    stop(l, "not_evaluated", true);
                    return;
                }
            }
            l.cursor = c;
        }
        if (l.phase >= blend_in) {
            l.phase = phase_at(l.cursor, l.c0, l.length, cfg);
            l.w = 1.f - k2_share(l.cursor, l.c0, l.length, cfg);
        }
        return;
    }
    // Our run is gone: the one-shot ended, or a native update removed it early (bounded repair at the last cursor).
    if (l.phase == pending) {
        stop(l, "run_lost_before_evaluation", false);
        return;
    }
    if (natural_end(l.cursor, l.length, cfg)) {
        if (l.yield && l.w < 1.f) {
            l.phase = tail;
            l.w_from = l.w;
            l.tail_ms = GetTickCount64();
            return;
        }
        stop(l, "clip_end", false);
        return;
    }
    if (paused) return;
    if (l.repairs >= cfg.max_repairs) {
        stop(l, "repair_limit", false);
        return;
    }
    ip::submit(anim, l.row, l.cursor > .001f ? l.cursor : .001f);
    if (find_ours(gob, l.name)) {
        ++l.repairs;
        ++repairs_total;
        if (diag)
            diag("RAGEANIM01 repair actor=%08x name=%s cursor=%.3f repairs=%u", l.actor, l.name, double(l.cursor),
                 l.repairs);
    } else
        stop(l, "repair_failed", false);
}
// SION01 revive calls this after dispatching kja_si_rev (each call refreshes the window; one presentation per revival).
inline void watch_npc(uint32_t id) {
    if (!cfg.enabled || !cfg.npc || !id || (npc.active && npc.actor == id)) return;
    if (watch_id != id && diag)
        diag("RAGEANIM01 watch id=%08x (SION01 revival dispatched; waiting for state %04x)", id, rage_state);
    watch_id = id;
    watch_until = GetTickCount64() + cfg.watch_ms;
    watch_seen = 0;
}
// Bridge frame, game thread. Live = JKA Action mode with JA owning the player and no other native yield (flourish,
// throw, item hold, GUI, script); world = a loaded area (NPC half).
inline void tick(bool live, bool third_person, bool paused, uint32_t player_id, bool world) {
    if (!cfg.enabled) {
        if (player.active) stop(player, "disabled", true);
        if (npc.active) stop(npc, "disabled", false);
        watch_id = 0;
        return;
    }
    __try {
        // player: Wookiee Rage ----
        if (player.active) {
            if (!live || !third_person || player.actor != player_id)
                stop(player, !live ? "not_live" : !third_person ? "first_person" : "actor", true);
            else
                maintain(player, paused);
        }
        if (!player.active && live && !paused && player_id) {
            const uintptr_t c = ip::server_creature(player_id);
            if (c && rd<uint32_t>(c + 4) == player_id) {
                uint32_t spell = 0;
                uintptr_t action = 0;
                const bool cast = rd<uint32_t>(c + 0xd8) == rage_state && head_cast(c, spell, action) &&
                                  (rage_spell(spell) || kja_screamanim::accepts(spell)); // + Force Scream 159-161
                if (trigger.fire(cast, player_id, action)) {
                    if (third_person)
                        start(player, player_id, true, spell);
                    else
                        refuse(player_id, "first_person");
                }
            }
        }
        // SION01 revival: the retail ANIMATION_LOOPING_RAGE on the released native body ----
        if (npc.active) {
            if (!world || !cfg.npc)
                stop(npc, "no_world", false);
            else
                maintain(npc, paused);
        } else if (watch_id && cfg.npc && world && !paused) {
            const uint64_t now = GetTickCount64();
            if (now > watch_until) {
                if (diag) diag("RAGEANIM01 watch expired id=%08x (state %04x never seen)", watch_id, rage_state);
                watch_id = 0;
            } else {
                const uintptr_t c = ip::server_creature(watch_id);
                if (c && rd<uint32_t>(c + 4) == watch_id && rd<uint32_t>(c + 0xd8) == rage_state) {
                    if (!watch_seen) watch_seen = now;
                    uintptr_t anim = 0, gob = 0;
                    const uintptr_t cc = ip::client_creature(watch_id);
                    if (cc && ip::body(cc, anim, gob) && native_playing(anim)) {
                        ++npc_native;
                        if (diag) diag("RAGEANIM01 npc id=%08x K2 plays the rage itself (no submission)", watch_id);
                        watch_id = 0;
                    } else if (now - watch_seen >= cfg.grace_ms) {
                        const uint32_t id = watch_id;
                        watch_id = 0;
                        start(npc, id, false, 0);
                    }
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++faults;
        player = {};
        npc = {};
        watch_id = 0;
        if (diag) diag("RAGEANIM01 fault; K2's own request only");
    }
}
// Render path (same game thread, after tick): JA share of the player body (1 = no rage presentation).
inline float weight() {
    return cfg.enabled && player.active && player.yield ? (std::min)((std::max)(player.w, 0.f), 1.f) : 1.f;
}
inline bool withhold() {
    return cfg.enabled && player.active && player.yield;
}
inline float gob_yaw(float body_yaw, float offset) {
    return latch.apply(body_yaw, offset, weight());
}
} // namespace kja_rageanim
#endif
