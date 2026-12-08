//  EQUIP01, GPL-2.0-only. KOTOR owns inventory; only the active pair is usable.
#include "kja_mapping.h"
#include "kja_blaster02_runtime_BLASTER02_v002.h"
#include "../game/g_local.h"
#include "../game/wp_saber.h"
#include "../cgame/cg_local.h"
#include "kja_equipment_v001.h"
#include "drawsnd01_policy_v001.h"
#include "kja_baton_BATON01_runtime_v001.h"
#include "kja_actor_equipment_COMP01c_v001.h"
#include "kja_blasters_BLASTER01_v001.h"
#include "kja_stance_impl_FORM02_v001.h"
#include "saberforms_policy_SABERFORMS01_v001.h"

extern void WP_SetSaber(gentity_t*, int, const char*);
extern void WP_RemoveSaber(gentity_t*, int);
extern void WP_SaberCatch(gentity_t*, gentity_t*, qboolean);
extern void G_InitPlayerFromCvars(gentity_t*);
extern void G_AddWeaponModels(gentity_t*);
namespace kja_blaster02_ja {
kja_blaster02::Frames frames;kja_blaster02::Hands hands;
bool fire_context=false;unsigned shot_hand=0;
}
static kja_loadout applied = {};
static bool initialized = false, valid = false;
static int appliedWeapon = WP_NONE;
static int eventSequence = 0;
static uint32_t attackEvents = 0;
static float stanceDefaultLength[2][8]{};

static uint32_t activeForm = 0, formApplyCount = 0;
static bool formPending = false;
static int activeStyle = SS_NONE;
static cvar_t* sf01Styles=nullptr;
static cvar_t* sf01Speed=nullptr;
static float sf01BaseSpeed[2]={1.f,1.f};
static float sf01AppliedSpeed=1.f;
static_assert(int(SS_FAST)==KJA_STYLE_FAST && int(SS_MEDIUM)==KJA_STYLE_MEDIUM
    && int(SS_STRONG)==KJA_STYLE_STRONG && int(SS_DESANN)==KJA_STYLE_DESANN
    && int(SS_TAVION)==KJA_STYLE_TAVION && int(SS_DUAL)==KJA_STYLE_DUAL
    && int(SS_STAFF)==KJA_STYLE_STAFF, "ST01 requires JA SP style numbering");

void KJA_EquipmentForget() {
    if (initialized && g_entities[0].client) {
        g_entities[0].client->ps.saber[0].readyAnim = -1;
        g_entities[0].client->ps.saber[1].readyAnim = -1;
    }
    KJA_BatonReset();
    stancePhase=0;stanceTarget=stancePrevious=-1;
    initialized = valid = formPending = false; activeForm=0; activeStyle=SS_NONE;
}
static int FormReadyAnim(int style, uint32_t form) {
    if (!form) return -1; // old peers, Force forms, unavailable or unsupported form
    switch(style) {
    case SS_FAST: case SS_TAVION: return BOTH_SABERFAST_STANCE;
    case SS_STRONG: return BOTH_SABERSLOW_STANCE;
    case SS_DUAL: return BOTH_SABERDUAL_STANCE;
    case SS_STAFF: return BOTH_SABERSTAFF_STANCE;
    default: return BOTH_STAND2;
    }
}

