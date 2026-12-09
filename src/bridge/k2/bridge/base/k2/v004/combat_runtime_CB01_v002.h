#include "melee_policy_runtime_MELEE01_v001.h"
#pragma once
inline void (*kja_meleefeat57_hook)(uintptr_t, uint32_t, uint32_t) = nullptr; // meleefeat57_v002.h step
inline int (*kja_meleefeat57_style)() = nullptr; // meleefeat57_v002.h style -> kja_cb_k2.flags bits 21-22
inline bool (*kja_clash57_hook)() =
    nullptr; // Set by clash57_option_v002.h (true = Live Combat, clashes only from moves)
#include "throwfix02_policy_v001.h"
#include "../../protocol/kja_lock_feats_LOCKFEAT01_v001.h"
#include "../../protocol/kja_enemy03_ENEMY03_v001.h"
#include "../../protocol/kja_enemy02_ENEMY02_v001.h"
#include "../../protocol/kja_ranged_wire_RANGEDAI02_v001.h"
#include "../../protocol/kja_redflash_REDFLASH01_v001.h"
#include "../../protocol/kja_redflash_host_REDFLASH01_v001.h"
#include "../../protocol/kja_redflash_present_REDFLASH01_v002.h"
#include "../../protocol/kja_brain_ENEMYAI05_v002.h" // Brain contact tag + metadata-gate predicate
#include "combat_native_CB01_v001.h"
#include "speeder40_state_v001.h"
#include "companion_native_COMP01a_v001.h"
#include "../../protocol/kja_companion_COMP01a_v001.h"
#include "combat_hitbox_HB01_v001.h"
#include "combat_feedback_FX01_v001.h"
#include "sabervfx_policy_SABERVFX01_v001.h"
#include "../../protocol/kja_dismember_DISM01_v001.h"
#include "../../protocol/kja_cut_query_GP1110_v001.h"
#include "dism_kill_policy_DISMTRACE01_v001.h"
#include "dism_receipt_DISM13L_v001.h"
#include "dismfix01_policy_v001.h"
#include "dism_location_DISMLOC13P_v002.h"
#include "mdrag13s1_policy_v001.h"
// Copy of combat_runtime_CB01_v001.h (bridge 070) plus
//  - present_cut: the DISM01 corpse ledger is written AFTER the visual dispatch and only when DISM04 did not refuse
//    this exact cut; a duplicate is still refused before any dispatch. The DISM01
//    accept line ends with dism04=cut|refused:<why>|none.
//  - the TOPSTAB01 finisher flag of every dispatched contact goes to kja_dism13m::note_finisher (big-creature heads).
//  - saber-throw kills: THROWNATIVE02 lethal damage returns (harvested by the root before the throw ledger retires
//    them) re-observe the death and K2's last damager, then run the SAME after-kill decision (propose_saber_kill,
//    chance, present_cut, DISM04). [kja] dismember_throw_kills=0 turns it off. No ring write, damage dispatch, HP
//    change or second death observation.
#include "dism_context_DISM13M_v001.h"
#include "combat_tempo_native_TEMPO01_v001.h" // (R16): round-equivalent rate per attacker
#include "stunblock_STUNBLOCK13O_v001.h"      // Helpless targets roll through K2 and never present a parry
#include "heat_native_HEAT01_v001.h"          // Heat cfg/status, verdict echo, telemetry
#include "lethality_native_DAMAGE01_v001.h"   // [kja] combat_lethality preset + incoming funnel status line
namespace kja_enemy {
inline bool droidclose53_routed(const kja_cb_event&);
}
namespace kja_cb_native {
struct Runtime {
    bool enabled = false, native_damage = false, faulted = false, was_active = false;
    DWORD game_thread = 0;
    uint32_t (*lock_feats)(DWORD, uint32_t, uintptr_t, uint32_t) = nullptr;
    void (*diagnostic)(const char*, ...) = nullptr;
    void (*saber_feedback)(uint32_t, uint32_t, kja_vec3, unsigned, int, bool, uint32_t, unsigned, uint32_t) = nullptr;
    bool (*droid_impact50)(uint32_t) = nullptr;
    bool (*droid_vfx53)(const kja_vec3&, uint32_t, uint32_t, uint32_t, unsigned, bool) = nullptr;
    void (*throw_impact355)(uint32_t, kja_vec3, uint32_t,
                            bool) = nullptr; // Camera kick and blade flash for a thrown saber hit
    void (*saber_accepted)(const kja_cb_verdict&, kja_vec3) = nullptr; // SABERVFX03 value receipt after K2 verdict
    kja_cb::Mapping mapping;
    kja_cb_k2 state{};
    kja_cb::Cursor cursor;
    uint32_t generation = 0;
    // Additive geometry gate; no d20/damage policy ownership.
    void (*mesh_frame)(const kja_cb_k2&) = nullptr;
    int (*mesh_confirm)(uint32_t, const kja_cb_k2&, kja_cb_event&, kja_cb::DamageRequest&) = nullptr;
    bool (*held_saber)(uint32_t, uint32_t) = nullptr;
    void (*held_saber_result)(uint32_t, const kja_cb_event&, int, bool, const kja_cb::NativeVerdict&) = nullptr;
    void (*mesh_refine)(uint32_t, const kja_cb_k2&, kja_cb_event&) = nullptr;
    void (*visual_cut)(uint32_t, const kja_cb_k2&, const kja_cut_event&) = nullptr;
    // Weapon-aware visual entry for ANY blade class (the mechanical layer picks the style and keeps organics
    // saber-only) and a K2-side receipt observer for K2-origin cuts.
    void (*visual_cut_weapon)(uint32_t, const kja_cb_k2&, const kja_cut_event&, uint32_t) = nullptr;
    void (*receipt_observer)(uint32_t, const kja_cb_event&, const kja_dism::Gate::Receipt&, const kja_cb_k2&) = nullptr;
    uint32_t cut_weapon[KJA_CB_EVENTS]{};
    uint32_t cut_base[KJA_CB_EVENTS]{};    /* Player hand base item at the accepted hit, 0xffffffff = NPC / unknown */
    bool mdrag13s1_sharp[KJA_CB_EVENTS]{}; // native equipped slashing classification at the actual roll
    bool mdrag13s1_cut(const kja_cut_event& c) const {
        const auto& r = cut_gate.hits[c.hit_sequence % KJA_CB_EVENTS];
        return kja_mdrag13s1::dismember && mdrag13s1_sharp[c.hit_sequence % KJA_CB_EVENTS] &&
               r.session == cursor.session && r.epoch == c.host_epoch && r.sequence == c.hit_sequence &&
               r.target == c.target && r.generation == c.target_generation && r.attacker == c.attacker &&
               r.qpc == c.qpc;
    }
    uint32_t cut_colour[KJA_CB_EVENTS]{}; // SABERVFX03 exact accepted contact hand
    bool (*resolve_cut_query)(uint32_t, const kja_cb_k2&, const kja_cut_query::Query&, kja_cut_event&) = nullptr;
    bool visible_cut_query = false;
    bool (*exact_dismember_target)(uint32_t) = nullptr;
    bool exact_dismember_rig(uint32_t target) const {
        return kja_mdrag13s1::rag01_enabled && (!exact_dismember_target || exact_dismember_target(target));
    }
    bool (*propose_saber_kill)(uint32_t, const kja_cb_k2&, const kja_cb_event&, kja_cut_event&) = nullptr;
    // The corpse ledger keyed on the DISM04 outcome. Local presentation receipt. The peer's lethal receipt and damage
    // rules stay independent.
    struct Assist51 {
        uint32_t session = 0, player = 0, colour = 0;
        uint64_t landed_qpc = 0;
        kill364::Body body{};
        kja_cb_event hit{};
        char joint[65]{};
        kja_dismloc13p::Witness52 witness52{};
    };
    Assist51 assists51[KJA_CB_ENTITIES]{};
    struct Attempt51 {
        uint32_t session = 0, epoch = 0, area = KJA_ITEM_NONE, target = KJA_ITEM_NONE, generation = 0;
    };
    Attempt51 attempts51[KJA_CB_ENTITIES]{};
    unsigned next_attempt51 = 0;
    unsigned assist51_ms = 2000;
    bool (*select_assist51)(uint32_t, const kja_cb_k2&, const kja_cb_event&, kja_cut_event&, char*, const char*,
                            kja_dismloc13p::Witness52*) = nullptr;
    bool (*select_throw51)(uint32_t, const kja_cb_k2&, const kja_cb_event&, kja_cut_event&) = nullptr;
    bool dism51_active() const {
        constexpr auto required = KJA_CB_ENABLED | KJA_CB_NATIVE_DAMAGE | KJA_CB_DISMEMBER_CAPABLE;
        return dismember && kja_dismtrace::config.enabled && !faulted && cursor.session &&
               state.combat_mode == KJA_COMBAT_ACTION && (state.flags & required) == required;
    }
    bool companion51(uint32_t id) { return enemy.owns_id && enemy.owns_id(id) && party_cut_source(id); }
    void trace51(const char* path, const kja_cut_event& cut, const char* result, const char* reason,
                 const char* part = nullptr) {
        if (!diagnostic || !path) return;
        static const char* const limbs[] = {"-", "head", "left_arm", "right_arm", "left_leg", "right_leg", "waist"};
        if (!part && cut.limb < sizeof limbs / sizeof *limbs) part = limbs[cut.limb];
        diagnostic("DISM51 path=%s result=%s victim=%08x gen=%u hit=%u attacker=%08x part=%s reason=%s", path, result,
                   cut.target, cut.target_generation, cut.hit_sequence, cut.attacker, part ? part : "-", reason);
    }
    static kja_cut_event cut51(const kja_cb_event& hit) {
        kja_cut_event cut{};
        cut.sequence = hit.sequence + 1;
        cut.host_epoch = hit.host_epoch;
        cut.target_generation = hit.target_generation;
        cut.attacker = hit.attacker;
        cut.target = hit.target;
        cut.hit_sequence = hit.sequence;
        cut.kind = KJA_CB_DISMEMBER;
        cut.qpc = hit.qpc;
        cut.point = hit.point;
        return cut;
    }
    void forget_assist51(uint32_t target, uint32_t generation) {
        for (auto& a : assists51)
            if (a.session && a.hit.target == target && a.hit.target_generation == generation) a.session = 0;
    }
    bool scope_assist51(const Assist51& a) const {
        return a.session == cursor.session && a.player == state.player_id && a.body.area == state.area_id &&
               a.hit.host_epoch == state.host_epoch;
    }
    bool fresh_assist51(const Assist51& a, uint64_t now, uint64_t frequency) const {
        return frequency && now >= a.landed_qpc &&
               double(now - a.landed_qpc) * 1000.0 <= double(frequency) * double(assist51_ms);
    }
    void remember_assist51(const kja_cb_event& hit, const kill364::Body& body, uint32_t colour,
                           const kja_mesh_contact::Surface* measured = nullptr) {
        if (!assist51_ms || !dism51_active() || !select_assist51 || !hit.target_generation ||
            hit.host_epoch != state.host_epoch || !kja_cb::finite(hit.point) || hit.kind != KJA_CB_SABER ||
            !kja_dism13l::saber(hit.weapon_class) || (hit.attacker != state.player_id && !companion51(hit.attacker)) ||
            body.id != hit.target || body.area != state.area_id ||
            (body.generation && body.generation != hit.target_generation) || !kill364::current(body))
            return;
        const auto now = kja_cb::now(), frequency = kja_cb::frequency();
        Assist51* dest = nullptr;
        for (auto& a : assists51) {
            if (a.session && a.hit.target == hit.target) {
                dest = &a;
                break;
            }
            if (!dest && (!a.session || !scope_assist51(a) || !fresh_assist51(a, now, frequency))) dest = &a;
        }
        auto cut = cut51(hit);
        if (!dest) {
            trace51("assist", cut, "reject", "receipt_capacity");
            return;
        }
        Assist51 next{cursor.session, state.player_id, colour, now, body, hit, {}};
        const auto saved = kja_dismloc13p::exchange_surface;
        if (measured) kja_dismloc13p::exchange_surface = {cursor.session, cut, *measured, true};
        const bool picked = select_assist51(cursor.session, state, hit, cut, next.joint, nullptr, &next.witness52);
        kja_dismloc13p::exchange_surface = saved;
        if (!picked) {
            trace51("assist", cut, "reject", "contact_selector");
            return;
        }
        *dest = next;
        if (testfix12l_diagnostics) trace51("assist", cut, "armed", "native_landed", dest->joint);
    }
    void poll_assist51(uint32_t peer_session, uint32_t only_target = KJA_ITEM_NONE) {
        const auto now = kja_cb::now(), frequency = kja_cb::frequency();
        for (auto& a : assists51) {
            if (!a.session || (only_target != KJA_ITEM_NONE && a.hit.target != only_target)) continue;
            auto cut = cut51(a.hit);
            const char* reason = nullptr;
            if (!assist51_ms || !dism51_active() || peer_session != a.session || !scope_assist51(a))
                reason = "scope_or_off";
            else if (!fresh_assist51(a, now, frequency))
                reason = "expired";
            else if (!kill364::current(a.body))
                reason = "identity_changed";
            if (reason) {
                a.session = 0;
                trace51("assist", cut, "reject", reason, a.joint);
                continue;
            }
            uint32_t damager = KJA_ITEM_NONE;
            const int dead = death_observation(a.hit.target, state.area_id, damager);
            if (!dead) continue;
            if (dead > 0) {
                bool pending = false;
                for (const auto& p : pending_deaths)
                    if (p.used && p.hit.target == a.hit.target && p.hit.target_generation == a.hit.target_generation) {
                        pending = true;
                        break;
                    }
                if (pending) continue;
            }
            // Claim the receipt before any presentation callback can re-enter the host.
            a.session = 0;
            auto receipt = a;
            if (dead < 0 || !current_identity()) {
                trace51("assist", cut, "reject", "death_identity", receipt.joint);
                continue;
            }
            if (!select_assist51 ||
                !select_assist51(peer_session, state, receipt.hit, cut, nullptr, receipt.joint, &receipt.witness52)) {
                trace51("assist", cut, "reject", "corpse_selector", receipt.joint);
                continue;
            }
            const auto slot = cut.hit_sequence % KJA_CB_EVENTS;
            cut_colour[slot] = receipt.colour;
            if (diagnostic && testfix12l_diagnostics)
                diagnostic(
                    "DISM51 path=assist result=death victim=%08x gen=%u hit=%u part=%s last_damager=%08x age_ms=%.1f",
                    cut.target, cut.target_generation, cut.hit_sequence, receipt.joint, damager,
                    double(now - receipt.landed_qpc) * 1000.0 / double(frequency));
            if (kja_mdrag13s1::rag01_enabled) kja_mdrag13s1::rag01_death(cut.target, cut.target_generation);
            present_cut_as(cut, "K2_saber_assist", receipt.hit.weapon_class, peer_session, true, "assist",
                           receipt.joint, true);
        }
    }
    void assist51_before_release(bool allowed) {
        if (!assist51_ms) return;
        if (!allowed || !dism51_active()) {
            poll_assist51(0);
            return;
        }
        kja_cb_ja peer{};
        const auto session = mapping.data && kja_cb::read(mapping.data->ja, peer) &&
                                     kja_cb::fresh(peer.qpc, kja_cb::now(), kja_cb::frequency())
                                 ? peer.producer_session
                                 : 0;
        poll_assist51(session);
    }
    bool corpse_known(const kja_cut_event& c) {
        for (uint32_t i = 0; i < corpses.count && i < 64; ++i)
            if (corpses.entries[i].cut.target == c.target &&
                corpses.entries[i].cut.target_generation == c.target_generation)
                return true;
        return false;
    }
    bool present_cut(const kja_cut_event& cut, const char* origin) {
        const char* path = dism51_active() ? (cut.attacker == state.player_id ? "player"
                                              : companion51(cut.attacker)     ? "companion"
                                                                              : nullptr)
                                           : nullptr;
        return present_cut_as(cut, origin, cut_weapon[cut.hit_sequence % KJA_CB_EVENTS], 0, false, path);
    }
    bool present_cut_as(const kja_cut_event& proposal, const char* origin, uint32_t weapon,
                        uint32_t presentation_session = 0, bool selected_contact = false, const char* path51 = nullptr,
                        const char* joint51 = nullptr, bool organic51 = false) {
        if (!kja_dism13l::saber(weapon)) return false;
        if (!presentation_session) presentation_session = cursor.session;
        if (path51) {
            const bool classic = presentation_session == kja_throwfix02::classic_session;
            if (!dismember || !kja_dismtrace::config.enabled || (!classic && !dism51_active())) {
                trace51(path51, proposal, "reject", "scope_or_off", joint51);
                return false;
            }
            corpses.enter(state.area_id);
            if (corpse_known(proposal)) {
                trace51(path51, proposal, "reject", "corpse_dup", joint51);
                return false;
            }
            if (corpses.count >= 64) {
                trace51(path51, proposal, "reject", "corpse_ledger_full", joint51);
                return false;
            }
        }
        const bool exact_rig = exact_dismember_rig(proposal.target);
        if (exact_rig && !kja_dism13l::saber(weapon)) return false;
        kja_cut_event cut = proposal; // Never let an older JA proposal override the killing contact's K2 anatomy
        if (!selected_contact && ((kja_dismloc13p::enabled && (kja_dism13l::saber(weapon) || mdrag13s1_cut(cut))) ||
                                  (exact_rig && kja_dism13l::saber(weapon)))) {
            kja_cb_event hit{};
            hit.sequence = cut.hit_sequence;
            hit.host_epoch = cut.host_epoch;
            hit.target_generation = cut.target_generation;
            hit.attacker = cut.attacker;
            hit.target = cut.target;
            hit.qpc = cut.qpc;
            hit.point = cut.point;
            if (exact_rig) hit.weapon_class = weapon;
            if (!propose_saber_kill || !propose_saber_kill(presentation_session, state, hit, cut)) return false;
        }
        if (path51) {
            for (const auto& attempt : attempts51)
                if (attempt.session == presentation_session && attempt.epoch == cut.host_epoch &&
                    attempt.area == state.area_id && attempt.target == cut.target &&
                    attempt.generation == cut.target_generation) {
                    trace51(path51, cut, "reject", "already_decided", joint51);
                    return false;
                }
            attempts51[next_attempt51++ % KJA_CB_ENTITIES] = {presentation_session, cut.host_epoch, state.area_id,
                                                              cut.target, cut.target_generation};
        }
        const bool sharp = mdrag13s1_cut(cut);
        const bool saber = weapon == KJA_W_SABER || weapon == KJA_W_STAFF || weapon == KJA_W_SHORT || sharp;
        const auto& cfg = kja_dismtrace::config;
        const unsigned roll = kja_dismtrace::roll(presentation_session, cut.target, cut.hit_sequence, cut.qpc);
        if (saber && !kja_dismtrace::allowed(cfg.enabled, cfg.force, cfg.chance, roll)) {
            if (diagnostic)
                diagnostic("DISMTRACE01 chance target=%08x hit=%u roll=%u chance=%u source=%s publish=0", cut.target,
                           cut.hit_sequence, roll, cfg.chance, origin);
            trace51(path51, cut, "reject", "chance", joint51);
            return false; // Gate consumed this exact lethal receipt; a later JA proposal cannot reroll it.
        }
        const bool after = kja_mdrag13s1::dismember || kja_dism13m::config.ledger_after_visual;
        uint8_t why = 0;
        if (!after) {
            if (!corpses.add(presentation_session, state.area_id, cut, &why)) {
                ++cuts_ledger_failed;
                reject_cut(cut, why);
                return false;
            }
        } else {
            corpses.enter(state.area_id);
            if (corpse_known(cut)) {
                ++cuts_ledger_failed;
                reject_cut(cut, kja_dism::WHY_CORPSE_DUP);
                return false;
            }
        }
        if (!kja_mdrag13s1::dismember) ++cuts_accepted;
        const char* visual = "skipped";
        kja_dism13m::reset_result();
        if (organic51 && visual_cut) {
            visual_cut(presentation_session, state, cut);
            visual = "dispatched_organic";
        } else if (sharp && visual_cut) {
            visual_cut(presentation_session, state, cut);
            visual = "dispatched_sharp_melee";
        } else if (visual_cut_weapon && kja_blade_class(weapon)) {
            visual_cut_weapon(presentation_session, state, cut, weapon);
            visual = "dispatched";
        } else if (visual_cut && saber) {
            visual_cut(presentation_session, state, cut);
            visual = "dispatched";
        }
        const char* dwhy = "-";
        const auto outcome = kja_dism13m::result(cut.target, cut.target_generation, dwhy);
        const bool published51 = outcome == kja_dism13m::Outcome::Cut;
        trace51(path51, cut, published51 ? "cut" : "reject",
                outcome == kja_dism13m::Outcome::None ? "visual_no_receipt" : dwhy,
                published51 && kja_dism13m::last.joint[0] ? kja_dism13m::last.joint : joint51);
        if (kja_mdrag13s1::dismember) {
            if (outcome == kja_dism13m::Outcome::Cut) {
                ++cuts_accepted;
                ++kja_mdrag13s1::published;
            } else {
                ++kja_mdrag13s1::declined;
                if (diagnostic)
                    diagnostic("MDRAG13S1 visual_declined target=%08x hit=%u outcome=%u reason=%s ledger=0", cut.target,
                               cut.hit_sequence, unsigned(outcome), dwhy);
                return false;
            }
        }
        if (after) {
            if (outcome != kja_dism13m::Outcome::Refused) {
                if (!corpses.add(presentation_session, state.area_id, cut, &why)) {
                    ++cuts_ledger_failed;
                    if (diagnostic)
                        diagnostic("DISM13M ledger_failed target=%08x reason=%s", cut.target,
                                   kja_dism::reason_name(why));
                }
            } else {
                ++kja_dism13m::stats.ledger_skipped;
                if (diagnostic && kja_dism13m::config.detail_log)
                    diagnostic(
                        "DISM13M ledger_skip target=%08x generation=%u reason=%s (refused body stays out of the corpse ledger)",
                        cut.target, cut.target_generation, dwhy);
            }
        }
        static const char* const names[] = {"none",        "saber",   "staff",   "short",        "melee",
                                            "melee_staff", "pistol",  "rifle",   "repeater",     "sniper",
                                            "heavy",       "grenade", "unknown", "baton_pending"};
        if (diagnostic)
            diagnostic("DISM01 accept seq=%u hit=%u target=%08x limb=%u weapon=%s visual=%s source=%s dism04=%s%s%s",
                       cut.sequence, cut.hit_sequence, cut.target, cut.limb,
                       weapon < sizeof(names) / sizeof(names[0]) ? names[weapon] : "?", visual, origin,
                       outcome == kja_dism13m::Outcome::Cut       ? "cut"
                       : outcome == kja_dism13m::Outcome::Refused ? "refused"
                                                                  : "none",
                       outcome == kja_dism13m::Outcome::Refused ? ":" : "",
                       outcome == kja_dism13m::Outcome::Refused ? dwhy : "");
        return true;
    }
    void after_saber_kill(const kja_cb_event& event, const char* origin = "K2_lethal") {
        const auto& r = cut_gate.hits[event.sequence % KJA_CB_EVENTS];
        if (event.kind != KJA_CB_SABER || !kja_dism13l::saber(event.weapon_class)) return;
        const bool actor = actor_cut_source(event.attacker);
        const char* path = event.attacker == state.player_id ? "player"
                           : companion51(event.attacker)     ? "companion"
                                                             : nullptr;
        auto cut = cut51(event);
        if (!r.lethal || r.consumed) {
            if (!r.consumed && path && testfix12l_diagnostics)
                trace51(path, cut, "reject", kja_dism::reason_name(r.why));
            return;
        }
        if (!kja_dismtrace::config.enabled || (event.attacker != state.player_id && !actor) || !propose_saber_kill) {
            trace51(path, cut, "reject", "disabled_or_source");
            return;
        }
        if (!kja_dismloc13p::same_contact(cursor.session, cut, r.session,
                                          kja_cut_event{r.sequence + 1,
                                                        r.epoch,
                                                        r.generation,
                                                        r.attacker,
                                                        r.target,
                                                        r.sequence,
                                                        0,
                                                        0,
                                                        KJA_CB_DISMEMBER,
                                                        {},
                                                        {},
                                                        {},
                                                        r.qpc}))
            return;
        if (diagnostic)
            diagnostic("DISMTRACE01 lethal target=%08x hit=%u generation=%u latency_ms=%u", event.target,
                       event.sequence, event.target_generation, r.lat_ms);
        const auto observed = kja_cb::now(), frequency = kja_cb::frequency();
        if (!propose_saber_kill(cursor.session, state, event, cut)) {
            trace51(path, cut, "reject", "selector");
            return;
        }
        uint8_t why = 0;
        if (!cut_gate.accept(cursor.session, cut, state, observed, frequency, &why, actor)) {
            ++cuts_rejected;
            reject_cut(cut, why);
            trace51(path, cut, "reject", kja_dism::reason_name(why));
            return;
        }
        forget_assist51(cut.target, cut.target_generation);
        present_cut_as(cut, origin, event.weapon_class, cursor.session, true, path);
    }
    // Saber-throw kills. K2 applies thrown-saber damage natively; THROWNATIVE02 observes OnApplyDamage 0x5959e0 (hp
    // before > 0, after <= 0, record caster = the player). note_throw_kill is fed by the root before
    // kja_throw_trace::tick retires the record; throw_tick re-observes death + K2's last damager (c+0x184 == player)
    // and runs the SAME after-kill decision. The DISM01 JA-receipt gate does not apply (no JA contact exists): the
    // authority is K2's own native damage and death observation.
    struct ThrowKill {
        bool used = false;
        uint32_t token = 0;
        uint64_t effect = 0;
        uint32_t target = 0, area = 0, generation = 0;
        uint64_t qpc = 0;
        unsigned ticks = 0;
    };
    ThrowKill throw_kills[8]{};
    uint64_t throw_keys[32]{};
    unsigned throw_key_next = 0;
    uint32_t throw_sequence = 0x40000000u;
    void note_throw_kill(uint32_t token, uint64_t effect, uint32_t caster, uint32_t target, uint32_t area) {
        if (!kja_dism13m::config.throw_kills || !kja_dismtrace::config.enabled || caster != state.player_id ||
            area != state.area_id || target == state.player_id)
            return;
        const uint64_t key = (uint64_t(token) << 32) ^ effect ^ uint64_t(target) ^ 0x9e3779b97f4a7c15ull;
        for (auto k : throw_keys)
            if (k == key) return;
        throw_keys[throw_key_next++ % 32] = key;
        ++kja_dism13m::stats.throw_seen;
        for (auto& t : throw_kills)
            if (!t.used) {
                t = ThrowKill{};
                t.used = true;
                t.token = token;
                t.effect = effect;
                t.target = target;
                t.area = area;
                t.qpc = kja_cb::now();
                if (diagnostic) diagnostic("DISM13M throw_kill seen target=%08x trace=%u", target, token);
                return;
            }
        ++kja_dism13m::stats.throw_refused;
        if (diagnostic) diagnostic("DISM13M throw_kill refused target=%08x trace=%u reason=queue_full", target, token);
    }
    // Before snapshot: the previous snapshot still lists the target (snapshot drops dead creatures) and so its
    // generation.
    void throw_generations() {
        for (auto& t : throw_kills)
            if (t.used && !t.generation) {
                for (uint32_t j = 0; j < state.entity_count && j < KJA_CB_ENTITIES; ++j)
                    if (state.entities[j].object_id == t.target) t.generation = state.entities[j].generation;
                if (!t.generation && enemy.generation) t.generation = enemy.generation(t.target);
            }
    }
    // Throw contacts require a current K2 triangle and a measured four-endpoint blade sweep.
    void present_throw_contact(const kja_cb_event& hit, const char* source, uint32_t session = 0, bool native51 = false,
                               const kja_mesh_contact::Surface* visual_sweep52 = nullptr) {
        if (!session) session = cursor.session;
        if (!propose_saber_kill || !kja_dism13m::config.throw_kills || !kja_dismtrace::config.enabled) return;
        kja_cut_event cut{};
        cut.sequence = hit.sequence + 1;
        cut.host_epoch = hit.host_epoch;
        cut.target_generation = hit.target_generation;
        cut.attacker = hit.attacker;
        cut.target = hit.target;
        cut.hit_sequence = hit.sequence;
        cut.kind = KJA_CB_DISMEMBER;
        cut.qpc = hit.qpc;
        cut.point = hit.point;
        kja_mesh_contact::Surface surface{};
        const bool measured = kja_mesh_contact::read_cut && kja_mesh_contact::read_cut(session, cut, surface) &&
                              surface.triangle && surface.blade;
        using namespace kja_throwfix02;
        const bool exact355 = cut_route(dismember, false, true, measured) ==
                              Cut::exact; // Without a measured sweep the part nearest the contact is cut
        if (!dismember) return;
        if (session != kja_throwfix02::classic_session && kja_mdrag13s1::droidrag53_hit) {
            if (kja_mdrag13s1::droidrag53_hit(session, state, hit, true,
                                              {0, 0, measured ? &surface : visual_sweep52, false, false, true}))
                return;
        }
        if (!exact355 && diagnostic)
            diagnostic("THROWHIT355 cut target=%08x hit=%u sweep=unmeasured part=nearest", hit.target, hit.sequence);
        if (diagnostic)
            diagnostic("DISMTRACE01 lethal target=%08x hit=%u generation=%u latency_ms=0 source=%s", hit.target,
                       hit.sequence, hit.target_generation, source);
        kja_dism13m::reset_result();
        const auto select = native51 ? select_throw51 : propose_saber_kill;
        const auto savedFlight52 = kja_dismloc13p::flight_surface52;
        if (visual_sweep52) kja_dismloc13p::flight_surface52 = {session, cut, *visual_sweep52, true};
        const bool picked = select && select(session, state, hit, cut);
        kja_dismloc13p::flight_surface52 = savedFlight52;
        if (!picked) {
            ++kja_dism13m::stats.throw_refused;
            trace51("throw", cut, "reject", "selector");
            return;
        }
        if (session == kja_throwfix02::classic_session)
            present_cut_as(cut, source, KJA_W_SABER, session);
        else {
            forget_assist51(cut.target, cut.target_generation);
            present_cut_as(cut, source, hit.weapon_class, session, true, "throw", nullptr, native51);
        }
        if (kja_dism13m::last.outcome == kja_dism13m::Outcome::Cut && kja_dism13m::last.target == hit.target)
            ++kja_dism13m::stats.throw_cut;
        else
            ++kja_dism13m::stats.throw_refused;
    }
    void after_throw_kill(const ThrowKill& t) {
        // Legacy Action-mode native throws have no bound projectile sweep.
        ++kja_dism13m::stats.throw_refused;
        if (diagnostic)
            diagnostic("DISM13M throw_kill refused target=%08x trace=%u reason=no_native_projectile_sweep", t.target,
                       t.token);
    }
    void throw_tick() {
        for (auto& t : throw_kills) {
            if (!t.used) continue;
            auto drop = [&](const char* why) {
                t.used = false;
                ++kja_dism13m::stats.throw_refused;
                if (diagnostic)
                    diagnostic("DISM13M throw_kill refused target=%08x trace=%u reason=%s", t.target, t.token, why);
            };
            if (t.area != state.area_id || !(state.flags & KJA_CB_ENABLED) || faulted) {
                drop("scope_or_combat_off");
                continue;
            }
            uint32_t damager = KJA_ITEM_NONE;
            const int dead = death_observation(t.target, state.area_id, damager);
            if (dead < 0) {
                drop("no_creature");
                continue;
            }
            if (dead == 0) {
                if (++t.ticks > 6) drop("not_dead");
                continue;
            }
            if (damager != state.player_id) {
                drop("damager");
                continue;
            }
            const ThrowKill k = t;
            t.used = false;
            after_throw_kill(k);
        }
    }
    uint32_t exchange_sequence = 0x60000000u, exchange_seen = 0, exchange_epoch = 0, exchange_session = 0;
    bool capture_exchange_cut(uint32_t id, const kja_cb::DamageRequest& req, uint32_t weapon, uint32_t generation,
                              kja_cb_event& e, kja_mesh_contact::Surface& surface) {
        if (!kja_dismloc13p::enabled || !dismember || !enabled || !native_damage || faulted || !current_identity() ||
            !(state.flags & KJA_CB_ENABLED) || !(state.flags & KJA_CB_DISMEMBER_CAPABLE) ||
            state.combat_mode != KJA_COMBAT_ACTION || !cursor.session || !generation || req.kind != KJA_CB_SABER ||
            !kja_dism13l::saber(weapon) || (req.attacker != state.player_id && !actor_cut_source(req.attacker)) ||
            !kja_dismloc13p::read_exchange)
            return false;
        if (exchange_seen == id && exchange_epoch == state.host_epoch && exchange_session == cursor.session)
            return false;
        e.sequence = exchange_sequence;
        exchange_sequence += 2;
        if (exchange_sequence >= 0x7ffffff0u) exchange_sequence = 0x60000000u;
        e.host_epoch = state.host_epoch;
        e.attacker = req.attacker;
        e.target = req.target;
        e.target_generation = generation;
        e.weapon_class = weapon;
        e.kind = req.kind;
        e.hand = req.hand;
        e.item_id = req.item_id;
        e.point = req.point;
        e.qpc = kja_cb::now();
        if (!kja_dismloc13p::read_exchange(id, e, surface) || !surface.blade || !surface.triangle) return false;
        e.point = surface.point;
        exchange_seen = id;
        exchange_epoch = state.host_epoch;
        exchange_session = cursor.session;
        return true;
    }
    void finish_exchange_cut(const kja_cb_event& e, const kja_mesh_contact::Surface& surface, uintptr_t token,
                             int before, const kja_cb::NativeVerdict& verdict, int result, uint32_t colour) {
        if (!token || death_token(e.target) != token || !current_identity() || e.host_epoch != state.host_epoch ||
            exchange_session != cursor.session || before <= 0 ||
            !kja_dismfix01::landed_saber(true, verdict.rolled, verdict.result, verdict.damage, result))
            return;
        uint32_t damager = KJA_ITEM_NONE;
        const int observation = death_observation(e.target, state.area_id, damager);
        if (observation < 0 || damager != e.attacker) return;
        const bool actor = actor_cut_source(e.attacker);
        if (e.attacker != state.player_id && !actor) return;
        const auto slot = e.sequence % KJA_CB_EVENTS;
        cut_weapon[slot] = e.weapon_class;
        cut_colour[slot] = colour;
        cut_base[slot] = 0xffffffffu;
        mdrag13s1_sharp[slot] = false;
        kja_dism13m::note_finisher(cursor.session, e.sequence, false);
        cut_gate.record(cursor.session, e, true, true, observation == 1, damager, kja_cb::now(), kja_cb::frequency(),
                        actor);
        if (observation == 1) {
            if (kja_mdrag13s1::rag01_enabled) kja_mdrag13s1::rag01_death(e.target, e.target_generation);
            if (kja_mdrag13s1::droidrag53_hit && kja_mdrag13s1::droidrag53_hit(cursor.session, state, e, dismember,
                                                                               {before, int(verdict.damage), &surface}))
                cut_gate.hits[slot].consumed = true;
            else
                present_exchange_receipt(e, surface, "DUELDMG13O");
        } else {
            queue_death(e, verdict, true, true, false, actor, token, &surface, before);
            remember_assist51(e, kill364::resolve(e.target), colour, &surface);
        }
    }
    // K2's own lethal verdict on this exchange stays the authority.
    uint32_t exchange39_sequence = 0x50000000u;
    void present_exchange_nearest(const kja_cb::DamageRequest& req, uint32_t weapon, uint32_t generation,
                                  uint32_t colour) {
        if (!propose_saber_kill || !kja_dismtrace::config.enabled || !dismember || faulted || !generation ||
            !kja_dism13l::saber(weapon) || (req.attacker != state.player_id && !actor_cut_source(req.attacker)))
            return;
        kja_cb_event hit{};
        hit.sequence = exchange39_sequence;
        exchange39_sequence += 2;
        if (exchange39_sequence >= 0x5ffffff0u) exchange39_sequence = 0x50000000u;
        hit.host_epoch = state.host_epoch;
        hit.attacker = req.attacker;
        hit.target = req.target;
        hit.target_generation = generation;
        hit.weapon_class = weapon;
        hit.kind = req.kind;
        hit.hand = req.hand;
        hit.item_id = req.item_id;
        hit.point = req.point;
        hit.qpc = kja_cb::now();
        const auto slot = hit.sequence % KJA_CB_EVENTS;
        cut_weapon[slot] = weapon;
        cut_colour[slot] = colour;
        cut_base[slot] = 0xffffffffu;
        mdrag13s1_sharp[slot] = false;
        kja_cut_event cut{};
        cut.sequence = hit.sequence + 1;
        cut.host_epoch = hit.host_epoch;
        cut.target_generation = hit.target_generation;
        cut.attacker = hit.attacker;
        cut.target = hit.target;
        cut.hit_sequence = hit.sequence;
        cut.kind = KJA_CB_DISMEMBER;
        cut.qpc = hit.qpc;
        cut.point = hit.point;
        if (diagnostic)
            diagnostic("DISMEXCH39 cut target=%08x hit=%u sweep=unmeasured part=nearest", hit.target, hit.sequence);
        kja_dism13m::reset_result();
        if (!propose_saber_kill(cursor.session, state, hit, cut)) {
            if (diagnostic) diagnostic("DISMEXCH39 refused target=%08x", hit.target);
            return;
        }
        forget_assist51(cut.target, cut.target_generation);
        const char* path = req.attacker == state.player_id ? "player"
                           : companion51(req.attacker)     ? "companion"
                                                           : nullptr;
        present_cut_as(cut, "DUELDMG13O_nearest", weapon, cursor.session, true, path);
    }
    void present_exchange_receipt(const kja_cb_event& e, const kja_mesh_contact::Surface& surface, const char* origin) {
        kja_cut_event key{};
        key.host_epoch = e.host_epoch;
        key.target_generation = e.target_generation;
        key.attacker = e.attacker;
        key.target = e.target;
        key.hit_sequence = e.sequence;
        key.qpc = e.qpc;
        const auto saved = kja_dismloc13p::exchange_surface;
        kja_dismloc13p::exchange_surface = {cursor.session, key, surface, true};
        after_saber_kill(e, origin);
        kja_dismloc13p::exchange_surface = saved;
    }
    bool dismember = false; // opt-in telemetry/ledger only; native visuals not qualified
    kja_tempo::Tempo tempo; // (R16): [kja] combat_tempo, default 0 = every valid contact rolls (c009)
    kja_dism13l::Gate cut_gate;
    kja_dism::Corpses corpses;
    uint32_t cuts_accepted = 0, cuts_rejected = 0;
    // cuts_rejected now counts Gate refusals only; a feature fault and a corpse-ledger failure (duplicate/full) get
    // their own counters. The first 32 refusals per JA session are logged with a reason.
    uint32_t cuts_faulted = 0, cuts_ledger_failed = 0, cut_log_session = 0, cut_logged = 0;
    uint32_t cut_last_target = 0, cut_last_generation = 0;
    uint8_t cut_last_reason = 0, cut_last_detail = 0;
    void reject_cut(const kja_cut_event& c, uint8_t why) {
        if (cut_log_session != cursor.session) {
            cut_log_session = cursor.session;
            cut_logged = 0;
        }
        if (!diagnostic) return;
        if (kja_dismtrace::config.refusal_changes) {
            if (cut_logged && cut_last_target == c.target && cut_last_generation == c.target_generation &&
                cut_last_reason == why && cut_last_detail == cut_gate.sub)
                return;
            cut_last_target = c.target;
            cut_last_generation = c.target_generation;
            cut_last_reason = why;
            cut_last_detail = cut_gate.sub;
        } else if (cut_logged >= 32)
            return;
        ++cut_logged;
        const auto* r = cut_gate.receipt(cursor.session, c);
        diagnostic(
            "DISM01 reject reason=%s sub=%u seq=%u hit=%u target=%08x attacker=%08x player=%08x limb=%u damager=%08x lat_ms=%u",
            kja_dism::reason_name(why), unsigned(why < kja_dism::WHY_FAULTED ? cut_gate.sub : 0), c.sequence,
            c.hit_sequence, c.target, c.attacker, state.player_id, c.limb, r ? r->damager : KJA_ITEM_NONE,
            r ? r->lat_ms : 0u);
    }
    // DISM13L retains only an already-landed, native-verdict-lethal hit. It never upgrades an ordinary nonlethal hit or
    // infers a missing K2 receipt from JA.
    struct PendingDeath {
        bool used = false, party = false, exchange = false;
        uint32_t session = 0, area = 0;
        uintptr_t token = 0;
        kja_cb_event hit{};
        kja_mesh_contact::Surface surface{};
        int hp_before = 0, damage = 0;
    };
    PendingDeath pending_deaths[16]{};
    bool party_cut_source(uint32_t id) {
        if (!kja_dismtrace::config.party_kills || id == state.player_id || !kja_companion_native::member(id))
            return false;
        uint32_t damager = 0;
        return death_observation(id, state.area_id, damager) == 0;
    }
    // Only a living current native JA-owned actor can use the nonplayer receipt path. record additionally requires a
    // validated routed dispatch with exact attacker and target identities.
    bool actor_cut_source(uint32_t id) {
        if (kja_companion_native::member(id)) return companion51(id); // require the current JA-owned party route
        if (!kja_dismloc13p::enabled || id == state.player_id || !enemy.owns_id || !enemy.owns_id(id)) return false;
        uint32_t damager = 0;
        return death_observation(id, state.area_id, damager) == 0;
    }
    uintptr_t death_token(uint32_t id) {
        __try {
            const auto c = creature(server(), id);
            return c && field<uint32_t>(c, 0x90) == state.area_id ? c : 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return 0;
        }
    }
    void cancel_pending(uint32_t target) {
        for (auto& p : pending_deaths)
            if (p.used && p.hit.target == target) p.used = false;
    }
    bool pending_proposal(const kja_cut_event& c) {
        const auto now = kja_cb::now(), freq = kja_cb::frequency();
        if (!kja_dism::valid(c, now, freq)) return false;
        for (const auto& p : pending_deaths) {
            const auto& e = p.hit;
            if (p.used && !p.exchange && p.session == cursor.session && p.area == state.area_id &&
                e.host_epoch == state.host_epoch && c.host_epoch == e.host_epoch && c.hit_sequence == e.sequence &&
                c.target == e.target && c.target_generation == e.target_generation && c.attacker == e.attacker &&
                c.qpc == e.qpc && kja_dismfix01::within_receipt(now, e.qpc, freq))
                return true;
        }
        return false;
    }
    void queue_death(const kja_cb_event& e, const kja_cb::NativeVerdict& d, bool landed, bool alive, bool dead,
                     bool party, uintptr_t token, const kja_mesh_contact::Surface* surface = nullptr,
                     int hp_before = 0) {
        if (!kja_dismtrace::config.late_death || !landed || !alive || dead || !token ||
            death_token(e.target) != token ||
            !kja_dismfix01::landed_saber(kja_dism13l::saber(e.weapon_class), d.rolled, d.result, d.damage, 1) ||
            !kja_dismfix01::native_lethal((d.flags & KJA_CB_VF_KILLED) != 0, d.target_hp))
            return;
        const auto& r = cut_gate.hits[e.sequence % KJA_CB_EVENTS];
        if (r.why != kja_dism::WHY_NOT_DEAD_AFTER || r.damager != e.attacker ||
            !kja_dismfix01::within_receipt(kja_cb::now(), e.qpc, kja_cb::frequency()))
            return;
        for (auto& p : pending_deaths)
            if (!p.used) {
                p = {true,
                     party,
                     surface != nullptr,
                     cursor.session,
                     state.area_id,
                     token,
                     e,
                     surface ? *surface : kja_mesh_contact::Surface{},
                     hp_before,
                     int(d.damage)};
                if (diagnostic)
                    diagnostic("DISM13L death_wait target=%08x hit=%u native_hp=%d", e.target, e.sequence,
                               int(d.target_hp));
                return;
            }
        if (diagnostic)
            diagnostic("DISM13L death_refused target=%08x hit=%u reason=pending_full", e.target, e.sequence);
    }
    void reconcile_deaths(uint32_t peer_session) {
        const auto now = kja_cb::now(), freq = kja_cb::frequency();
        for (auto& p : pending_deaths) {
            if (!p.used) continue;
            const auto& e = p.hit;
            const auto& r = cut_gate.hits[e.sequence % KJA_CB_EVENTS];
            const bool scope = peer_session && p.session == peer_session && p.session == cursor.session &&
                               p.area == state.area_id && e.host_epoch == state.host_epoch &&
                               (state.flags & KJA_CB_ENABLED) && (state.flags & KJA_CB_DISMEMBER_CAPABLE) &&
                               state.combat_mode == KJA_COMBAT_ACTION && !faulted;
            const bool exact = r.session == p.session && r.epoch == e.host_epoch && r.sequence == e.sequence &&
                               r.target == e.target && r.generation == e.target_generation &&
                               r.attacker == e.attacker && r.qpc == e.qpc && !r.consumed &&
                               r.why == kja_dism::WHY_NOT_DEAD_AFTER;
            if (!scope || !exact || !kja_dismfix01::within_receipt(now, e.qpc, freq) ||
                death_token(e.target) != p.token) {
                p.used = false;
                if (diagnostic)
                    diagnostic("DISM13L death_refused target=%08x hit=%u reason=scope_identity_slot_or_deadline",
                               e.target, e.sequence);
                continue;
            }
            uint32_t damager = KJA_ITEM_NONE;
            const auto dead = death_observation(e.target, state.area_id, damager);
            if (dead < 0 || damager != e.attacker || (p.party && !actor_cut_source(e.attacker))) {
                p.used = false;
                if (diagnostic)
                    diagnostic("DISM13L death_refused target=%08x hit=%u reason=identity_or_attribution", e.target,
                               e.sequence);
                continue;
            }
            if (!dead) continue;
            const auto death = p;
            p.used = false;
            cut_gate.record(death.session, death.hit, true, true, true, damager, now, freq, death.party);
            if (diagnostic)
                diagnostic("DISM13L death_confirmed target=%08x hit=%u", death.hit.target, death.hit.sequence);
            if (kja_mdrag13s1::rag01_enabled) kja_mdrag13s1::rag01_death(death.hit.target, death.hit.target_generation);
            if (kja_mdrag13s1::droidrag53_hit &&
                kja_mdrag13s1::droidrag53_hit(
                    peer_session, state, death.hit, dismember,
                    {death.hp_before, death.damage, death.exchange ? &death.surface : nullptr})) {
                cut_gate.hits[death.hit.sequence % KJA_CB_EVENTS].consumed = true;
                continue;
            }
            if (death.exchange)
                present_exchange_receipt(death.hit, death.surface, "DUELDMG13O_late");
            else
                after_saber_kill(death.hit, "K2_lethal_late");
        }
    }
    int death_observation(uint32_t id, uint32_t area, uint32_t& damager, int* current_hp = nullptr) {
        __try {
            uintptr_t s = server(), c = s ? creature(s, id) : 0;
            if (!c || field<uint32_t>(c, 0x90) != area) return -1;
            damager = field<uint32_t>(c, 0x184);
            const int value = hp(c);
            if (current_hp) *current_hp = value;
            return value <= 0 ? 1 : 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return -1;
        }
    }
    bool current_identity() {
        __try {
            const auto s = server();
            if (!s) return false;
            const auto id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(s);
            const auto c = creature(s, id);
            return c && id == state.player_id && field<uint32_t>(c, 0x90) == state.area_id;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool testfix12l_diagnostics = true;
    bool ragdism_qual_trace = false;
    bool snapshot(const kja_k2_block& input) {
        __try {
            auto previous = state;
            state.entity_count = 0;
            state.player_id = KJA_ITEM_NONE;
            state.area_id = KJA_ITEM_NONE;
            uintptr_t srv = server();
            if (!srv) return false;
            uint32_t id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(srv);
            uintptr_t p = creature(srv, id);
            if (!p) return false;
            state.player_id = id;
            state.area_id = field<uint32_t>(p, 0x90);
            uintptr_t area = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(p);
            if (!area) return false;
            state.player_hp = hp(p);
            state.player_max_hp = hp(p, true);
            state.last_damager = field<uint32_t>(p, 0x184);
            if (previous.player_id == id && previous.area_id == state.area_id && state.player_hp < previous.player_hp &&
                state.last_damager != KJA_ITEM_NONE && state.last_damager != id)
                ++state.reaction_sequence;
            const bool active = enabled && !faulted && (input.flags & KJA_K2_PASSTHROUGH) &&
                                !(input.flags & KJA_K2_GUI_OPEN) && input.combat_mode == KJA_COMBAT_ACTION &&
                                input.player_owner == KJA_OWNER_JA;
            if (previous.player_id != id || previous.area_id != state.area_id || was_active != active) {
                if (testfix12l_diagnostics && diagnostic)
                    diagnostic(
                        "TESTFIX12L combat_epoch old=%u next=%u actor=%08x/%08x area=%08x/%08x active=%d/%d gui=%d flags=0x%X mode=%u owner=%u",
                        state.host_epoch, state.host_epoch + 1, previous.player_id, id, previous.area_id, state.area_id,
                        int(was_active), int(active), int((input.flags & KJA_K2_GUI_OPEN) != 0), input.flags,
                        input.combat_mode, input.player_owner);
                if (++state.host_epoch == 0) ++state.host_epoch;
                previous.entity_count = 0;
            }
            was_active = active;
            state.flags = active ? (KJA_CB_ENABLED | (native_damage ? KJA_CB_NATIVE_DAMAGE : 0)) : 0;
            if (active) state.flags = kja_melee::player_flags(state.flags, kja_melee::current_player_tier);
            if (active && kja_clash57_hook && kja_clash57_hook())
                state.flags |= 0x00100000u; // KJA_CB_CLASH_MOVES -> JA (no NPC auto-parry, no random lock)
            if (active && kja_meleefeat57_style)
                state.flags |= (uint32_t(kja_meleefeat57_style()) & 3u) << 21; // Z mode -> JA melee style (0x00600000)
            if (dismember && native_damage && active) {
                state.flags |= KJA_CB_DISMEMBER_CAPABLE;
                if (visible_cut_query && resolve_cut_query) state.flags |= kja_cut_query::Capability;
            }
            corpses.enter(state.area_id);
            state.combat_mode = input.combat_mode;
            if (!active) return true;
            // Fresh native actor, no feat ownership cache or packet ABI change.
            if (lock_feats) {
                kja_loadout current{};
                if (kja_equip::read(p, id, current))
                    state.flags |=
                        lock_feats(game_thread, state.host_epoch, p,
                                   kja_lock_feats::primary(current.right.weapon_class, current.left.weapon_class));
            }
            if (kja_meleefeat57_hook) kja_meleefeat57_hook(p, id, state.area_id); // Z melee feat mode -> CB01 roll
            const auto origin = field<kja_vec3>(p, 0x94);
            const uintptr_t ids = field<uintptr_t>(area, 0x194);
            const int count = field<int>(area, 0x198);
            if (count < 0 || count > 65536 || (!ids && count)) return false;
            float distances[KJA_CB_ENTITIES]{};
            // Read the area list without disturbing the script iterator at +1a0.
            for (int i = 0; i < count; ++i) {
                uint32_t target_id = field<uint32_t>(ids, i * 4);
                if (target_id == id) continue;
                uintptr_t c = creature(srv, target_id);
                if (!c || field<uint32_t>(c, 0x90) != state.area_id) continue;
                kja_cb_entity e{};
                e.object_id = target_id;
                e.hp = hp(c);
                if (e.hp <= 0) continue;
                // Only hostiles get JA hitboxes: friendlies and neutrals (plot NPCs) cannot be hurt.
                const bool summon50 = kja_companion_native::summon_saber_tag(c);
                // A spell-318 body can only enter JA as an ally.
                if (summon50 && !kja_companion_native::summon_saber_ally(srv, c, target_id, id)) continue;
                const bool party = summon50 || kja_companion_native::member(target_id);
                if (party && !kja_companion_native::snapshot_ready && !kja_tame_native::member(target_id)) continue;
                if (!party && !is_enemy(srv, target_id, id)) continue;
                e.feet = field<kja_vec3>(c, 0x94);
                const auto orient = field<kja_vec3>(c, 0xa0);
                e.yaw = std::atan2(orient.y, orient.x);
                e.flags = KJA_CB_ALIVE | (party ? kja_companion::Party : 0);
                // Live appearance spacing + identity-checked measured height.
                unsigned small_body_cm = 0;
                if (!kja_hb::size(c, e.radius, e.height, e.reserved, &small_body_cm)) continue;
                if (target_id == kja_speeder40_state::id &&
                    kja_speeder40_state::have_pos) { // The speeder's hitbox flies with it
                    const kja_vec3 sp50{kja_speeder40_state::pos[0], kja_speeder40_state::pos[1],
                                        kja_speeder40_state::pos[2]};
                    if (kja_cb::finite(sp50)) {
                        e.feet = sp50;
                        e.radius = std::max(e.radius, 2.8f);
                        e.height = std::max(e.height, 2.8f);
                    }
                }
                if (small_body_cm >= KJA_CB_CREATUREHULL50_MIN_CM && small_body_cm <= KJA_CB_CREATUREHULL50_MAX_CM)
                    e.flags |= small_body_cm << KJA_CB_CREATUREHULL50_SHIFT;
                if (!kja_cb::finite(e.feet)) continue;
                const float x = e.feet.x - origin.x, y = e.feet.y - origin.y, z = e.feet.z - origin.z;
                const float d = x * x + y * y + z * z;
                if (d > 1600.f) continue;
                uint32_t slot = state.entity_count;
                if (slot == KJA_CB_ENTITIES) {
                    slot = 0;
                    for (uint32_t n = 1; n < KJA_CB_ENTITIES; ++n)
                        if (distances[n] > distances[slot]) slot = n;
                    if (d >= distances[slot]) continue;
                } else
                    ++state.entity_count;
                e.generation = 0;
                for (uint32_t j = 0; j < previous.entity_count; ++j)
                    if (previous.entities[j].object_id == target_id) e.generation = previous.entities[j].generation;
                if (!e.generation && enemy.generation)
                    e.generation = enemy.generation(target_id); // Owned ids keep their generation
                if (!e.generation) {
                    if (++generation == 0) ++generation;
                    e.generation = generation;
                }
                kja_loadout load{};
                if (kja_equip::read(c, target_id, load)) {
                    e.weapon_class = load.right.weapon_class;
                    if (lock_feats)
                        e.flags |= lock_feats(game_thread, state.host_epoch, c,
                                              kja_lock_feats::primary(load.right.weapon_class, load.left.weapon_class));
                    if (kja_blade_class(e.weapon_class)) e.flags |= KJA_CB_SABER_DEFENDER;
                }
                state.entities[slot] = e;
                distances[slot] = d;
            }
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    void tick(const kja_k2_block& input) {
        if (!enabled || GetCurrentThreadId() != game_thread) return;
        if (!mapping.open()) return;
        if (!state.host_epoch) {
            state.host_epoch = uint32_t(kja_cb::now()) ^ GetCurrentProcessId();
            if (!state.host_epoch) state.host_epoch = 1;
        }
        state.qpc = kja_cb::now();
        throw_generations(); // Before snapshot drops the dead target
        if (!snapshot(input)) {
            state.flags = 0;
            state.entity_count = 0;
            was_active = false;
            if (++state.host_epoch == 0) ++state.host_epoch;
        }
        throw_tick(); // Saber-throw kills -> the K2 kill-path decision
        kja_fb::runtime.scope(state.host_epoch);
        if (mesh_frame) mesh_frame(state); // fresh host identity, before consuming contacts
        kja_tempo_native::frame(tempo, state.qpc, kja_cb::frequency(), state.area_id, diagnostic); // Unpaused clock
        kja_loadout blaster_gear{};
        kja_get_loadout(&input, &blaster_gear);
        kja_blaster_native::tick(state, blaster_gear);
        kja_heat_native::tick(state, blaster_gear, diagnostic); // Cfg out (flags 0 when heat01=0), JA status + cues in
        kja_cb_ja peer{};
        const bool peer_ready =
            kja_cb::read(mapping.data->ja, peer) && kja_cb::fresh(peer.qpc, state.qpc, kja_cb::frequency());
        reconcile_deaths(peer_ready ? peer.producer_session : 0);
        if (peer_ready) {
            kja_cb_event event{};
            kja_loadout gear{};
            kja_get_loadout(&input, &gear);
            int in_hp = state.player_hp; // Player HP before the next incoming roll of this batch (Min1HP guard)
            for (unsigned n = 0; n < KJA_CB_EVENTS && cursor.next(peer, event); ++n) {
                kill364::ContactScope contactScope364;
                if (mesh_refine) mesh_refine(cursor.session, state, event); // both GP1110 cut variants
                const bool summon = event.reserved == aj328::contact;
                aj328::Claim claim{cursor.session, event.critical_hint >> 1, event.attack_token, event.attacker,
                                   event.target,   event.target_generation,  event.host_epoch,   event.qpc};
                if (summon) {
                    if (!aj328::validate ||
                        (!kja_blade_class(event.weapon_class) && event.weapon_class != KJA_W_NONE) ||
                        event.kind != kja_cb::kind(event.weapon_class) || event.result != KJA_CB_LANDED ||
                        !aj328::validate(claim, aj328::inspect, 0, 0)) {
                        state.ack_session = cursor.session;
                        state.ack_sequence = cursor.sequence;
                        kja_cb::write(mapping.data->k2, state);
                        continue;
                    }
                    event.critical_hint &= 1u;
                    event.reserved = 0;
                }
                const bool ajPrivate = (event.reserved & 0xfffffff8u) == aj308::contact;
                const unsigned ajSeat = event.reserved & 7u;
                aj308_sink::Request ajRequest{ajSeat - 1,    cursor.session,          event.host_epoch,
                                              state.area_id, state.player_id,         event.attacker,
                                              event.target,  event.target_generation, event.loadout_revision,
                                              event.item_id, event.attack_token};
                if (ajPrivate) {
                    if (!ajSeat || state.combat_mode != KJA_COMBAT_ACTION || event.kind != KJA_CB_SABER ||
                        event.weapon_class != KJA_W_SABER || event.hand || event.result != KJA_CB_LANDED ||
                        !aj308_sink::check(ajRequest, aj308_sink::Stage::admit)) {
                        state.ack_session = cursor.session;
                        state.ack_sequence = cursor.sequence;
                        kja_cb::write(mapping.data->k2, state);
                        continue;
                    }
                    event.reserved = kja_companion::Contact | ajSeat;
                }
                if (event.kind == KJA_CB_DISMEMBER || event.kind == kja_cut_query::Kind) {
                    state.ack_session = cursor.session;
                    state.ack_sequence = cursor.sequence;
                    kja_cb::write(mapping.data->k2, state);
                    const bool query = event.kind == kja_cut_query::Kind;
                    const auto probe = query ? kja_cut_query::decode(event) : kja_cut_query::Query{};
                    if (query && (!(state.flags & kja_cut_query::Capability) ||
                                  !kja_cut_query::valid(probe, kja_cb::now(), kja_cb::frequency()))) {
                        if (diagnostic)
                            diagnostic("DISMEMBER query_refused target=%08x reason=wire_or_capability", probe.target);
                        continue;
                    }
                    auto cut = query ? kja_cut_query::cut(probe) : kja_dism::decode(event);
                    if (pending_proposal(cut)) continue; // host owns the authenticated deferred receipt
                    // Same accept/add decisions; each refusal is counted apart and named.
                    uint8_t why = kja_dism::WHY_OK;
                    if (faulted) {
                        why = kja_dism::WHY_FAULTED;
                        ++cuts_faulted;
                    } else if (!cut_gate.accept(cursor.session, cut, state, kja_cb::now(), kja_cb::frequency(), &why,
                                                actor_cut_source(cut.attacker)))
                        ++cuts_rejected;
                    // Query resolution cannot touch live actors: the SAME lethal receipt Gate above must accept first.
                    else if (query && (!resolve_cut_query || !resolve_cut_query(cursor.session, state, probe, cut)))
                        continue;
                    else {
                        forget_assist51(cut.target, cut.target_generation);
                        present_cut(cut, "JA_proposal");
                    }
                    if (why != kja_dism::WHY_OK) reject_cut(cut, why);
                    continue; // NEVER send DISMEMBER to the native damage path
                }
                const auto melee_event = event;
                const bool melee_refused = kja_melee::veto && kja_melee::veto(event);
                event = kja_melee::canonical(event, state.player_id);
                // Every NPC -> player contact is counted once in the incoming funnel (status line only).
                const bool in_candidate = event.attacker != state.player_id && event.target == state.player_id;
                kja_cb::DamageRequest req{};
                bool valid = !kja_companion::tagged(event) && !kja_enemy03::contact(event) &&
                             !kja_enemy02::tagged(event.reserved) &&
                             kja_cb::request(event, state, gear, state.qpc, kja_cb::frequency(), req);
                // NPC->player contacts (K2 rolls with the NPC as attacker) and player kicks (hand=2).
                int routed = 0;
                if (!valid && !summon && enemy.route) {
                    routed = enemy.route(event, state, gear, state.qpc, kja_cb::frequency(), req);
                    valid = routed != 0;
                }
                if (!valid && !summon &&
                    kja_blaster::reflected_request(event, state, gear, state.qpc, kja_cb::frequency(),
                                                   enemy.owns_id && enemy.owns_id(event.attacker), req)) {
                    valid = true;
                    routed = 2;
                }
                const bool route_ok = valid; // DAMAGE01 funnel
                // No ENEMY03 IN roll appears in any session log). Brain contacts skip it; ENEMY03 contacts skip it only
                // with [kja] enemy03_contact_rolls=1. Pure predicate, CTest-covered. Without [kja] capability the
                // preset rolls ENEMY03 contacts of pose-mapped humanoid attackers only (kja_lethality::humanoid_body);
                // non-humanoid ones are counted as melee_held.
                const bool e03_tag = event.reserved == kja_eai05::Enemy03ContactTag;
                const bool e03_body = e03_tag && kja_lethality::melee.mode == kja_lethality::MeleeHumanoid &&
                                      kja_lethality::humanoid_body && kja_lethality::humanoid_body(event.attacker);
                const bool melee_tagged =
                    event.reserved == kja_ranged02::BashTag ||
                    kja_eai05::skips_metadata_gate(event.reserved,
                                                   kja_lethality::enemy03_rolls(kja_eai05::enemy03_contact_rolls(),
                                                                                kja_lethality::melee.mode, e03_body));
                if (e03_tag && in_candidate && valid && !melee_tagged &&
                    kja_lethality::melee.mode == kja_lethality::MeleeHumanoid)
                    ++kja_lethality::melee.held;
                if (valid && !kja_companion::tagged(event) && !melee_tagged &&
                    (kja_enemy02::tagged(event.reserved) ? (!kja_blaster_native::enabled || kja_blaster_native::faulted)
                                                         : !kja_blaster_native::metadata(event, req, state)))
                    valid = false;
                const bool speeder50w_target = kja_speeder40_state::id != 0 && req.target == kja_speeder40_state::id;
                const bool mesh_queried = valid && mesh_confirm && !speeder50w_target;
                const int mesh_status = mesh_queried ? mesh_confirm(cursor.session, state, event, req)
                                                     : 1; // Its hull box, not the hidden pilot's mesh
                // A cold requested actor captures at its next native draw. Keep the coarse event and adjacent cut in
                // the existing unacked ring for at most 50 ms; no roll, token charge or verdict yet.
                if (mesh_status == 2) {
                    --cursor.sequence;
                    break;
                }
                const bool mesh_miss = mesh_status == 0;
                if (mesh_miss) valid = false; // no triangle => no native dispatch or tempo charge
                const auto& walker = walker_balance::walker;
                bool trace_walker = false;
                if (diagnostic && event.kind == KJA_CB_BLASTER && walker.id && event.target == walker.id &&
                    state.area_id == walker.area) {
                    const auto server = kja_cb_native::server();
                    trace_walker = server && walker.matches(event.target, state.area_id,
                                                            kja_cb_native::creature(server, event.target));
                }
                const bool gate_ok = valid; // DAMAGE01 funnel
                if (valid && kja_companion::party(state, req.attacker) && kja_companion::party(state, req.target) &&
                    (kja_companion_native::summon_saber_ally(req.attacker, state.player_id) ||
                     kja_companion_native::summon_saber_ally(req.target, state.player_id)))
                    valid = false;
                if (valid && (kja_companion_native::member(req.attacker) && kja_companion_native::member(req.target)))
                    valid = false;
                if (valid) routed = kja_companion::direction(state, req.attacker, req.target);
                const bool hkPunch =
                    valid && routed == 2 && event.reserved == kja_ranged02::BashTag && req.item_id == KJA_ITEM_NONE;
                const bool incoming = routed == 2, unarmed = valid && (event.hand == KJA_NPC_HAND_KICK || hkPunch);
                if (valid && incoming && !unarmed && req.item_id != KJA_ITEM_NONE &&
                    kja_mdrag13s1::droidparts53_disarmed &&
                    kja_mdrag13s1::droidparts53_disarmed(state, req.attacker, req.hand))
                    valid = false;
                if (valid && enemy.duel_veto && enemy.duel_veto(event, req, gear, incoming))
                    valid = false; // Duel rules / floors (rejected, no roll)
                if (melee_refused) valid = false;
                const bool veto_ok = valid; // DAMAGE01 funnel (party-on-party, ECHANI01 duel floors, MELEE01 veto)
                DamageOptions options{};
                options.summon = summon ? &claim : nullptr;
                options.aj308 = ajPrivate ? &ajRequest : nullptr;
                options.incoming = incoming;
                options.unarmed = unarmed;
                options.hk_punch = hkPunch;
                options.rancor02_escape = valid && held_saber && held_saber(req.attacker, req.target);
                options.unarmed_damage =
                    hkPunch ||
                    (unarmed && !(event.attack_token & 0x80000000u) && enemy.kick_damage &&
                     enemy.kick_damage()); // MDMOVE13S1 armed kick/shove: roll, then native save; no weapon damage
                options.blaster13l_party = valid && req.kind == KJA_CB_BLASTER &&
                                           kja_companion::direction(state, req.attacker, req.target) == 1;
                options.target_posed =
                    valid && (req.target == state.player_id || (enemy.owns_id && enemy.owns_id(req.target)));
                // Publish acknowledgement before native dispatch. A fault is NOT retried.
                state.ack_session = cursor.session;
                state.ack_sequence = cursor.sequence;
                kja_cb::write(mapping.data->k2, state);
                kja_cb::NativeVerdict detail{};
                int result = -1;
                bool fault = false;
                uint32_t slice_receipt = 0;                      // One cue per consumed accepted contact
                if (valid && !current_identity()) valid = false; // Callbacks may switch the controlled body mid-batch
                if (valid && summon && !aj328::validate(claim, aj328::spend, 0, 0)) valid = false;
                const bool identity_ok = valid; // DAMAGE01 funnel
                // (R16): a contact without a round token is not rolled; it is presented as defended below. One roll per
                // burst group of an outgoing heat-family attacker; the group's later contacts echo its verdict. K2 says
                // the melee target is helpless (stun / paralysis / stasis / sleep, choke, fear, knockdown, whirlwind).
                const uint32_t stunblock13o_guard = valid && native_damage && !faulted && req.kind != KJA_CB_BLASTER
                                                        ? kja_stunblock13o::helpless(req.target, req.attacker, incoming)
                                                        : 0u;
                // The stab-down from on top of a large creature (JA stamp) is not paced and not rolled.
                const bool top_stab = !summon && !options.rancor02_escape && valid && native_damage && !faulted &&
                                      !incoming && !unarmed && req.kind != KJA_CB_BLASTER &&
                                      kja_cb_native::top_stab_cfg && kja_cb_native::creature_top_stab &&
                                      kja_cb_native::creature_top_stab(req.target);
                // Every blade contact of the player's special saber move is a hit (no pacing token, no d20).
                const bool special48 = !top_stab && !summon && !options.rancor02_escape && valid && native_damage &&
                                       !faulted && !incoming && !unarmed && req.kind != KJA_CB_BLASTER &&
                                       req.attacker == state.player_id && kja_cb_native::special48_cfg &&
                                       kja_cb_native::special48_swing && kja_cb_native::special48_swing();
                // The player's stab-down at an enemy on the ground is a hit (no pacing token, no d20). [kja]
                // ground_stab_autohit
                const bool stabdown56 = !top_stab && !special48 && !summon && !options.rancor02_escape && valid &&
                                        native_damage && !faulted && !incoming && !unarmed &&
                                        req.kind != KJA_CB_BLASTER && req.attacker == state.player_id &&
                                        kja_cb_native::stabdown56_cfg && kja_cb_native::stabdown56_swing &&
                                        kja_cb_native::stabdown56_swing();
                // No pacing token, no d20 on the speeder boss.
                const bool speeder50w = speeder50w_target && !top_stab && !special48 && !summon && valid &&
                                        native_damage && !faulted && !incoming;
                const bool close53 = valid && incoming && kja_enemy::droidclose53_routed(event);
                const bool heat_group_echo = valid && native_damage && !faulted && tempo.cfg.enabled &&
                                             kja_heat_native::group_skip(event, req, incoming);
                const auto tempo_charge =
                    valid && native_damage && !faulted && !heat_group_echo && !top_stab && !special48 && !stabdown56 &&
                            !speeder50w && !close53 && !kja_stunblock13o::roll_every(stunblock13o_guard, incoming)
                        ? kja_tempo_native::charge(tempo, event, req, state, gear, unarmed, incoming)
                        : kja_tempo::Charge{};
                const bool tempo_defended = heat_group_echo || (tempo_charge.bucketed && !tempo_charge.granted);
                if (tempo_charge.bucketed && tempo_charge.granted) kja_heat_native::group_rolled(event, req, incoming);
                char tempo_text[112];
                kja_tempo::describe(tempo.cfg, tempo_charge, tempo_text, sizeof tempo_text);
                const bool dispatch = valid && native_damage && !faulted && !tempo_defended &&
                                      !(kja_mdrag13s1::protect_huyang && kja_mdrag13s1::protect_huyang(req.target));
                const bool trace_blade = diagnostic && (event.kind == KJA_CB_SABER || event.kind == KJA_CB_MELEE) &&
                                         kja_blade_class(event.weapon_class) && enemy.owns_id &&
                                         enemy.owns_id(event.target);
                int target_hp_before = -1;
                kill364::Body& originalBody364 = kill364::contact;
                auto presentation364 = [&]() { return kill364::current(originalBody364); };
                const bool droid_candidate53 = dispatch && droid_vfx53 && droid_impact50 &&
                                               (req.kind == KJA_CB_SABER || req.kind == KJA_CB_BLASTER ||
                                                req.kind == KJA_CB_CONTACT || req.kind == KJA_CB_MELEE) &&
                                               droid_impact50(req.target);
                if (dispatch) {
                    originalBody364 = kill364::resolve(req.target);
                    cancel_pending(req.target); // any intervening dispatched hit invalidates attribution
                    uint32_t damager = KJA_ITEM_NONE;
                    const bool saber_event = event.kind == KJA_CB_SABER && req.kind == KJA_CB_SABER &&
                                             kja_dism13l::saber(event.weapon_class);
                    const auto cut_token = saber_event ? death_token(req.target) : 0;
                    const bool was_alive =
                        death_observation(req.target, state.area_id, damager, &target_hp_before) == 0;
                    kja_cb_native::top_stab_now = top_stab;
                    kja_cb_native::special48_now = stabdown56 || special48 || speeder50w; // K2 automatic hit
                    const bool mdrag13s1_native_sharp = kja_mdrag13s1::dismember && kja_mdrag13s1::sharp &&
                                                        req.attacker == event.attacker && req.target == event.target &&
                                                        kja_mdrag13s1::sharp(event);
                    if (manual_guard149_contact && incoming && req.target == state.player_id && !unarmed && !top_stab &&
                        !stunblock13o_guard && !options.rancor02_escape && req.source == KJA_ITEM_NONE)
                        options.manual_guard149 =
                            manual_guard149_contact(state, cursor.session, event, req.kind == KJA_CB_BLASTER);
                    result = damage(req, state.area_id, fault, detail, options);
                    if (!fault && result > 0 && detail.rolled && (detail.flags & KJA_CB_VF_KILLED))
                        kill364::confirmed(req.target, event.target_generation, event.sequence);
                    if (hkPunch && diagnostic)
                        diagnostic(
                            "HKTACTIC181 verdict host=%u area=%08x id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u rolled=%d natural=%u damage=%d fault=%d",
                            state.host_epoch, state.area_id, event.attacker,
                            enemy.generation ? enemy.generation(event.attacker) : 0, event.loadout_revision,
                            event.attack_token, event.target, event.target_generation, int(detail.rolled),
                            unsigned(detail.natural), int(detail.damage), int(fault));
                    kja_cb_native::top_stab_now = false;
                    kja_cb_native::special48_now = false;
                    if (!fault && detail.rolled && req.kind == KJA_CB_BLASTER && options.blaster13l_party &&
                        diagnostic) {
                        const auto& bl13 = kja_heat_keys::k();
                        const bool saber = (detail.flags & KJA_CB_VF_BLADE_DEFENDER) != 0;
                        const int pct = bl13.blaster13l_balance && !saber && req.source == KJA_ITEM_NONE
                                            ? bl13.blaster13l_damage_pct
                                            : 100;
                        static uint32_t actor = KJA_ITEM_NONE, weapon = ~0u;
                        static int previous = -1, blade = -1;
                        if (actor != req.attacker || weapon != event.weapon_class || previous != pct ||
                            blade != int(saber)) {
                            actor = req.attacker;
                            weapon = event.weapon_class;
                            previous = pct;
                            blade = int(saber);
                            diagnostic(
                                "BLASTER13L damage_policy actor=%08x class=%u pct=%d saber_guard=%d native_roll=1 heat_unchanged=1",
                                actor, weapon, pct, int(saber));
                        }
                    }
                    if (held_saber_result && presentation364())
                        held_saber_result(cursor.session, event, result, fault, detail);
                    if (!fault && detail.rolled && req.kind == KJA_CB_MELEE)
                        kja_unarmed355::note(req.target, int(detail.damage) > 0 ? 1 : 2,
                                             double(kja::now()) / double(kja::frequency()));
                    if (top_stab && diagnostic)
                        diagnostic("TOPSTAB01 stab from on top: target=%08x automatic hit, no tempo token", req.target);
                    if (speeder50w && diagnostic)
                        diagnostic("SPEEDER50W automatic hit target=%08x kind=%u result=%d damage=%d hp=%d fault=%d",
                                   req.target, unsigned(req.kind), result, int(detail.damage), int(detail.target_hp),
                                   int(fault));
                    if (special48 && diagnostic)
                        diagnostic(
                            "SPECIAL48 special move swing: target=%08x automatic hit result=%d damage=%d fault=%d",
                            req.target, result, int(detail.damage), int(fault));
                    if (stabdown56 && diagnostic)
                        diagnostic("STABDOWN56 ground stab: target=%08x automatic hit result=%d damage=%d fault=%d",
                                   req.target, result, int(detail.damage), int(fault));
                    if (!fault && kja_melee::after_hit && presentation364()) {
                        kja_melee::after_hit(melee_event, result, detail);
                        kill364::mark("melee_after_hit");
                    }
                    int observed_hp = 0;
                    const bool samePresentation364 = presentation364();
                    if (!samePresentation364) kill364::refused("post_damage", originalBody364, "presentation_changed");
                    const bool dism50_trace =
                        diagnostic && testfix12l_diagnostics && event.attacker == state.player_id &&
                        event.kind == KJA_CB_SABER && kja_dism13l::saber(event.weapon_class) &&
                        (fault || (detail.rolled && (detail.damage > 0 || (detail.flags & KJA_CB_VF_KILLED))));
                    const int post_state =
                        fault || !kill364::same_actor(originalBody364, kill364::resolve(req.target))
                            ? -1
                            : death_observation(req.target, state.area_id, damager,
                                                (ragdism_qual_trace || dism50_trace) ? &observed_hp : nullptr);
                    const bool dead = post_state == 1;
                    kill364::mark("death_observation");
                    if (ragdism_qual_trace && diagnostic && was_alive && post_state >= 0 && result > 0 &&
                        detail.rolled && int(detail.damage) > 0 && req.attacker == event.attacker &&
                        req.target == event.target) {
                        const char* weapon = req.kind == KJA_CB_BLASTER                                      ? "blaster"
                                             : req.kind == KJA_CB_SABER && event.weapon_class == KJA_W_SABER ? "saber"
                                                                                                             : "other";
                        diagnostic(
                            "RAGDISMQUAL01 damage session=%u epoch=%u area=%08x target=%08x generation=%u hit=%u attacker=%08x damager=%08x item=%08x weapon=%s hp_before=%d hp_after=%d dead=%d",
                            cursor.session, event.host_epoch, state.area_id, event.target, event.target_generation,
                            event.sequence, req.attacker, damager, req.item_id, weapon, target_hp_before, observed_hp,
                            int(dead));
                    }
                    if (kja_mdrag13s1::rag01_enabled && was_alive && dead && presentation364()) {
                        kja_mdrag13s1::rag01_death(req.target, event.target_generation);
                        const auto w = event.weapon_class;
                        if (req.kind == KJA_CB_BLASTER && detail.rolled && detail.damage > 0 &&
                            damager == req.attacker && req.target == event.target &&
                            (w == KJA_W_PISTOL || w == KJA_W_RIFLE || w == KJA_W_REPEATER) &&
                            kja_blaster13n_hook::death_cue && presentation364())
                            kja_blaster13n_hook::death_cue(req.attacker, req.target, event.target_generation,
                                                           event.point);
                    }
                    cut_weapon[event.sequence % KJA_CB_EVENTS] = event.weapon_class;
                    cut_base[event.sequence % KJA_CB_EVENTS] =
                        req.attacker == state.player_id ? (event.hand ? gear.left : gear.right).base_item : 0xffffffffu;
                    mdrag13s1_sharp[event.sequence % KJA_CB_EVENTS] = mdrag13s1_native_sharp;
                    cut_colour[event.sequence % KJA_CB_EVENTS] = (event.hand ? gear.left : gear.right).color;
                    const bool party_source =
                        routed == 1 && req.attacker == event.attacker && req.target == event.target &&
                        companion51(event.attacker); // Includes validated owned companion routes without a COMP01a tag
                    const bool actor_source =
                        party_source || (kja_dismloc13p::enabled && routed != 0 && req.attacker == event.attacker &&
                                         req.target == event.target && actor_cut_source(event.attacker));
                    const bool exact_saber = saber_event && cut_token && death_token(req.target) == cut_token &&
                                             req.attacker == event.attacker && req.target == event.target &&
                                             req.hand == event.hand && req.item_id == event.item_id;
                    const bool landed_cut =
                        !fault && presentation364() &&
                        (event.kind == KJA_CB_SABER
                             ? exact_saber && kja_dismfix01::landed_saber(true, detail.rolled, detail.result,
                                                                          detail.damage, result)
                             : result > 0);
                    cut_gate.record(cursor.session, event, landed_cut, was_alive, dead, damager, kja_cb::now(),
                                    kja_cb::frequency(), actor_source);
                    if (landed_cut && exact_saber && was_alive && post_state == 0 && damager == event.attacker)
                        remember_assist51(event, originalBody364, cut_colour[event.sequence % KJA_CB_EVENTS]);
                    const auto dism50_receipt =
                        dism50_trace ? cut_gate.hits[event.sequence % KJA_CB_EVENTS] : kja_dism::Gate::Receipt{};
                    const uint32_t dism50_area = state.area_id;
                    const bool dism50_capable = (state.flags & KJA_CB_DISMEMBER_CAPABLE) != 0;
                    const bool dism50_selector = kja_dismtrace::config.enabled && propose_saber_kill;
                    if (exact_saber)
                        queue_death(event, detail, landed_cut, was_alive, dead, actor_source, cut_token, nullptr,
                                    target_hp_before);
                    if (receipt_observer && presentation364()) {
                        receipt_observer(cursor.session, event, cut_gate.hits[event.sequence % KJA_CB_EVENTS], state);
                        kill364::mark("receipt_observer");
                    }
                    kja_dism13m::note_finisher(cursor.session, event.sequence,
                                               top_stab); // Big-creature heads need the stab from on top
                    bool droidPart53 = false;
                    if (!fault && result > 0 && detail.rolled && detail.damage > 0 && was_alive && post_state >= 0 &&
                        req.attacker == event.attacker && req.target == event.target && damager == event.attacker &&
                        (req.kind != KJA_CB_SABER || landed_cut) && presentation364() &&
                        kja_mdrag13s1::droidrag53_hit) {
                        auto strike53 = event;
                        strike53.kind = req.kind;
                        strike53.point = req.point;
                        const bool handled =
                            kja_mdrag13s1::droidrag53_hit(cursor.session, state, strike53, dismember,
                                                          {target_hp_before, int(detail.damage), nullptr, !dead});
                        droidPart53 = dead && handled;
                        if (droidPart53) cut_gate.hits[event.sequence % KJA_CB_EVENTS].consumed = true;
                    }
                    if (!droidPart53 && presentation364()) after_saber_kill(event); // Exact synchronous lethal receipt
                    if (was_alive && dead && presentation364()) poll_assist51(cursor.session, event.target);
                    if (dism50_trace) {
                        const auto& receipt = dism50_receipt;
                        diagnostic("DISM50 swing session=%u epoch=%u area=%08x hit=%u target=%08x gen=%u attacker=%08x "
                                   "weapon=%u item=%08x mesh=%d exact=%d presentation_same=%d fault=%d "
                                   "native_return=%d rolled=%d result=%u damage=%d native_hp=%d native_killed=%d "
                                   "alive_before=%d hp_before=%d death_obs=%d hp_after=%d damager=%08x "
                                   "landed=%d lethal=%d receipt=%s lat_ms=%u capability=%d selector=%d",
                                   receipt.session, event.host_epoch, dism50_area, event.sequence, event.target,
                                   event.target_generation, event.attacker, unsigned(event.weapon_class), event.item_id,
                                   mesh_status, int(exact_saber), int(samePresentation364), int(fault), result,
                                   int(detail.rolled), unsigned(detail.result), int(detail.damage),
                                   int(detail.target_hp), int((detail.flags & KJA_CB_VF_KILLED) != 0), int(was_alive),
                                   target_hp_before, post_state, observed_hp, damager, int(landed_cut),
                                   int(receipt.lethal), kja_dism::reason_name(receipt.why), receipt.lat_ms,
                                   int(dism50_capable), int(dism50_selector));
                    }
                    if (result > 0)
                        ++state.accepted;
                    else if (result == 0) {
                        ++state.accepted;
                        ++state.reserved[1];
                    } else
                        ++state.rejected;
                    if (fault) {
                        faulted = true;
                        ++state.faults;
                        state.flags = 0;
                    }
                    if (!fault && detail.rolled)
                        kja_heat_native::note_rolled(req, event, int(detail.result), int(detail.damage),
                                                     incoming); // Echo memory
                    if (saber_feedback && presentation364() &&
                        kja_sabervfx::damaging(dispatch, fault, result, detail.rolled, unsigned(detail.result),
                                               int(detail.damage), req.kind))
                        saber_feedback(cursor.session, event.sequence, req.point, unsigned(detail.result),
                                       int(detail.damage), dead, req.attacker, req.hand, req.target);
                    if (presentation364() &&
                        kja_slice::accepted(dispatch, fault, result, detail.rolled, int(detail.result), req.kind))
                        slice_receipt = kja_fb::runtime.slice(req.point, req.attacker, req.target, state.area_id,
                                                              cursor.session, event.sequence, int(detail.result));
                    // Feedback is independent of damage success/fault bookkeeping and cannot reroll.
                    if (kja_fb::confirmed_feedback(dispatch, fault, result, detail.rolled) && presentation364()) {
                        const auto& weapon = req.hand ? gear.left : gear.right;
                        // An incoming contact takes the NPC hand's base item (grant record), a kick none.
                        const uint32_t source = req.source == KJA_ITEM_NONE ? req.attacker : req.source;
                        const uint32_t base =
                            unarmed ? KJA_BASE_NONE
                            : source == state.player_id
                                ? weapon.base_item
                                : (enemy.base_item ? enemy.base_item(source, req.hand) : KJA_BASE_NONE);
                        kja_fb::Contact contact{req.attacker,
                                                req.target,
                                                req.hand,
                                                req.kind,
                                                req.item_id,
                                                base,
                                                event.target_generation,
                                                req.point,
                                                (detail.flags & guard_runtime149::Verdict)
                                                    ? (req.kind == KJA_CB_BLASTER ? KJA_CB_DEFLECT : KJA_CB_MISS)
                                                    : int(detail.result)};
                        contact.posed = options.target_posed;
                        contact.slice = slice_receipt != 0;
                        contact.audio_token = event.sequence;
                        if (!kja_stunblock13o::quiet_miss(stunblock13o_guard, int(detail.result)) &&
                            kja_fb::runtime.play(contact, state.area_id))
                            slice_receipt = kja_slice::native_contact_receipt;
                    }
                } else if (tempo_defended) {
                    if (req.kind == KJA_CB_MELEE)
                        kja_unarmed355::note(req.target, 2, double(kja::now()) / double(kja::frequency()));
                    // Heat-family contacts over the roll budget echo the last K2 verdict (no MISS text, no damage)
                    if (!kja_heat_native::present_defended(req, event, state, gear, incoming))
                        if (!kja_stunblock13o::quiet_miss(stunblock13o_guard, KJA_CB_MISS)) // (tempo_roll=0 only)
                            kja_tempo_native::present(tempo, req, event, state, gear, unarmed, options.target_posed);
                } else
                    ++state.rejected;
                auto verdict = kja_cb::build_verdict(event, state.host_epoch, cursor.session, valid, native_damage,
                                                     faulted, fault, dispatch, result, detail, kja_cb::now());
                verdict.reserved = slice_receipt; // SLICE01 receipt: audio only; never changes the verdict or damage
                if (tempo_defended)
                    kja_tempo::defend(verdict, req.target_flags,
                                      kja_tempo::target_hp(state, req.target)); // MISS, natural 0
                kja_stunblock13o::strip(verdict,
                                        stunblock13o_guard); // No BLADE_DEFENDER / K2_PARRY on a helpless target
                if (mesh_miss) verdict.flags |= 0x10;        // MESHCOLL01 TriangleMissFlag; re-arm the unspent JA swing
                // Share the presentation receipt word with SLICE01's low 31 bits.
                const bool droid_receipt50 = !mesh_miss && verdict.status == KJA_CB_VS_ROLLED && verdict.damage > 0 &&
                                             presentation364() &&
                                             (req.kind == KJA_CB_BLASTER || req.kind == KJA_CB_SABER ||
                                              req.kind == KJA_CB_CONTACT || req.kind == KJA_CB_MELEE) &&
                                             droid_impact50 && droid_impact50(req.target);
                if (droid_receipt50) verdict.reserved |= 0x80000000u;
                // DROIDVFX53 uses the accepted host verdict, independently of the bolt END matcher.
                const bool droid_shown53 = droid_candidate53 && verdict.status == KJA_CB_VS_ROLLED &&
                                           verdict.damage > 0 && verdict.result >= KJA_CB_HIT &&
                                           verdict.result <= KJA_CB_AUTO && presentation364() &&
                                           droid_vfx53(req.point, req.attacker, req.target, event.sequence, req.kind,
                                                       (verdict.flags & KJA_CB_VF_KILLED) != 0);
                if (!droid_shown53 && droid_receipt50 && !incoming && req.kind != KJA_CB_BLASTER &&
                    req.kind != KJA_CB_SABER && kja_blaster13n_hook::droid_melee)
                    kja_blaster13n_hook::droid_melee(req.point, event.sequence, detail.result == 2);
                // A landed melee-WEAPON hit on a non-droid -> g62_spray (weapon class filtered in the hook)
                if (!droid_shown53 && !droid_receipt50 && !mesh_miss && kja_blaster13n_hook::gore62_melee &&
                    presentation364() && (req.kind == KJA_CB_MELEE || req.kind == KJA_CB_CONTACT) &&
                    verdict.status == KJA_CB_VS_ROLLED && verdict.damage > 0 && verdict.result >= KJA_CB_HIT &&
                    verdict.result <= KJA_CB_AUTO && !(droid_impact50 && droid_impact50(req.target)))
                    kja_blaster13n_hook::gore62_melee(req.point, req.target, event.weapon_class, event.sequence,
                                                      (verdict.flags & KJA_CB_VF_KILLED) != 0);
                if (incoming) verdict.flags |= KJA_CB_VF_INCOMING; // After build_verdict, any status
                const bool emit_blaster_miss =
                    detail.rolled && !fault && req.kind == KJA_CB_BLASTER && detail.result == KJA_CB_MISS;
                if (emit_blaster_miss) kja_blaster_native::miss_text(req.target, state.area_id);
                if (trace_walker) {
                    diagnostic(
                        "WALKHIT57 session=%u epoch=%u seq=%u shot=%u actor=%08x target=%08x area=%08x mesh=%s dispatch=%d rolled=%d d20=%u bonus=%d def=%u result=%u damage=%d hp=%d->%d miss_text=%d",
                        cursor.session, event.host_epoch, event.sequence, event.attack_token, event.attacker,
                        event.target, state.area_id,
                        !mesh_queried ? "unqueried"
                        : mesh_miss   ? "miss"
                                      : "admitted",
                        int(dispatch), int(detail.rolled && !fault), unsigned(detail.natural), int(detail.bonus),
                        unsigned(detail.defense), unsigned(detail.result), int(detail.damage), target_hp_before,
                        detail.rolled && !fault ? int(detail.target_hp) : -1, int(emit_blaster_miss));
                }
                if (kja_blaster13n_hook::verdict && req.kind == KJA_CB_BLASTER && !heat_group_echo &&
                    ((dispatch && !fault && detail.rolled) || tempo_defended || mesh_miss)) // Presentation only
                {
                    const bool manual_guard = (verdict.flags & guard_runtime149::Verdict) != 0;
                    const int result = mesh_miss        ? -2
                                       : tempo_defended ? 0
                                       : manual_guard   ? KJA_CB_DEFLECT
                                                        : int(detail.result);
                    if (!kja_blaster13n_hook::exact_verdict ||
                        !kja_blaster13n_hook::exact_verdict(
                            cursor.session, event.host_epoch, event.sequence, req.attacker, req.target, event.point,
                            result, int(detail.damage), (verdict.flags & KJA_CB_VF_KILLED) != 0))
                        if (!manual_guard)
                            kja_blaster13n_hook::verdict(req.attacker, req.target, event.point, result,
                                                         int(detail.damage), (verdict.flags & KJA_CB_VF_KILLED) != 0);
                }
                if (diagnostic && options.manual_guard149 && detail.rolled && !fault)
                    diagnostic(
                        "GUARDRUNTIME149 settle session=%u epoch=%u seq=%u token=%u kind=%u raw=%u d20=%u guarded=%d damage=%d hp=%d",
                        cursor.session, event.host_epoch, event.sequence, event.attack_token, req.kind,
                        unsigned(detail.result), unsigned(detail.natural),
                        int((detail.flags & guard_runtime149::Verdict) != 0), int(detail.damage),
                        int(detail.target_hp));
                if (diagnostic && detail.rolled && !fault)
                    diagnostic(
                        "combat: dir=%s kind=%s attacker=%08x target=%08x d20=%u bonus=%d def=%u result=%u dmg=%d hp=%d reflected=%d feat_family=%u%s seq=%u session=%u",
                        incoming ? "IN" : "OUT",
                        req.kind == KJA_CB_BLASTER ? "ranged"
                        : unarmed                  ? "kick"
                                                   : "melee",
                        req.attacker, req.target, unsigned(detail.natural), int(detail.bonus), unsigned(detail.defense),
                        unsigned(detail.result), int(detail.damage), int(detail.target_hp), req.source != KJA_ITEM_NONE,
                        req.ranged_family, tempo_text, event.sequence, cursor.session);
                if (diagnostic && detail.rolled && !fault && valid && incoming && req.kind == KJA_CB_BLASTER &&
                    kja_tempo_native::droidgear53_mode &&
                    kja_tempo_native::droidgear53_mode(req.attacker, req.ranged_family, true))
                    diagnostic("DROIDGEAR53 roll id=%08x target=%08x seq=%u mode=%u d20=%u result=%u dmg=%d",
                               req.attacker, req.target, event.sequence, req.ranged_family, unsigned(detail.natural),
                               unsigned(detail.result), int(detail.damage));
                if (diagnostic && tempo_defended && tempo.cfg.log)
                    diagnostic("combat: tempo-defended dir=%s kind=%s attacker=%08x target=%08x hand=%u%s",
                               incoming ? "IN" : "OUT",
                               req.kind == KJA_CB_BLASTER ? "ranged"
                               : unarmed                  ? "kick"
                                                          : "melee",
                               req.attacker, req.target, req.hand, tempo_text);
                if (trace_blade) {
                    diagnostic(
                        "HK50AI03 host session=%u epoch=%u seq=%u token=%u attacker=%08x target=%08x gen=%u route=%d mesh=%d valid=%d roll=%d tempo=%d status=%u result=%u damage=%d hp_before=%d hp_after=%d",
                        cursor.session, event.host_epoch, event.sequence, event.attack_token, event.attacker,
                        event.target, event.target_generation, int(route_ok), mesh_status, int(valid),
                        int(dispatch && !fault && detail.rolled), int(tempo_defended), unsigned(verdict.status),
                        unsigned(verdict.result), int(verdict.damage), target_hp_before, int(verdict.target_hp));
                }
                if (enemy.verdict && !tempo_defended) enemy.verdict(verdict);
                kill364::mark("enemy_verdict_returned"); // A defended contact is no ENEMY01 roll
                kja_cb::push_verdict(state, verdict);
                kill364::mark("publish_verdict");
                if (saber_accepted && presentation364() &&
                    kja_sabervfx::damaging(dispatch, fault, result, detail.rolled, unsigned(detail.result),
                                           int(detail.damage), req.kind))
                    saber_accepted(state.verdicts[(state.verdict_head - 1) % KJA_CB_VERDICTS], req.point);
                if (in_candidate)
                    kja_lethality::funnel.note(route_ok, gate_ok, veto_ok, identity_ok, tempo_defended, dispatch, fault,
                                               detail.rolled, int(detail.result), int(detail.damage));
                kja_heat_native::funnel(event, state, route_ok, gate_ok, veto_ok, tempo_defended, dispatch,
                                        detail.rolled); // OUT funnel
                // A rolled K2 hit on the player goes to the Min1HP guard (outside-duel clamp: log / clear once).
                if (in_candidate && dispatch && !fault && detail.rolled && req.target == state.player_id) {
                    const int after = int(detail.target_hp);
                    if (!(detail.flags & guard_runtime149::Verdict) && detail.result >= 1 && detail.result <= 3 &&
                        kja_lethality::after_in_hit)
                        kja_lethality::after_in_hit(req.attacker, req.target, in_hp, after, int(detail.damage));
                    in_hp = after;
                }
            }
            state.ack_session = cursor.session;
            state.ack_sequence = cursor.sequence;
        }
        poll_assist51(peer_ready ? peer.producer_session : 0);
        kja_lethality_native::status(state.qpc, kja_cb::frequency(), state.player_hp, state.player_max_hp, diagnostic);
        kja_cb::write(mapping.data->k2, state);
    }
};
}
