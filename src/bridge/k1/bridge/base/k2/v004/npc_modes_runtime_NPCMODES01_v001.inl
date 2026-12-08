// Members of kja_enemy::Runtime. All native work uses its existing game-thread and exact executable admission; IDs are
// re-resolved at every native boundary.
kja_npcmodes::Config nm_cfg{};
kja_npcmodes::Mapping nm_map;
kja_npcmodes::Host nm_host{};
kja_npcmodes::Peer nm_peer{};
struct NMCue {
    uint32_t id = 0, epoch = 0, seq = 0, kind = 0, mode = ~0u, ack = 0, clip_report = 0;
    uint64_t tick = 0, log_at = 0;
};
NMCue nm_cues[KJA_NPC_SLOTS];
struct NMCool {
    uint32_t id = 0, area = 0;
    uint64_t until = 0;
};
NMCool nm_cool[64];
kja_npcmodes::Commit nm_tx;
kja_item_native::Use nm_use{};
bool nm_calo_reserve = false;
struct CaloThermals {
    uint32_t id = 0, area = 0, generation = 0;
    unsigned remaining = 2;
} nm_calo_supply;
int nm_slot = -1;
unsigned nm_token = 0, nm_epoch = 0, nm_scan_slot = 0, nm_phase = 0;
uint64_t nm_started = 0, nm_scan_at = 0, nm_visual_at = 0;
uint32_t nm_visual = 0;
uint64_t nm_refusal_at = 0;
kja_g13n::Tumble nm_tumble;
uint64_t g13n_pre_log_at = 0;
unsigned g13n_prechecked = 0, g13n_refunds = 0;

bool nm_native_grenade_refused(uintptr_t c, uint32_t item) {
    if (!live() || (!(nm_cfg.enabled && nm_cfg.grenades) && nm_slot < 0 &&
                    !(ek04_on && s.takeover && in.requested && in.action && !in.scripted && !in.loading)))
        return false;
    const uint32_t id = id_of(c);
    if (id == NONE || id == player || player == NONE) return false;
    const int owned_slot = suppression_slot02(id, c);
    if (owned_slot < 0) return false;
    if (!kja_item_native::grenade_item(item)) return false;
    if (!nat::is_enemy(id, player) && !nat::is_enemy(player, id)) return false;
    // Native selection and already-queued item casts cannot bypass the token. A squad token arbitrates only JA-owned
    // actors. The retail queue owns other throws.
    if (!audit_suppression02(owned_slot, id, "grenade")) return false;
    if (log && (!nm_refusal_at || ms() - nm_refusal_at >= 1000)) {
        nm_refusal_at = ms();
        log("NPCMODES01 native_grenade_refused id=%08x owned=%d squad_busy=%d grenade_modes=%u", id, 1,
            int(nm_slot >= 0), unsigned(nm_cfg.enabled && nm_cfg.grenades));
    }
    return true;
}