static int Weapon(uint32_t c) {
    if (kja_blade_class(c)) return WP_SABER;
    switch(c) {
    case KJA_W_PISTOL: return WP_BLASTER_PISTOL;
    case KJA_W_RIFLE: return WP_BLASTER;
    case KJA_W_REPEATER: return WP_REPEATER;
    case KJA_W_SNIPER: return WP_DISRUPTOR;
    case KJA_W_HEAVY: return WP_ROCKET_LAUNCHER;
    case KJA_W_GRENADE: return WP_THERMAL;
    default: return WP_MELEE;
    }
}
static const char* Saber(uint32_t c) {
    switch(c) {
    case KJA_W_STAFF: return "kja_staff";
    case KJA_W_SHORT: return "kja_short";
    case KJA_W_MELEE: return "kja_vibro";
    case KJA_W_MELEE_STAFF: return "kja_vibrostaff";
    default: return "kja_single";
    }
}
// A K2 item from the KJA ModelVariation block selects the
// ORIGINAL JKA hilt through data only: .sab "kja_mvs_<base>" (single) / "kja_mvd_<base>" (staff), base = MV minus
// the colour slot, shipped in kja_sabers_sbs_v001.pk3. A missing definition falls back to the class default.
// Each name is probed once (WP_SaberParseParms on a scratch saberInfo_t) and cached.
static const char* SaberFor(const kja_equipped_weapon& w) {
    const uint32_t mv = KJA_COLOR_MV(w.color);
    if (mv < 92u || mv > 247u || (w.weapon_class != KJA_W_SABER && w.weapon_class != KJA_W_STAFF))
        return Saber(w.weapon_class);
    static char names[32][16];
    static bool found[32];
    static int count = 0;
    char name[16];
    Com_sprintf(name, sizeof(name), "kja_mv%c_%03u", w.weapon_class == KJA_W_STAFF ? 'd' : 's', mv - (mv - 92u) % 12u);
    int i = 0;
    while (i < count && strcmp(names[i], name)) ++i;
    if (i == count) {
        if (count == 32) return Saber(w.weapon_class);
        static saberInfo_t probe;
        Q_strncpyz(names[i], name, sizeof(names[i]));
        found[i] = WP_SaberParseParms(name, &probe, qfalse) != qfalse;
        ++count;
        gi.Printf("KJA SABERSHIP01 %s mv=%u colour=%u -> %s\n", name, mv, KJA_COLOR_ENUM(w.color),
            found[i] ? "JKA hilt" : "no definition, class default");
    }
    return found[i] ? names[i] : Saber(w.weapon_class);
}
static saber_colors_t Color(uint32_t c) {
    static const saber_colors_t colors[] = {SABER_BLUE, SABER_RED, SABER_ORANGE,
        SABER_YELLOW, SABER_GREEN, SABER_BLUE, SABER_PURPLE,
        SABER_CYAN, SABER_SILVER, SABER_VIRIDIAN, SABER_BRONZE};
    c = KJA_COLOR_ENUM(c);
    return colors[c <= KJA_COLOR_LAST ? c : 0];
}
static void ConfigureBlade(gentity_t* ent, int slot, const kja_equipped_weapon& w) {
    WP_SetSaber(ent, slot, SaberFor(w));
    saberInfo_t& saber = ent->client->ps.saber[slot];
    kja_drawsnd01::suppress_peer_transition(saber,
        w.weapon_class == KJA_W_MELEE || w.weapon_class == KJA_W_MELEE_STAFF);
    for (int i=0; i<saber.numBlades; ++i) {
        saber.blade[i].color = Color(w.color);
        if(ent->s.number==0&&i<8)stanceDefaultLength[slot][i]=saber.blade[i].lengthMax;
        if (w.blade_length_mm) saber.blade[i].lengthMax = w.blade_length_mm * .036f;
    }
    // (design 6.6): disarm is impossible on both sides. Every reachable disarm site checks this flag
    // (wp_saber.cpp:5338/5377, bg_pmove.cpp:10374, g_combat.cpp:157/169); CLASS_KYLE is excluded by the template list.
    saber.saberFlags |= SFL_NOT_DISARMABLE;
    // Solid melee still participates in saber-vs-blade collisions, never shot blocking.
    if(w.weapon_class==KJA_W_MELEE||w.weapon_class==KJA_W_MELEE_STAFF)
        saber.saberFlags|=SFL_NOT_ACTIVE_BLOCKING|SFL_NOT_THROWABLE;
}
// Owned NPC sabers use the same K2 item -> .sab/colour/length mapping as the player.
void KJA_EquipmentConfigureBlade(gentity_t* ent, int slot, const kja_equipped_weapon& w) {
    if (ent && ent->client && (slot == 0 || slot == 1)) ConfigureBlade(ent, slot, w);
}

void KJA_EquipmentApply(gentity_t* ent, const kja_k2_block& input, usercmd_t* cmd) {
    if(!ent||!ent->client||!kja_actor_equipment::player_entity(ent->s.number))return;
    if (!kja::fresh(input) || !(input.flags & KJA_K2_RUNNING)) {valid=false;return;}
    const bool batonPhysicalAttack=cmd&&(cmd->buttons&(BUTTON_ATTACK|BUTTON_ALT_ATTACK));
    kja_loadout e; kja_get_loadout(&input, &e);
    if (e.tag != KJA_EQUIP_TAG && !KJA_BatonWasDenied()) {KJA_EquipmentForget();return;} // legacy peer only before a denied profile
    valid = kja_valid_loadout(&e) != 0;
    // pending profile retains native input, never a blade/punch. An invalid loadout
    // is denied only when it still carries the baton mark or follows a denied profile (BATON01 report: fail closed after a
    // denial); any other invalid loadout is the c007 cleared loadout again (no "BATON01 denied" line, no input strip).
    const bool batonDenied = valid ? kja_baton::marked(e) : (KJA_BatonWasDenied() || kja_baton::marked(e));
    static uint32_t deniedActor=KJA_ITEM_NONE,deniedRevision=0;
    static uint64_t deniedNextLog=0;
    if(batonDenied&&input.qpc>=deniedNextLog&&(deniedActor!=e.player_id||deniedRevision!=e.revision)){
        deniedNextLog=input.qpc+kja::frequency();
        deniedActor=e.player_id;deniedRevision=e.revision;
        gi.Printf("BATON01 denied actor=%08x revision=%u profile=UNQUALIFIED_OR_INVALID source_frame=%u source_qpc=%llu\n",
            e.player_id,e.revision,input.frame,static_cast<unsigned long long>(input.qpc));}

    if (!valid) {
        // A recognized but unreadable/newer loadout cannot retain an old gun.
        uint32_t rev=e.revision,id=e.player_id; e={}; e.tag=KJA_EQUIP_TAG; e.revision=rev;e.player_id=id;
    }
    const kja_equipped_weapon& right = e.right.weapon_class == KJA_W_NONE ? e.left : e.right;
    const bool dual = kja_one_hand_blade(e.right.weapon_class) && kja_one_hand_blade(e.left.weapon_class);
    const int weapon = batonDenied ? WP_NONE : KJA_BlasterWeapon(e.revision,right.weapon_class,Weapon(right.weapon_class));
    const int equipmentStyle = weapon != WP_SABER ? SS_NONE : dual ? SS_DUAL
        : (right.weapon_class == KJA_W_STAFF || right.weapon_class == KJA_W_MELEE_STAFF) ? SS_STAFF : SS_MEDIUM;
    playerState_t& ps = ent->client->ps;
    const bool genderChanged = !initialized || e.gender != applied.gender;
    kja_loadout geometryCompare=applied;
    geometryCompare.right.blade_length_mm=e.right.blade_length_mm;
    geometryCompare.left.blade_length_mm=e.left.blade_length_mm;
    const bool changed = !initialized || weapon != appliedWeapon || kja_actor_equipment::equipment_changed(e,geometryCompare);
    const uint32_t requestedForm = kja_saber_form(&e);
    if(!sf01Styles){sf01Styles=gi.cvar("kja_saberforms_styles","1",0);sf01Speed=gi.cvar("kja_saberforms_speed","1",0);
        gi.Printf("SABERFORMS01 JA config styles=%d speed=%d stances=asset_qualified dual_staff=preserved\n",sf01Styles->integer,sf01Speed->integer);}
    const int requestedStyle = sf01Styles->integer?kja_sf01::style(requestedForm,equipmentStyle):kja_form_style_for(requestedForm,equipmentStyle);
    const float requestedSpeed=sf01Speed->integer?kja_sf01::speed(requestedForm):1.f;
    const bool formChanged = !initialized || activeForm != requestedForm || activeStyle != requestedStyle || requestedSpeed!=sf01AppliedSpeed;
    const bool safe = kja_form_can_switch(ps.saberMove == LS_READY || ps.saberMove == LS_NONE,
        ps.weaponTime,ps.torsoAnimTimer,ps.saberInFlight,ps.saberLockTime > level.time,ent->health > 0) != 0;
    formPending = formChanged && !changed && !safe;
    const bool applyForm = changed || (formChanged && safe);
    if (applyForm) { activeForm=requestedForm;activeStyle=requestedStyle;++formApplyCount; }
    const int style = activeStyle;
    if (changed && weapon != WP_NONE && weapon != WP_SABER && weapon != WP_MELEE) {
        kja_blaster02_ja::frames.mark(kja_blaster02::switched,unsigned(weapon));
        kja_blaster02_ja::cache_weapon(weapon); // idempotent stock path; no shot-time loads
    }
    if (changed) {
        // A thrown saber belongs to the old equipment; catch its native entity
        // before replacing its model, rather than leaving it damaging the world.
        ps.saberBlocked = BLOCKED_NONE; ps.saberMove = LS_READY;
        if (ps.saberInFlight && ps.saberEntityNum > 0 && ps.saberEntityNum < ENTITYNUM_WORLD)
            WP_SaberCatch(ent, &g_entities[ps.saberEntityNum], qfalse);
        if (genderChanged && e.gender != KJA_SEX_UNKNOWN) {
            const bool female = e.gender == KJA_SEX_FEMALE;
            gi.cvar_set("sex",female?"f":"m");
            gi.cvar_set("snd",female?"jaden_fmle":"jaden_male");
            gi.cvar_set("g_char_model",female?"jedi_hf":"jedi_hm");
            gi.cvar_set("g_char_skin_head","head_a1");
            gi.cvar_set("g_char_skin_torso","torso_a1");
            gi.cvar_set("g_char_skin_legs","lower_a1");
            G_InitPlayerFromCvars(ent); // applies model AND caches the new sound directory
        }
        WP_RemoveSaber(ent,1); WP_RemoveSaber(ent,0); G_RemoveWeaponModels(ent);
        ps.weapon = weapon; ps.weaponstate = WEAPON_READY; ps.weaponTime = 0;
        ps.saberMove = LS_READY; ps.saberBlocked = BLOCKED_NONE;
        ps.torsoAnimTimer = 0; ent->client->fireDelay = 0;
        ps.saberStylesKnown = style ? 1<<style : 0;
        if (weapon == WP_SABER) {
            ConfigureBlade(ent,0,right);
            if (dual) ConfigureBlade(ent,1,e.left);
        }
        G_AddWeaponModels(ent);
        gi.Printf("KJA EQUIP01 player=%08x rev=%u classes=%u/%u weapon=%d style=%d dual=%d gender=%u valid=%d\n",
            e.player_id,e.revision,e.right.weapon_class,e.left.weapon_class,weapon,style,dual,e.gender,valid);
    }
    // Length arrives after the native item model loads. Apply at a safe neutral
    // boundary, preserving ignition, weapon/animation timers and in-flight sabers.
    if(!changed && safe && weapon==WP_SABER) {
        for(int slot=0;slot<(dual?2:1);++slot) {
            const auto& item=slot?e.left:right;
            for(int i=0;i<ps.saber[slot].numBlades&&i<8;++i) {
                auto& blade=ps.saber[slot].blade[i];
                const float length=item.blade_length_mm?item.blade_length_mm*.036f:stanceDefaultLength[slot][i];
                if(length>0&&fabs(blade.lengthMax-length)>.0001f) {
                    const float fraction=blade.lengthMax>0?blade.length/blade.lengthMax:0;
                    blade.lengthMax=length;blade.length=std::max(0.f,std::min(1.f,fraction))*length;
                    blade.lengthOld=std::min(blade.lengthOld,length);
                    gi.Printf("KJA STANCE01 blade item=%08x length_mm=%u source=%s\n",item.object_id,unsigned(length/.036f+.5f),item.blade_length_mm?"K2_loaded_model":"JA_fallback");
                }
            }
        }
    }
    if(changed){sf01BaseSpeed[0]=ps.saber[0].animSpeedScale;sf01BaseSpeed[1]=ps.saber[1].animSpeedScale;}
    if (applyForm) {
        // JA multiplies both sabers' scales for duals; sqrt keeps the requested total multiplier.
        sf01AppliedSpeed=requestedSpeed;
        const float factor=dual?sqrtf(requestedSpeed):requestedSpeed;
        ps.saber[0].animSpeedScale=sf01BaseSpeed[0]*factor;
        ps.saber[1].animSpeedScale=sf01BaseSpeed[1]*(dual?factor:1.f);
        gi.Printf("SABERFORMS01 JA apply raw=%u form=%u style=%d speed=%.3f native_K2_buffs=retained\n",kja_active_form(&e),activeForm,style,double(requestedSpeed));
        // Native PM_SetSaberMove(LS_READY) consumes readyAnim. No animation pin.
        // restart, timer reset or saber re-equip occurs for a form-only change.
        // ST02 replaces these stock fallbacks with authored loops/transitions.
        ps.saber[0].readyAnim=FormReadyAnim(style,activeForm);
        ps.saber[1].readyAnim=dual?FormReadyAnim(style,activeForm):-1;
        gi.Printf("KJA ST01 rev=%u requested=%u applied=%u style=%d ready=%d stock_pose=%d\n",
            e.revision,kja_active_form(&e),activeForm,style,ps.saber[0].readyAnim,activeForm!=0);
    }
    // ST02 ready selection only; attack chains, styles and weapon timers stay ST01.
    ps.saber[0].readyAnim=FORM01Ready(ent,FormReadyAnim(style,activeForm),activeForm,style,changed,applyForm,safe,(e.right.weapon_class==KJA_W_SABER||e.right.weapon_class==KJA_W_SHORT)&&e.left.weapon_class==KJA_W_NONE);
    ps.saber[1].readyAnim=dual?FormReadyAnim(style,activeForm):-1;
    // Enforce inventory/selection on every command, including after pickups.
    // give-all, respawn or a weapon-select bind. Do not restart attack timers.
    ps.stats[STAT_WEAPONS] = 1<<weapon;
    ps.weapon = weapon; ent->s.weapon = weapon;
    cg.weaponSelect = weapon;
    if (cmd) cmd->weapon = static_cast<byte>(weapon);
    if(cmd&&KJA_BlasterInput(ent,cmd->buttons)&&cg.zoomMode==2){cg.zoomMode=0;cg.zoomLocked=qfalse;} // K2 alt feat, no JA zoom/charge
    ps.saberStylesKnown = style ? 1<<style : 0;
    ps.saberAnimLevel = style; cg.saberAnimLevelPending = style;
    ps.dualSabers = dual ? qtrue : qfalse;
    ps.saber[0].saberFlags |= SFL_NOT_DISARMABLE; ps.saber[1].saberFlags |= SFL_NOT_DISARMABLE; // Every command
    // 1 is not consistently supported by SP charging/thermal selection. A
    // per-command refill provides infinite ammo through those native paths too.
    for (int i=0;i<AMMO_MAX;++i) ps.ammo[i]=0;
    if (weapon != WP_NONE && weapon != WP_SABER && weapon != WP_MELEE) ps.ammo[weaponData[weapon].ammoIndex]=999;
    KJA_BatonInput(ent,cmd,batonDenied,batonPhysicalAttack);
    applied=e; appliedWeapon=weapon; initialized=true;
}