#include "enemykit01_host_v001.inl"
#include "hkai01_host_v001.inl"
// Which NPCs carry the player's power blast and sniper shot ([npc_modes] power57, snipe57, snipe57_elite_level_delta,
// snipe57_tags).
bool nm57_power = true, nm57_snipe = true;
unsigned nm57_elite_delta = 2;
char nm57_hunter_tags[256] = "*bount*,*hunter*";
struct NM57Seen {
    uint32_t id = 0, area = 0;
};
NM57Seen nm57_seen[64];
unsigned nm57_cursor = 0;
void nm_configure(const wchar_t* dir) {
    nm_cfg = {};
    wchar_t path[MAX_PATH];
    swprintf_s(path, L"%s\\kja_enemy_ai.ini", dir);
    nm_calo_reserve = GetPrivateProfileIntW(L"npc_modes", L"calo_virtual_thermals_qualified", 0, path) == 1;
    ek04_configure(path);
    hkai01_configure(path);
    nm57_power = GetPrivateProfileIntW(L"npc_modes", L"power57", 1, path) != 0;
    nm57_snipe = GetPrivateProfileIntW(L"npc_modes", L"snipe57", 1, path) != 0;
    nm57_elite_delta = GetPrivateProfileIntW(L"npc_modes", L"snipe57_elite_level_delta", 2, path);
    {
        wchar_t w57[256]{};
        GetPrivateProfileStringW(L"npc_modes", L"snipe57_tags", L"*bount*,*hunter*", w57, 256, path);
        WideCharToMultiByte(CP_ACP, 0, w57, -1, nm57_hunter_tags, int(sizeof nm57_hunter_tags), nullptr, nullptr);
    }
    for (auto& m : nm57_seen) m = {};
    power57c_on = GetPrivateProfileIntW(L"npc_modes", L"power57c", 1, path) != 0;
    for (auto& m : power57_tried) m = {};
    if (log)
        log("POWER57 config power=%d snipe=%d elite_level_delta=%u hunter_tags=%s", int(nm57_power), int(nm57_snipe),
            nm57_elite_delta, nm57_hunter_tags);
    enemykit01_enabled = GetPrivateProfileIntW(L"enemykit01", L"enabled", 0, path) == 1;
    nm_catch_enabled = GetPrivateProfileIntW(L"npc_modes", L"forcecatch05", 0, path) == 1;
    nm_rocket_catch_enabled = GetPrivateProfileIntW(L"npc_modes", L"forcecatch06_rockets", 0, path) == 1;
    const int medpacs = int(GetPrivateProfileIntW(L"enemykit01", L"medpac_uses", kja_enemykit01::medpac_limit, path));
    enemykit01_medpacs = unsigned(std::max(0, std::min(2, medpacs)));
    nm_cfg = kja_npcmodes::config([&](const char* key, int def) -> int64_t {
        wchar_t name[64]{};
        for (unsigned i = 0; key[i] && i < 63; ++i) name[i] = wchar_t(key[i]);
        return int(GetPrivateProfileIntW(L"npc_modes", name, def, path));
    });
    if (log)
        log("NPCMODES01 config GRENADE03 source_v001 enabled=%u grenades=%u tell_ms=%u grenade_min_cm=%u grenade_max_cm=%u grenade_cooldown_ms=%u clips=throwgren,throwgren1 squad_limit=1 red=0",
            nm_cfg.enabled, nm_cfg.grenades, nm_cfg.tell_ms, nm_cfg.grenade_min_cm, nm_cfg.grenade_max_cm,
            nm_cfg.grenade_cooldown_ms);
}
void nm_grant(kja_npc_grant& g, const kja_enemy_cfg::NpcFacts& facts, const char* label) {
    if (!nm_cfg.enabled || kja_companion::ally(g) || !kja_enemy02::valid(g)) return;
    const uint16_t wanted[] = {30, 92, 26, 31, 20, 77, 29, 18, 82};
    uint16_t owned[9]{};
    const int n = nat::feats(g.object_id, wanted, 9, owned, 9);
    unsigned mask = kja_npcmodes::feat_mask(owned, n);
    const auto& w = g.right.weapon_class == KJA_W_NONE ? g.left : g.right;
    const bool droid = label && (strstr(label, "droid") || strstr(label, "Droid") || strstr(label, "DRD"));
    // Feats ADD to the role's modes (they replaced them); every blaster user may take the player's power blast (the JA
    // side spaces it out); elite / bounty hunter riflemen also take the player's sniper shot at long range.
    const unsigned feats57 = mask,
                   role57 = kja_npcmodes::role_mask(w.weapon_class, facts.ncls ? facts.cls[0] : 0, droid);
    if (!mask)
        mask = role57;
    else if (nm57_power || nm57_snipe)
        mask |= role57;
    const uint32_t wc57 = w.weapon_class;
    if (nm57_power && (wc57 == KJA_W_PISTOL || wc57 == KJA_W_RIFLE || wc57 == KJA_W_REPEATER || wc57 == KJA_W_HEAVY))
        mask |= 1u << kja_npcmodes::Power;
    char tag57[32]{};
    kja_companion_native::tag(g.object_id, tag57);
    const bool elite57 = facts.level >= facts.player_level + nm57_elite_delta;
    const bool hunter57 = (nm57_hunter_tags[0] && ek04_matches(tag57, nm57_hunter_tags)) ||
                          (label && (strstr(label, "Bounty") || strstr(label, "bounty")));
    if (nm57_snipe && (wc57 == KJA_W_RIFLE || wc57 == KJA_W_SNIPER) && (elite57 || hunter57))
        mask |= 1u << kja_npcmodes::Sniper;
    {
        bool seen57 = false;
        for (const auto& m : nm57_seen)
            if (m.id == g.object_id && m.area == area) {
                seen57 = true;
                break;
            }
        if (!seen57) {
            nm57_seen[nm57_cursor++ % 64] = {g.object_id, area};
            if (log)
                log("POWER57 grant id=%08x tag=%s label=%s weapon=%u level=%u player_level=%u feats=%x role=%x mask=%x elite=%d hunter=%d",
                    g.object_id, tag57, label ? label : "", wc57, facts.level, facts.player_level, feats57, role57,
                    mask, int(elite57), int(hunter57));
        }
    }
    g.reserved[1] |=
        ((mask >> 1) << 13) | 0x1000u; // This card adds no RED gun moves; every gun mode keeps the existing saber gate.
}
static unsigned ranged_kind(const kja_item_native::Use& use) {
    using namespace kja_ranged02;
    if (use.kind != kja_items::Self) return 0;
    auto row = kja_item_native::row(use.spell);
    if (!row) return 0;
    if (kja_item_native::script_is(row, "k_sup_healing")) return use.spell == 84 || use.spell == 127 ? Repair : Heal;
    if (kja_item_native::script_is(row, "k_sup_bands")) return Shield;
    if (kja_item_native::script_is(row, "k_sup_comshots")) return Stim;
    return 0;
}
static bool nm_scan(uint32_t id, uint32_t target, kja_item_native::Use& use, uint32_t wanted = KJA_ITEM_NONE,
                    bool thermal_only = false, unsigned kit = 0, unsigned shield_channels = 0,
                    unsigned grenade_intent = 0) {
    __try {
        const auto c = nat::creature(id);
        if (!c) return false;
        int best = 0;
        // Same verified repository APIs used by DROIDWHEEL01; equipped hand slots are not an inventory scan.
        const auto repo = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x58a2c0)(c, 1);
        const int count = repo ? kja_item_native::field<int>(repo, 0x10) : 0;
        if (count < 0 || count > 4096) return false;
        for (int i = 0; i < count && i < 256; ++i) {
            const auto item = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x606100)(repo, i);
            if (!item) continue;
            const uint32_t oid = kja_item_native::field<uint32_t>(item, 0x14);
            if (wanted != KJA_ITEM_NONE && oid != wanted) continue;
            const auto base = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x6d6e30)(item);
            if (!base || (!kit && kja_item_native::field<uint8_t>(base, 0xac) != 6)) continue;
            for (unsigned p = 0; p < 16; ++p) {
                kja_item_native::Use found{};
                if (!kja_item_native::read(c, oid, p, target, found)) continue;
                if (kit ? ((ranged_kind(found) & kit) != 0 &&
                           (!shield_channels || kja_enemykit01::shield_matches(found.spell, shield_channels)))
                        : (found.kind == kja_items::Grenade && kja_npcmodes::grenade_spell(found.spell) &&
                           (!thermal_only || found.spell == 89u))) {
                    if (!grenade_intent) {
                        use = found;
                        return true;
                    }
                    const int score = kja_enemykit01::grenade_score(found.spell, grenade_intent);
                    if (score > best) {
                        use = found;
                        best = score;
                    }
                    if (best == 3) return true;
                }
            }
        }
        return best > 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("NPCMODES01 inventory");
    }
    return false;
}
bool ranged_inventory_kit(uint32_t actor, kja_item_native::Use& use, uint32_t wanted, unsigned mask,
                          unsigned channels) {
    return nm_scan(actor, actor, use, wanted, false, mask, channels);
}
#include "ranged_kit_runtime_RANGEDAI02_v001.inl"
bool nm_friends(uint32_t source, uint32_t victim, kja_vec3 at) {
    nat::Facts own{};
    if (!nat::facts(source, own, false) || own.area != area) return false;
    auto within = [&](kja_vec3 p) {
        const float x = p.x - at.x, y = p.y - at.y, z = p.z - at.z, r = nm_cfg.blast_cm * .01f;
        return x * x + y * y + z * z <= r * r;
    };
    if (within(own.feet)) return false;
    for (unsigned k = 0; k < combat_context.entity_count && k < KJA_CB_ENTITIES; ++k) {
        const auto& e = combat_context.entities[k];
        if (e.object_id == source || e.object_id == victim || e.hp <= 0) continue;
        if (!nat::is_enemy(e.object_id, source) && within(e.feet)) return false;
    }
    return !nat::faulted;
}
// (an enemy begins a throw only when it can finish it, and a begun throw is not cancelled). Before an offer, the ally
// rule JA applies at the landing (kja_npcmodes_impl plan friends: nm_cfg.blast_cm) is checked on the bridge's own
// positions around the target, + grenade13n_npc_margin_cm for JA's led landing. A refusal makes no offer and plays no
// wind-up (13m: 10 of 44 offers played throwgren and were then cancelled, 20 more were refused by JA) and costs only
// grenade13n_npc_retry_ms instead of the 12 s cooldown. JA keeps every one of its own tests; this only refuses earlier.
void g13n_retry(uint32_t id) {
    bool found = false;
    const uint64_t until = ms() + kja_g13n::cfg.npc_retry_ms;
    for (auto& c : nm_cool)
        if (c.id == id && c.area == area) {
            c.until = until;
            found = true;
        }
    if (!found)
        for (auto& c : nm_cool)
            if (c.area != area || c.until <= ms()) {
                c = {id, area, until};
                break;
            }
}
bool g13n_precheck(uint32_t source, uint32_t victim, kja_vec3 at) {
    if (!kja_g13n::cfg.on || !kja_g13n::cfg.npc_precheck) return true;
    nat::Facts own{};
    if (!nat::facts(source, own, false) || own.area != area) return true; // unknown: JA decides as in 13m
    const float r = float(nm_cfg.blast_cm + kja_g13n::cfg.npc_margin_cm) * .01f;
    auto within = [&](kja_vec3 p) {
        const float x = p.x - at.x, y = p.y - at.y, z = p.z - at.z;
        return x * x + y * y + z * z <= r * r;
    };
    uint32_t blocker = within(own.feet) ? source : KJA_ITEM_NONE;
    for (unsigned k = 0; blocker == KJA_ITEM_NONE && k < combat_context.entity_count && k < KJA_CB_ENTITIES; ++k) {
        const auto& e = combat_context.entities[k];
        if (e.object_id == source || e.object_id == victim || e.hp <= 0) continue;
        if (!nat::is_enemy(e.object_id, source) && within(e.feet)) blocker = e.object_id;
    }
    if (blocker == KJA_ITEM_NONE && !nat::faulted) return true;
    g13n_retry(source);
    ++g13n_prechecked;
    if (log && ms() >= g13n_pre_log_at) {
        g13n_pre_log_at = ms() + 1000;
        log("GRENADE13N npc_precheck id=%08x victim=%08x result=refused blocker=%08x radius_cm=%u retry_ms=%u count=%u (no offer, no wind-up)",
            source, victim, blocker, unsigned(r * 100.f + .5f), kja_g13n::cfg.npc_retry_ms, g13n_prechecked);
    }
    return false;
}
// A JA refusal before any wind-up was shown costs only the retry delay (the 12 s cooldown stays for a shown wind-up).
void g13n_refund(const kja_npcmodes::Report& r) {
    if (!kja_g13n::cfg.on || !kja_g13n::cfg.npc_precheck || nm_slot < 0 || nm_tx.spent ||
        nm_cues[nm_slot].ack == r.cue_seq)
        return;
    g13n_retry(nm_use.actor);
    ++g13n_refunds;
    if (log)
        log("GRENADE13N npc_refund id=%08x token=%u reason=JA_rejected_before_windup retry_ms=%u refunds=%u",
            nm_use.actor, nm_tx.token, kja_g13n::cfg.npc_retry_ms, g13n_refunds);
}
static bool nm_effect(kja_vec3 p, unsigned row) {
    __try {
        const auto cc = kja_vfx_native::creature(kja_vfx_native::client());
        const auto a = cc ? kja_vfx_native::at<uintptr_t>(cc, 0x20) : 0;
        return a && reinterpret_cast<int(__thiscall*)(void*, uint32_t, float, float, float)>(0x7a7ac0)(
                        kja_vfx_native::ptr(a), row, p.x, p.y, p.z) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// A grenade tell requires a real throw clip on the current native model. Other cues use the same native spatial
// sound/projectile/VFX APIs as BLASTER01/HEAT01.
bool nm_windup(int i) const {
    const auto& g = slot[i].grant;
    const auto& r = nm_peer.actors[i];
    return !(slot[i].effects.mask & (KJA_NPC_E_KNOCKDOWN | kja_stun::hold_bits)) && nm_cfg.enabled &&
           kja_npcmodes::fresh(nm_peer.qpc, now_qpc, freq) && r.id == g.object_id && r.epoch == g.owner_epoch &&
           r.cue == kja_npcmodes::C_GRENADE && (r.phase == kja_npcmodes::G_TELL || r.phase == kja_npcmodes::G_READY);
}
bool nm_clip(int i, uintptr_t gob) {
    using namespace kja_npcmodes;
    if (!nm_cfg.enabled || i < 0 || i >= int(KJA_NPC_SLOTS) ||
        (slot[i].effects.mask & (KJA_NPC_E_KNOCKDOWN | kja_stun::hold_bits)))
        return false;
    auto& c = nm_cues[i];
    const auto& r = nm_peer.actors[i];
    // The natural-speed throwgren is kept through READY and the throw until it has played out (the hand comes over 0.82
    // s in, as the grenade leaves); 13m let other body clips replace it at READY.
    if (kja_g13n::npc_windup_ms(nm_cfg.tell_ms) == 0 && r.id == slot[i].grant.object_id &&
        r.epoch == slot[i].grant.owner_epoch && c.ack && c.ack == r.cue_seq &&
        (r.phase == G_READY || r.phase == G_THROWN) && slot[i].native_clip.active && ms() < slot[i].native_clip.until &&
        !_strnicmp(slot[i].native_clip.name, "throwgren", 9))
        return true;
    if (r.id != slot[i].grant.object_id || r.epoch != slot[i].grant.owner_epoch || r.cue != C_GRENADE ||
        r.phase != G_TELL)
        return false;
    if (c.ack == r.cue_seq) return true;
    // Throwgren at its own speed (the hand comes over 0.82 s in, as the grenade leaves ~0.81-0.92 s after this)
    bool played =
        kja_droid_native::play(gob, "throwgren", kja_g13n::npc_windup_ms(nm_cfg.tell_ms), ms(), slot[i].native_clip);
    if (!played)
        played = kja_droid_native::play(gob, "throwgren1", kja_g13n::npc_windup_ms(nm_cfg.tell_ms), ms(),
                                        slot[i].native_clip);
    if (c.clip_report != r.cue_seq) {
        c.clip_report = r.cue_seq;
        if (log)
            log("GRENADE03 windup id=%08x seq=%u played=%d clip=%s tell_ms=%u clip_speed=%s", r.id, r.cue_seq,
                int(played), played ? slot[i].native_clip.name : "missing_throwgren_throwgren1", nm_cfg.tell_ms,
                kja_g13n::npc_windup_ms(nm_cfg.tell_ms) ? "tell_ms" : "natural_GRENADE13N_release_0.82s");
    }
    if (played) {
        c.ack = r.cue_seq;
        ++native_anim_plays;
    }
    return played;
}
void nm_cancel(const char* why) {
    if (nm_slot >= 0 && log) {
        const auto& r = nm_peer.actors[nm_slot];
        const auto& c = nm_cues[nm_slot];
        log("NPCMODES01 grenade_end id=%08x token=%u consumed=%u reason=%s phase=%u cue=%u cue_seq=%u clip_ack=%u elapsed_ms=%llu",
            nm_use.actor, nm_tx.token, unsigned(nm_tx.spent), why, r.phase, r.cue, r.cue_seq, c.ack, ms() - nm_started);
    }
    nm_slot = -1;
    nm_use = {};
    nm_tx.token = 0;
}
bool nm_calo_virtual(unsigned i, uint32_t victim, kja_item_native::Use& use) {
    const auto& g = slot[i].grant;
    if (!nm_calo_reserve || !k1_campaign() || g.hp <= 0 || g.generation == 0 ||
        _stricmp(g.npc_type, kja_k1boss::CaloCarrier) || !nat::is_enemy(victim, g.object_id))
        return false;
    if (nm_calo_supply.id != g.object_id || nm_calo_supply.generation != g.generation || nm_calo_supply.area != area)
        nm_calo_supply = {g.object_id, area, g.generation, 2};
    if (!nm_calo_supply.remaining) return false;
    __try {
        const auto thermal = kja_item_native::row(89u);
        if (!thermal || !kja_item_native::script_is(thermal, "k_sup_grenade")) return false;
        use = {g.object_id, area, KJA_ITEM_NONE, 0, 89u, victim, kja_items::Grenade};
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
static constexpr bool ek04_campaign_k1 = true;
#include "enemykit04_host_v001.inl"
#include "droidgear53_host_v001.inl"
#include "forcefix05_grenade_host_v002.inl"
void nm_frame() {
    using namespace kja_npcmodes;
    if (!nm_map.open(true)) return;
    const bool active = live() && s.takeover && in.requested && in.action && !in.loading && !in.scripted &&
                        nm_cfg.enabled && !nat::faulted;
    const bool running = active && !in.paused && !in.gui && in.focus;
    Peer peer{};
    const bool fresh_peer = kja_heat::read_block(nm_map.data->peer, peer) && fresh(peer.qpc, now_qpc, freq) &&
                            peer.host_epoch == out.host_epoch && peer.area == area;
    if (fresh_peer) nm_peer = peer;
    nm_host = {};
    nm_host.qpc = now_qpc;
    nm_host.host_epoch = out.host_epoch;
    nm_host.area = area;
    if (ranged_kit_host != out.host_epoch || ranged_kit_area != area) {
        ranged_kit_host = out.host_epoch;
        ranged_kit_area = area;
        for (auto& k : ranged_kit) k = {};
        for (auto& u : ranged_uses) u = {};
    }
    nm_host.player = player;
    nm_host.active = active;
    nm_host.cfg = nm_cfg;
    nm_host.frozen = !running;
    if (running) nm_host.pad = nm_catch_player(nm_catch_enabled);
    for (int i = 0; i < int(KJA_NPC_SLOTS); ++i) {
        const auto& g = out.grants[i];
        auto& a = nm_host.actors[i];
        if ((g.state != KJA_NPC_OWNED && g.state != KJA_NPC_HOLD) || kja_companion::ally(g)) continue;
        a.id = g.object_id;
        a.epoch = g.owner_epoch;
        if (running && fresh_peer && droidgear53_marked(i) && (droidlive53_control & kja_droidlive::Fire) &&
            kja_droidlive::tagged(slot[i].status.force_requests))
            a.spell = kja_dg53::ModeTag;
        if (running && suppression_slot02(g.object_id) != i) {
            a = {};
            continue;
        }
        ranged_kit_tick(i, running && fresh_peer);
        if (running && fresh_peer && nm_slot != i && !a.kit_offer)
            regular_droid_offer(i, a, ranged_kit[i].pose_at, ranged_kit[i].droid_contact_ms);
        auto& c = nm_cues[i];
        const auto& r = nm_peer.actors[i];
        if (c.id != g.object_id || c.epoch != g.owner_epoch) {
            c = {};
            c.id = g.object_id;
            c.epoch = g.owner_epoch;
            c.mode = ~0u;
        }
        if (!running || !fresh_peer || r.id != a.id || r.epoch != a.epoch) continue;
        if (c.mode != r.mode && ms() >= c.log_at) {
            c.mode = r.mode;
            c.log_at = ms() + 500;
            if (log) log("NPCMODES01 mode id=%08x ep=%u family=%u red=0", a.id, a.epoch, r.mode);
        }
        if (r.cue && ms() - c.tick >= 100) {
            c.tick = ms();
            bool ok = false;
            __try {
                if (r.cue == C_SNIPER) {
                    const kja_vec3 v{(r.endpoint.x - r.point.x) / .2f, (r.endpoint.y - r.point.y) / .2f,
                                     (r.endpoint.z - r.point.z) / .2f};
                    ok = kja_vfx_native::make(kja_vfx_native::mode_sniper_bolt, r.point, v) != 0;
                } else
                    ok = nm_effect(r.point, r.cue == C_VENT ? nm_cfg.vent_vfx : nm_cfg.cue_vfx);
                if (r.cue == C_GRENADE) ok = ok && nm_effect(r.endpoint, nm_cfg.cue_vfx) && c.ack == r.cue_seq;
                if (c.seq != r.cue_seq) {
                    ok = ok && kja_vfx_native::sound(kja_vfx_native::mode_sniper_shot, r.point);
                    if (ok) {
                        c.seq = r.cue_seq;
                        c.kind = r.cue;
                        if (r.cue == C_POWER && kja_blaster13n_hook::prefire_glint)
                            kja_blaster13n_hook::prefire_glint(r.point, r.cue_seq);
                        if (log && a.spell == kja_dg53::ModeTag && (r.cue == C_POWER || r.cue == C_SNIPER))
                            log("DROIDGEAR53 tell id=%08x gen=%u epoch=%u family=%s seq=%u", a.id, g.generation,
                                a.epoch, r.cue == C_POWER ? "power" : "sniper", r.cue_seq);
                        if (log) {
                            if (r.cue == C_VENT)
                                log("NPCMODES01 vent id=%08x ep=%u pause_ms=%u", a.id, a.epoch, nm_cfg.vent_ms);
                            else
                                log("NPCMODES01 cue id=%08x seq=%u kind=%u acknowledged=1 floor_ms=%u", a.id, r.cue_seq,
                                    r.cue, nm_cfg.tell_ms);
                        }
                    }
                }
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                ok = false;
            }
            if (ok && c.seq == r.cue_seq) a.cue_ack = r.cue_seq;
        } else if (c.seq == r.cue_seq)
            a.cue_ack = c.seq;
    }
    ek04_supply_tick(running, fresh_peer);
    if (!active) {
        nm_cancel("inactive");
        kja_heat::write_block(nm_map.data->host, nm_host);
        return;
    }
    if (nm_slot >= 0) {
        auto& a = nm_host.actors[nm_slot];
        const auto& r = nm_peer.actors[nm_slot];
        // A committed physical throw retains its caster identity after death/release; the NPC ownership slot can
        // change, but must not erase an in-flight item.
        if (nm_tx.spent && nm_use.area == area && nat::creature(nm_use.actor)) {
            a.id = nm_use.actor;
            a.epoch = nm_epoch;
        }
        if (a.id != nm_use.actor || a.epoch != nm_epoch || nm_use.area != area ||
            ms() - nm_started > nm_cfg.grenade_timeout_ms)
            nm_cancel("lease_or_timeout");
        else if (running) {
            const auto flight_state = kja_calo_host::jetStatus(unsigned(nm_slot), slot[nm_slot].grant);
            if (!nm_tx.spent && (flight_state & jetstate241::attackLock)) {
                nm_cancel("jet_fall_before_debit");
                kja_heat::write_block(nm_map.data->host, nm_host);
                return;
            }
            a.token = nm_tx.token;
            a.item = nm_use.item;
            a.spell = nm_use.spell;
            a.property = nm_use.property;
            a.target = nm_use.target;
            if (nm_tx.spent) a.commit = nm_tx.token;
            if (fresh_peer && r.token == a.token && r.phase == G_THROWN && nm_phase != G_THROWN) {
                nm_phase = G_THROWN;
                if (log) log("NPCMODES01 throw id=%08x token=%u spell=%u native=IT01 red=0", a.id, a.token, a.spell);
            }
            if (fresh_peer && r.id == a.id && r.epoch == a.epoch && r.token == a.token) {
                if (r.phase == G_READY && !nm_tx.spent) {
                    kja_item_native::Use current{};
                    const bool virtual_thermal = nm_use.item == KJA_ITEM_NONE;
                    const bool found = virtual_thermal ? nm_calo_virtual(unsigned(nm_slot), nm_use.target, current)
                                                       : nm_scan(nm_use.actor, nm_use.target, current, nm_use.item);
                    const bool same = found && current.property == nm_use.property && current.spell == nm_use.spell &&
                                      current.actor == nm_use.actor;
                    if (same && (!ek04_on || ek04_actor(nm_slot).denial == kja_enemykit04::Denial::none) &&
                        nm_friends(nm_use.actor, nm_use.target, r.endpoint) && a.cue_ack == r.cue_seq &&
                        nm_tx.consume(a.token)) {
                        // Disarm BEFORE native charge consumption: a script/reentry cannot spend the item twice.
                        __try {
                            if (virtual_thermal)
                                --nm_calo_supply.remaining;
                            else
                                kja_item_native::consume(nm_use);
                            a.commit = nm_tx.token;
                        } __except (EXCEPTION_EXECUTE_HANDLER) {
                            nat::fail("NPCMODES01 consume");
                            nm_cancel("consume_fault");
                        }
                        if (log)
                            log("NPCMODES01 consume id=%08x item=%08x token=%u native=6070a0 once=1", current.actor,
                                current.item, a.token);
                    } else
                        nm_cancel("revalidation");
                } else if (nm_tx.spent && (r.phase == kja_forcefix05::grenade_returned ||
                                           r.phase == kja_forcefix05::grenade_catch_cancelled)) {
                    nm_catch_terminal(r);
                } else if (r.phase == G_DONE && nm_tx.spent) {
                    const auto use = nm_use;
                    const bool clear =
                        nm_friends(use.actor, use.target, r.point) && ranged_impact_clear(use.actor, r.point);
                    nm_cancel(clear ? "detonated" : "friendly_entered_after_launch");
                    __try {
                        const bool applied = clear && kja_item_native::impact(use, r.point);
                        if (log)
                            log("NPCMODES01 impact id=%08x item=%08x spell=%u native_event8=%d red=0", use.actor,
                                use.item, use.spell, int(applied));
                    } __except (EXCEPTION_EXECUTE_HANDLER) {
                        nat::fail("NPCMODES01 impact");
                    }
                } else if (r.phase == G_REJECTED) {
                    g13n_refund(r);
                    nm_cancel("JA_rejected");
                } /* Refund a refusal before any wind-up */
                else if (r.phase == G_THROWN && ms() - nm_visual_at >= kja_g13n::npc_visual_every()) {
                    nm_visual_at = ms(); /* Every frame (13m: 150 ms) */
                    __try {
                        const auto row = kja_item_native::row(nm_use.spell);
                        char model[17]{};
                        if (row) {
                            memcpy(model, reinterpret_cast<void*>(row + 0x104), 16);
                            const kja_vec3 v{(r.endpoint.x - r.point.x), r.endpoint.y - r.point.y,
                                             r.endpoint.z - r.point.z};
                            if (auto visual = kja_vfx_native::projectile(nm_visual)) {
                                kja_vfx_native::position(visual, r.point);
                                kja_vfx_native::direction(visual, kja_g13n::cfg.on && kja_g13n::cfg.tumble
                                                                      ? nm_tumble.step_at(r.point, ms())
                                                                      : v);
                                kja_vfx_native::at<uint32_t>(visual, 0x120) = 250;
                            } else {
                                nm_visual = kja_vfx_native::make(model, r.point, v, 1, 250);
                                nm_tumble.reset();
                                nm_tumble.step_at(r.point, ms());
                            }
                        } /* Tumble */
                    } __except (EXCEPTION_EXECUTE_HANDLER) {
                        nm_cancel("visual_fault");
                    }
                }
            }
        }
    }
    // One shared token for the entire encounter (no DIRECTOR01 exists in this baseline). This is stricter than one per
    // fireteam and cannot multiply with slot churn.
    if (nm_slot < 0 && running && nm_cfg.grenades && ms() >= nm_scan_at &&
        !(ek04_on && ek04_hk_on &&
          (devices08.pending.active ||
           (ek04_tell.actor != NONE && ms() < ek04_tell.started + ek04_hk_tell_ms + 1000)))) {
        nm_scan_at = ms() + 500;
        for (unsigned n = 0; n < KJA_NPC_SLOTS; ++n) {
            const unsigned i = nm_scan_slot++ % KJA_NPC_SLOTS;
            auto& a = nm_host.actors[i];
            const auto& seat = slot[i].grant;
            if (!a.id || kja_stun::held(slot[i].effects.mask) || slot[i].cast.active || !slot[i].active_echo) continue;
            const bool owned_pack = boba162Equipped(a.id, area);
            const auto flight_state = owned_pack ? kja_calo_host::jetStatus(i, seat) : 0u;
            const bool airborne_thermal = jetstate241::canOfferThermal(flight_state, owned_pack);
            if ((flight_state & (jetstate241::attackLock | jetstate241::equipMelee | jetstate241::equipRanged)) ||
                (!airborne_thermal && calo_busy && calo_busy(i, seat)))
                continue;
            uint64_t cool_until = 0;
            for (const auto& c : nm_cool)
                if (c.id == a.id && c.area == area && c.until > cool_until) cool_until = c.until;
            if (ms() < cool_until) continue;
            if (!fresh_peer || nm_peer.actors[i].id != a.id || nm_peer.actors[i].epoch != a.epoch) continue;
            const unsigned victim = nm_peer.actors[i].target;
            if (victim == KJA_ITEM_NONE || !nat::is_enemy(victim, a.id)) continue;
            kja_item_native::Use use{};
            const bool calo = !_stricmp(slot[i].grant.npc_type, kja_k1boss::CaloCarrier);
            const auto& g = slot[i].grant;
            if (ek04_on && ek04_actor(int(i)).denial != kja_enemykit04::Denial::none) continue;
            const bool ordinary =
                ek04_on || (enemykit01_enabled && !calo && !(g.flags & KJA_NPC_G_BOSS) && humanoid_body(a.id));
            const unsigned intent = ordinary && fresh_peer && nm_peer.actors[i].id == a.id &&
                                            nm_peer.actors[i].epoch == a.epoch && nm_peer.actors[i].target == victim
                                        ? nm_peer.actors[i].aim_kit & kja_enemykit01::grenade_reasons
                                        : 0;
            if (ordinary && ((!airborne_thermal && !ek04_on && !intent) || ranged_kit[i].token)) continue;
            if (calo && !airborne_thermal &&
                (!(slot[i].status.flags & KJA_NPC_S_GROUND) || (calo_busy && calo_busy(i, slot[i].grant))))
                continue;
            const bool stocked =
                nm_scan(a.id, victim, use, KJA_ITEM_NONE, airborne_thermal || calo && !ek04_on, 0, 0, intent);
            if (!stocked && airborne_thermal) continue;
            if (nat::faulted || (!stocked && (ek04_on || !calo || !nm_calo_virtual(i, victim, use)))) continue;
            nat::Facts target{};
            if (!nat::facts(victim, target, false) || target.hp <= 0 || target.area != area) continue;
            const auto& p = slot[i].feet;
            const float x = p.x - target.feet.x, y = p.y - target.feet.y, z = p.z - target.feet.z;
            const float cm = std::sqrt(x * x + y * y + z * z) * 100.f;
            const GrenadeGate gate{bool(nm_cfg.grenades),
                                   true,
                                   true,
                                   true,
                                   true,
                                   running,
                                   true,
                                   unsigned(cm),
                                   nm_cfg.grenade_min_cm,
                                   nm_cfg.grenade_max_cm,
                                   nm_cfg.blast_cm,
                                   unsigned(cm),
                                   ms(),
                                   cool_until,
                                   nm_slot >= 0};
            if (!grenade_allowed(gate)) continue;
            if (!g13n_precheck(a.id, victim, target.feet)) continue;
            int cooldown = -1;
            for (int j = 0; j < 64; ++j)
                if (nm_cool[j].area != area || nm_cool[j].until <= ms() || nm_cool[j].id == a.id) {
                    cooldown = j;
                    break;
                }
            if (cooldown < 0) continue;
            nm_slot = int(i);
            nm_use = use;
            nm_epoch = a.epoch;
            nm_started = ms();
            if (++nm_token == 0) ++nm_token;
            nm_tx.prepare(nm_token, use.item);
            nm_phase = 0;
            const unsigned skill = out.player.spskill > 2 ? 2 : out.player.spskill;
            nm_cool[cooldown] = {a.id, area, ms() + nm_cfg.grenade_cooldown_ms + (calo ? (2 - skill) * 1200u : 0u)};
            a.token = nm_token;
            a.item = use.item;
            a.property = use.property;
            a.spell = use.spell;
            a.target = victim;
            if (airborne_thermal && log)
                log("JETSTATE241 thermal_offer id=%08x gen=%u epoch=%u target=%08x item=%08x token=%u", a.id,
                    g.generation, a.epoch, victim, use.item, nm_token);
            if (log)
                log("NPCMODES01 grenade_offer id=%08x item=%08x spell=%u token=%u squad_busy=1", a.id, use.item,
                    use.spell, nm_token);
            if (ordinary && log)
                log("ENEMYKIT01 decision=grenade id=%08x target=%08x item=%08x spell=%u token=%u reason=%s", a.id,
                    victim, use.item, use.spell, nm_token, kja_enemykit01::grenade_reason(intent));
            break;
        }
    }
    kja_heat::write_block(nm_map.data->host, nm_host);
}