void KJA_EquipmentStatus(kja_ja_block& output) {
    if (!initialized || !g_entities[0].client) return;
    const playerState_t& ps=g_entities[0].client->ps;
    kja_equipment_status s={};s.tag=KJA_EQUIP_TAG;s.revision=applied.revision;s.valid=valid;
    s.weapon=ps.weapon;s.weapons=ps.stats[STAT_WEAPONS];s.style=ps.saberAnimLevel;s.dual=ps.dualSabers;
    s.gender=applied.gender;
    s.blades_right=ps.saber[0].numBlades;s.blades_left=ps.dualSabers?ps.saber[1].numBlades:0;
    s.color_right=ps.saber[0].blade[0].color;s.color_left=ps.saber[1].blade[0].color;
    s.length_right_mm=static_cast<uint32_t>(ps.saber[0].blade[0].lengthMax/.036f+.5f);
    s.length_left_mm=static_cast<uint32_t>(ps.saber[1].blade[0].lengthMax/.036f+.5f);
    s.solid_right=!!(ps.saber[0].saberFlags2&SFL2_NO_BLADE);
    s.solid_left=!!(ps.saber[1].saberFlags2&SFL2_NO_BLADE);
    s.ammo=ps.ammo[weaponData[ps.weapon].ammoIndex];
    if (eventSequence>ps.eventSequence) eventSequence=ps.eventSequence;
    if (eventSequence<ps.eventSequence-MAX_PS_EVENTS) eventSequence=ps.eventSequence-MAX_PS_EVENTS;
    for (;eventSequence<ps.eventSequence;++eventSequence) {
        int event=ps.events[eventSequence&(MAX_PS_EVENTS-1)];
        if (event==EV_FIRE_WEAPON || event==EV_ALT_FIRE) ++attackEvents;
    }
    s.attack_events=attackEvents;
    char model[64],sound[64],sex[8];
    gi.Cvar_VariableStringBuffer("g_char_model",model,sizeof(model));
    gi.Cvar_VariableStringBuffer("snd",sound,sizeof(sound));
    gi.Cvar_VariableStringBuffer("sex",sex,sizeof(sex));
    const bool female=applied.gender==KJA_SEX_FEMALE;
    s.model_matches=!strcmp(model,female?"jedi_hf":"jedi_hm") && !strcmp(sex,female?"f":"m");
    const char* cached=g_entities[0].client->clientInfo.customBasicSoundDir;
    s.sound_matches=!strcmp(sound,female?"jaden_fmle":"jaden_male") && cached && !strcmp(cached,sound);
    kja_put_equipment_status(&output,&s);
    kja_form_status f={};f.tag=KJA_FORM_TAG;f.requested_form=kja_active_form(&applied);
    f.applied_form=activeForm;f.ready_anim=ps.saber[0].readyAnim;f.apply_count=formApplyCount;
    f.flags=(kja_form_present(&applied)?KJA_FS_PRESENT:0)
        |(valid&&kja_form_valid(&applied)?KJA_FS_VALID:0)
        |(valid&&kja_saber_form(&applied)?KJA_FS_ELIGIBLE:0)
        |(formPending?KJA_FS_PENDING:0)|(activeForm&&!KJA_ST02Anim(ps.saber[0].readyAnim)?KJA_FS_STOCK_POSE:0);
    kja_put_form_status(&output,&f);
}
