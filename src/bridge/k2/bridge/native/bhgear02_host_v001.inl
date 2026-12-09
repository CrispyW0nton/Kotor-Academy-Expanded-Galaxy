#include "bhgear_binding_v002.h"
#include "playergear256_payment.h"
// Included by the exact-image JR01 runtime after existing adapter declarations.
namespace kja_calo_host {
void configureBeta(const wchar_t*);
int playerWristReady(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,unsigned);
void playerWristWorn(bool,uint32_t,uint32_t,uint32_t,uint32_t);
void playerWristHook(uint32_t,uint32_t,uint32_t,uint32_t);
void playerWristPaid(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t);
void playerWristPulses(uint32_t,uint32_t,uint32_t,uint32_t);
unsigned playerWristKind();
int playerLiveFlameReady(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t);
void playerLiveFlameStop(bool);
bool playerWristReview();
bool playerWristTrace();
}
#include "player_wrist_rocket_wire.h"
#include "trackrocket243_host_v001.h"
namespace kja_calo_host { bool betaActorSafe(kja_enemy::Runtime&,uint32_t,uintptr_t); }
namespace kja_calo_host { bool grappleImpact361(DWORD,DWORD,DWORD,DWORD); }
namespace blaster13n { void grapnelCable361(const float*,const float*); void flame_spray355(const float*,const float*,uint32_t); }
namespace kja_calo_host { void flameDraw355(const kja_ja_block&); }
// The K2 save stores and restores non-party ObjectId. Use
// this identity across JA grants and Classic. Run only on the game thread.
namespace kja_mandjet50 {
int share=35;
std::unordered_set<uint64_t> announced;

void configure(const wchar_t* ini) {
    share=std::clamp(int(GetPrivateProfileIntW(L"kja",L"mandjet_share",35,ini)),0,100);
}

constexpr unsigned lowerAscii(unsigned ch) {
    return ch>='A' && ch<='Z' ? ch+'a'-'A' : ch;
}

constexpr bool starts(const char* text,const char* prefix) {
    while (*prefix) {
        if (!*text || lowerAscii(static_cast<unsigned char>(*text++))!=
                      lowerAscii(static_cast<unsigned char>(*prefix++))) return false;
    }
    return true;
}

constexpr bool same(const char* text,const char* value) {
    if (!starts(text,value)) return false;
    for (; *value; ++value) ++text;
    return !*text;
}

constexpr bool authored(const char* module,const char* tag) {
    if (same(module,"kja_foundry") || starts(tag,"hk50") || starts(tag,"n_hk50") ||
        same(tag,"hk47") || starts(tag,"p_hk47") ||
        same(tag,"p_mand") || same(tag,"mand") || same(tag,"g_mandalore")) return true;
    if (same(module,"tar_m02ae"))
        return same(tag,"bendakstar021") || same(tag,"tar02_bendak021") ||
               same(tag,"hi144_bendak021");
    if (same(module,"tat_m18ac"))
        return same(tag,"calonord2") || same(tag,"bp_calo_ambush_2");
    if (same(module,"tat_m18aa"))
        return same(tag,"g_jagi") || same(tag,"g_jagi001") || same(tag,"hi144j");
    if (same(module,"kas_m25aa")) return same(tag,"kas25_mandcomm");
    if (same(module,"302nar")) return same(tag,"kja_srspd_pilot");
    return same(module,"danm14ac") && same(tag,"dan14_sherruk");
}

constexpr bool mandalorianAppearance(unsigned row) {
    return row==35 || row==351 || row==352 || row==688 || row==689;
}

constexpr bool mandalorianTag(const char* tag) {
    return starts(tag,"mandalorian") || starts(tag,"n_mandalorian") ||
        starts(tag,"g_mandalor") || starts(tag,"n_mand_") || starts(tag,"g_mand_") ||
        starts(tag,"mand_sentry") || same(tag,"mand_lead") || same(tag,"man_guide") ||
        starts(tag,"npc_mandy_") || starts(tag,"kas25_mand") ||
        starts(tag,"dan14ac_mand") || starts(tag,"mndbntyhunter") || starts(tag,"otgm_mand_");
}

constexpr uint32_t hashText(uint32_t hash,const char* text) {
    for (; *text; ++text)
        hash=(hash^lowerAscii(static_cast<unsigned char>(*text)))*16777619u;
    return hash*16777619u; // include a zero separator
}

constexpr uint32_t rollKey(const char* module,const char* tag,uint32_t id) {
    auto hash=hashText(hashText(2166136261u,module),tag);
    for (unsigned shift=0;shift<32;shift+=8)
        hash=(hash^((id>>shift)&0xffu))*16777619u;
    // Mix all bits again before mapping neighboring object IDs to buckets.
    hash^=hash>>16;
    hash*=0x7feb352du;
    hash^=hash>>15;
    hash*=0x846ca68bu;
    return hash^(hash>>16);
}

bool allows(const char* module,uint32_t player,uint32_t actor,uintptr_t creature) {
    if (!module[0] || !creature || !player || player==KJA_ITEM_NONE ||
        !actor || actor==KJA_ITEM_NONE || actor==player) return true;
    if (same(module,"kja_foundry")) return true;
    char tag[32]{};
    kja_companion_native::tag(actor,tag);
    if (authored(module,tag)) return true;
    if (!mandalorianAppearance(unsigned(kja_dm01_k2::appearance_row(creature))) &&
        !mandalorianTag(tag)) {
        char model[33]{};
        if (!kja_dm01_k2::model_of(creature,model) || !starts(model,"n_mandalorian"))
            return true;
    }
    if ((!kja_enemy_native::is_enemy(actor,player) && !kja_enemy_native::is_enemy(player,actor)) ||
        kja_companion_native::member(actor)) return true;

    const auto key=rollKey(module,tag,actor);
    const unsigned roll=key%100u;
    const bool flies=roll<unsigned(share);
    if (announced.insert((uint64_t(key)<<32)|actor).second)
        log("MANDJET50 module=%s id=%08x tag=%s roll=%u flies=%d share=%d",
            module,actor,tag[0]?tag:"<untagged>",roll,int(flies),share);
    return flies;
}

bool allowsInArea(uint32_t actor,uint32_t area) {
    const auto& rt=kja_enemy::runtime;
    return rt.area!=area || allows(rt.module,rt.player,actor,kja_enemy_native::creature(actor));
}
} // namespace kja_mandjet50

namespace bhgear02_host {
bool enabled = false;
bool fault = false;
unsigned profile = 0;

struct Device {
    const char* tag;
    DWORD slots;
    unsigned base;
    unsigned feat;
};

int calokit01Dispatch(uintptr_t, uintptr_t);

Device devices[] = {
    {"kja_bhjet", 1024, 0, 0},
    {"kja_bhhook", 384, 0, 0},
    {"kja_bhflame", 128, 0, 0},
    {"kja_bhbolt", 256, 0, 0},
    {"kja_bhrocket", 256, 0, 0},
};

void configure(const wchar_t* ini) {
    kja_mandjet50::configure(ini);
    kja_calo_host::configureBeta(ini);
    kja_tall57::configure(ini); // [trackrocket243] tall_rows tall_blast
    trackrocket243::tallVictims=kja_tall57::blastOn?&kja_tall57::blastVictims:nullptr;
    configureWhip57(ini); // [bhkit57_whip]
    configureG5(ini); // [bhkit57_feats] [bhkit57_darts]
    using namespace kja_ranged_mode_key;
    log("BENCH57 workbench tier gate %s", kja_bench57::install(ini_text(ini, L"bhauthority", L"profile", L"") == "K1Campaign",
        ini_uint(ini, L"bench57", L"enabled", 1) != 0)); // (case-81e2518b8d)
    log("BENCH64 upgrade tier gate %s (K1: any upgrade fits any item, as in KOTOR I)", kja_bench57::install_upgrades(
        ini_text(ini, L"bhauthority", L"profile", L"") == "K1Campaign", ini_uint(ini, L"bench57", L"upgrades", 1) != 0));
    if (!ini_uint(ini, L"kja", L"bhgear02", 0)) return;
    const auto campaign = ini_text(ini, L"bhauthority", L"profile", L"");
    profile = campaign == "K2" ? 2 : campaign == "K1Campaign" ? 3 : 0;
    if (!profile) return;

    for (unsigned i = 0; i < 5; ++i) {
        wchar_t base[24]{}, feat[24]{};
        swprintf_s(base, L"base%u", i + 1);
        swprintf_s(feat, L"feat%u", i + 1);
        devices[i].base = ini_uint(ini, L"bhauthority", base, 65535);
        devices[i].feat = ini_uint(ini, L"bhauthority", feat, 65535);
        if (devices[i].base >= 256 || devices[i].feat >= 65535) return;
        for (unsigned previous = 0; previous < i; ++previous) {
            if (devices[i].base == devices[previous].base || devices[i].feat == devices[previous].feat) return;
        }
    }
    enabled = true;
    trackrocket243::configure(ini,profile==3);
    kja_item_runtime::calokit01_wrist_dispatch = calokit01Dispatch;
}

static char flightHint[144]{};
static float hudFuel=100.f, hudThrust=.65f;
static bool flightHintReady = false;
static uint64_t flightHintUntil = 0;
static void (*flightHintPrevious)(uintptr_t,float) = nullptr;

static void flight_hint_overlay(uintptr_t mi,float dt) {
    if (flightHintPrevious) flightHintPrevious(mi,dt);
    if (!flightHintReady || !flightHint[0] || host.gui || host.paused ||
        host.scripted_reason || !foreground()) return;
    const auto now = GetTickCount64();
    if (flightHintUntil && now >= flightHintUntil && hudFuel>=99.99f) return;
    int w = 0, h = 0;
    if (!kja_int03_hud::native_gui_size(w,h) || w <= 0 || h <= 0) return;
    if (!flightHintUntil) {
        flightHintUntil = now + 5000;
        log("PLAYERJET148 hint %s",flightHint);
    }
    const float color[]{1.f,.92f,.65f};
    if (hudFuel<99.99f) {
        char gauge[40]; snprintf(gauge,sizeof(gauge),"JET  %3d%%",int(std::clamp(hudFuel,0.f,100.f)+.5f));
        kja_int03_hud::gl_text(gauge,{w*.84f,h*.18f},color,.9f,w,h);
    }
    if (now<flightHintUntil) kja_int03_hud::gl_text(flightHint,{w*.05f,h-200.f*std::clamp(h/1080.f,.75f,1.5f)},color,.9f,w,h);
}

// Called after the existing gameplay key claims and before publishing JA binds.
void claim(const wchar_t* ini) {
    if (!enabled) return;
    const bool customUse = !kja_ranged_mode_key::ini_text(ini,L"kja",L"bhgear02_use_key",L"").empty();
    for (const auto& row : bhgear_binding::claim(input01, ini, game_ini)) {
        log("PLAYERJET148 bind action=%s requested=%d accepted=%d overlay_conflict=%d",
            row.action, row.requested, row.accepted, int(row.overlay_conflict));
        if (!strcmp(row.action,"gearuse"))
            ordnance_host::customFlameKey = customUse && row.accepted>0 && row.accepted==row.requested;
        if (strcmp(row.action,"gearflight") || row.requested == -1 || !input01.valid) continue;
        if (row.accepted)
            snprintf(flightHint,sizeof(flightHint),"%s: jet  Space/Ctrl: up/down  Shift: boost  G: throw/hold projector   Alt+G: list",
                kja_input::key_name(row.accepted).c_str());
        else
            snprintf(flightHint,sizeof(flightHint),"Jetpack key unavailable");
        if (kja_hud02::runtime.overlay != flight_hint_overlay) {
            flightHintPrevious = kja_hud02::runtime.overlay;
            kja_hud02::runtime.overlay = flight_hint_overlay;
        }
    }
}

struct Worn { DWORD left, right, belt, mask, rejected, beltItem, flameItem; };

bool learned(uintptr_t stats,unsigned index,bool prerequisites) {
    const auto owns=[&](unsigned i) {
        return kja_blaster_native::has(stats,static_cast<uint16_t>(devices[i].feat));
    };
    // the rocket feat (with its blaster prerequisite) also covers the all-in-one launcher's flame and stun beam.

    if (index==2 && !owns(2) && owns(4) && owns(3)) return true;
    if (!owns(index)) return false;
    if (!prerequisites) return true;
    // Jetpack and flame no longer need the hook feat.
    return index!=4 || owns(3);
}

bool tag_matches(unsigned index,const char* tag) {
    if (!tag) return false;
    if (!_stricmp(tag,devices[index].tag)) return true;
    return companionkit181::enabled &&
        ((index==2 && !_stricmp(tag,companionkit181::FlameItem)) ||
         (index==4 && !_stricmp(tag,companionkit181::RocketItem)));
}

DWORD readSlot(uintptr_t inventory, uintptr_t stats, DWORD slot, DWORD& rejected, bool prerequisites=false, DWORD* exact=nullptr) {
    using Slot = uintptr_t(__thiscall*)(uintptr_t, DWORD);
    const auto item = reinterpret_cast<Slot>(0x6d0620)(inventory, slot);
    if (!item) return 0;
    const auto base = kja_cb_native::field<uint32_t>(item, 0x0c);
    // CSWSItem embeds the game-object tag at +0x28 (K2 LoadFromTemplate).
    const auto* tag = kja_cb_native::field<const char*>(item, 0x28);
    if (!tag) return 0;

    for (DWORD i = 0; i < 5; ++i) {
        const auto& device = devices[i];
        if (device.base != base || !(device.slots & slot) || !tag_matches(i,tag)) continue;
        if (!learned(stats,i,prerequisites)) {
            rejected |= 1u << (i + 1);
            return 0;
        }
        if(exact) *exact=kja_cb_native::field<uint32_t>(item,0x14);
        return i + 1;
    }
    return 0;
}

// Which property of a worn wrist item is this ability (stun = 116)?
int wristProperty355(uintptr_t item, DWORD kind) {
    if (!item) return -1;
    for (int i = 0; i < 4; ++i) {
        const auto prop = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,int)>(0x604260)(item,i);
        if (!prop) break;
        if (kja_cb_native::field<uint16_t>(prop,0) != 10) continue;
        const auto spell = kja_cb_native::field<uint16_t>(prop,2);
        if ((kind == bhwire::Flame && (spell == 323 || spell == 332)) || (kind == bhwire::Bolt && (spell == 324 || spell == 333)) ||
            (kind == bhwire::Rocket && (spell == 325 || spell == 334)) || (kind == 116 && spell == 116)) return i;
    }
    return -1;
}
bool allInOne355(uintptr_t item) {
    if (!item || kja_cb_native::field<uint32_t>(item,0x0c) != devices[4].base ||
        !tag_matches(4,kja_cb_native::field<const char*>(item,0x28))) return false;
    return wristProperty355(item,bhwire::Flame) > 0 && wristProperty355(item,bhwire::Rocket) >= 0;
}
uintptr_t allInOneWorn355(uintptr_t inventory) {
    const auto item = inventory ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,DWORD)>(0x6d0620)(inventory,256) : 0;
    return allInOne355(item) ? item : 0;
}
// Live play: two rockets (one back every 10 s) and eight bursts of flame (one every 4 s), like the single devices.
struct Pool355 { uint32_t item = 0; int rocket = 2, flame = 8; uint64_t rocketAt = 0, flameAt = 0; };
inline Pool355 pool355;
Pool355& pools355(uint32_t item) {
    const uint64_t now = GetTickCount64();
    if (pool355.item != item) pool355 = {item,2,8,now,now};
    static uint64_t key = 0;
    if (GetAsyncKeyState('G') & 0x8001) key = now;
    if (pool355.rocket >= 2) pool355.rocketAt = now;
    if (pool355.flame >= 8) pool355.flameAt = now;
    if (now - key >= 2500) {
        if (pool355.rocket < 2 && now - pool355.rocketAt >= 10000) { ++pool355.rocket; pool355.rocketAt = now; }
        if (pool355.flame < 8 && now - pool355.flameAt >= 4000) { ++pool355.flame; pool355.flameAt = now; }
    }
    return pool355;
}

bool sample(DWORD actor, DWORD area, Worn& gear,bool player=false,bool ownedAlly=false) {
    __try {
        const auto creature = kja_blaster_native::actor(actor);
        if (!creature || kja_cb_native::field<uint32_t>(creature, 0x90) != area ||
            kja_cb_native::hp(creature) <= 0) return false;
        const auto inventory = kja_cb_native::field<uintptr_t>(creature, 0x1150);
        const auto stats = kja_cb_native::field<uintptr_t>(creature, 0x1198);
        if (!inventory || !stats) return false;
        gear.left = readSlot(inventory, stats, 128, gear.rejected,player,&gear.flameItem);
        if (gear.left!=bhwire::Flame) gear.flameItem=0;
        gear.right = readSlot(inventory, stats, 256, gear.rejected,player);
        if (!gear.left && gear.right==bhwire::Rocket && learned(stats,2,player)) // Enemies wearing the all-in-one get its flame too
            if (const auto all=allInOneWorn355(inventory)) {
                gear.left=bhwire::Flame;
                gear.flameItem=kja_cb_native::field<uint32_t>(all,0x14);
            }
        gear.belt = !ownedAlly && companionkit181::forbid_flight(actor) ? 0u :
            readSlot(inventory, stats, 1024, gear.rejected,player,&gear.beltItem);
        if(player && (!gear.beltItem || gear.beltItem==0x7f000000u)) gear.belt=0;
        gear.mask = ((1u << gear.left) | (1u << gear.right) | (1u << gear.belt)) & (6u | bhwire::WristMask);
        if (player && gear.right==bhwire::Rocket && trackrocket243::trained(stats)) gear.mask|=trackrocket243::trackingMask;
        if (gear.right==bhwire::Rocket && learned(stats,3,player)) // The all-in-one's bolt joins the JKA gear cycle
            if (const auto all57=allInOneWorn355(inventory); all57 && wristProperty355(all57,bhwire::Bolt)>0) gear.mask|=1u<<bhwire::Bolt;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = true;
        return false;
    }
}

bool testmap02_equipped(DWORD actor,DWORD area) {
    Worn gear{};
    return enabled&&!fault&&sample(actor,area,gear)&&gear.belt==1;
}

bool bendakfix01_kit_equipped(DWORD actor, DWORD area) {
    Worn gear{};
    return enabled && !fault && profile == 2 && sample(actor, area, gear) &&
           gear.belt == 1 && gear.left == 3 && gear.right == 5;
}

bool playerOrdnanceBlocked() {
    const auto& rt=kja_enemy::runtime;
    const auto mask=rt.player_effects.mask;
    return (mask&KJA_NPC_E_KNOCKDOWN) || kja_stun::held(mask);
}

bool flameInputContext(DWORD actor,DWORD area,DWORD epoch) {
    using namespace ordnance_host;
    if (!admitted || context.actor!=actor || context.area!=area || context.epoch!=epoch ||
        !ordnance243_gate(kja_script::read(),true) || keyboard.picker()) return false;
    const auto current=live();
    return current==context || paidFlameRemoval(context,current);
}

bool flameFallbackAllowed() {
    using namespace ordnance_host;
    return customFlameKey && !keyboard.picker() && keyboard.gesture.phase!=input::Phase::flame;
}

flamelive273::Stop liveFlameInput(const bhwire::Exchange& offer) {
    using namespace ordnance_host;
    using flamelive273::Stop;
    if (offer.live.context!=flameContext || !flameInputContext(offer.actor,offer.area,offer.epoch))
        return Stop::Authority;
    if (!offer.live.input) return flameFallbackAllowed() ? Stop::None : Stop::Authority;
    return flameInput.stop(offer.live.input,offer.live.item,down(ordnanceVk()));
}

#include "calokit01_wrist_native_v002.inl"

uint32_t usableHook(DWORD actor,const Worn& gear) {
    const DWORD slot=gear.left==2 ? 128u : gear.right==2 ? 256u : 0u;
    if (!slot) return 0;
    __try {
        const auto body=kja_blaster_native::actor(actor);
        const auto inv=body?kja_cb_native::field<uintptr_t>(body,0x1150):0;
        const auto item=inv?reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,DWORD)>(0x6d0620)(inv,slot):0;
        if (!item || !reinterpret_cast<bool(__thiscall*)(uintptr_t,uintptr_t,int,int)>(0x5d2f80)(body,item,0,0))
            return 0;
        return kja_cb_native::field<uint32_t>(item,0x14);
    } __except(EXCEPTION_EXECUTE_HANDLER) { return 0; }
}

// Called by the existing native ordnance scan on the admitted player.
inline bool hookRemoved30 = true; // The grapple hook is gone
uint32_t hook361(uintptr_t body,uint32_t carried) {
    if (hookRemoved30 || !enabled || fault || !body) return 0;
    const auto inv=kja_cb_native::field<uintptr_t>(body,0x1150);
    const auto stats=kja_cb_native::field<uintptr_t>(body,0x1198);
    if (!inv || !stats || !learned(stats,1,true)) return 0;
    DWORD rejected=0,id=0;
    for (DWORD slot:{128u,256u})
        if (readSlot(inv,stats,slot,rejected,true,&id)==2 && id && id!=KJA_ITEM_NONE) return id;
    return carried!=KJA_ITEM_NONE ? carried : 0;
}

uintptr_t stunItem361(uintptr_t body) {
    if (!enabled || fault || !body) return 0;
    const auto inv=kja_cb_native::field<uintptr_t>(body,0x1150);
    const auto stats=kja_cb_native::field<uintptr_t>(body,0x1198);
    if (stats && learned(stats,2,true))
        if (const auto all=allInOneWorn355(inv); all && wristProperty355(all,116)>0) return all;
    const auto it=inv ? ordnance_host::worn(inv,128) : 0;
    if (!it || !stats || !learned(stats,2,true) || kja_cb_native::field<uint32_t>(it,0x0c)!=115) return 0;
    const char* tag=kja_cb_native::field<const char*>(it,0x28);
    const auto prop=kja_enemy::runtime.ek04_item_property(it,0);
    const auto row=kja_item_native::row(116);
    return tag && !_stricmp(tag,"sb294_stun") && prop && row && kja_item_native::script_is(row,"k_sup_droid") &&
        kja_cb_native::field<uint16_t>(prop,0)==10 && kja_cb_native::field<uint16_t>(prop,2)==116 &&
        kja_cb_native::field<uint16_t>(prop,6)==6 && kja_cb_native::field<uint8_t>(prop,12) &&
        !kja_enemy::runtime.ek04_item_property(it,1) ? it : 0;
}

const char* rocketHint361(uintptr_t body) {
    const auto inventory=kja_cb_native::field<uintptr_t>(body,0x1150);
    const auto item=inventory ? ordnance_host::worn(inventory,256) : 0;
    if (!item || kja_cb_native::field<uint32_t>(item,0x0c)!=devices[4].base ||
        !tag_matches(4,kja_cb_native::field<const char*>(item,0x28)))
        return "Equip the launcher on the right forearm";
    const auto stats=kja_cb_native::field<uintptr_t>(body,0x1198);
    if (!stats || !learned(stats,4,true)) return "Wrist Ordnance and Marksmanship required";
    if (!trackrocket243::hostEnabled) return "Wrist rockets disabled in settings";
    return "Launcher property unavailable";
}
bool stun361(uintptr_t body) {
    __try { return stunItem361(body)!=0; }
    __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}
void fireStun361(uintptr_t body) {
    __try {
        const auto it=stunItem361(body);
        if (!it || !kja_item_runtime::original_select || !kja_item_runtime::authorized(body)) return;
        const uint32_t id=kja_cb_native::field<uint32_t>(it,0x14);
        uint16_t uses=0;
        const bool all=allInOne355(it);
        static uint64_t nextStun355=0;
        if (all ? GetTickCount64()<nextStun355 : !id || id==KJA_ITEM_NONE || !kja_enemy::runtime.hk_flame_uses({id,0,116,true},uses) || !uses) {
            grenade01_toast("Reloading",1600); return;
        }
        const auto target=kja_target02::force_target();
        const auto enemy=kja_target02::resolve_hostile(kja_target02::client(),target);
        const auto victim=enemy ? kja_item_native::resolve(kja_item_native::server(),target) : 0;
        if (!victim || kja_cb_native::hp(victim)<=0) { grenade01_toast("Aim at a hostile target",1600);return; }
        const auto at=kja_item_native::field<kja_vec3>(victim,0x94);
        const auto from=kja_item_native::field<kja_vec3>(body,0x94);
        const auto range=std::hypot(std::hypot(at.x-from.x,at.y-from.y),at.z-from.z);
        if (!(range<=4.5f)) { grenade01_toast("Stun target out of range",1600); return; }
        // Retail spell 116 owns the animation, property debit, saving throw and stun effect.
        const auto ok=kja_item_runtime::select(body,0,id,uint8_t(all ? wristProperty355(it,116) : 0),0,target,&at,ordnance_host::context.area,0);
        if (all && ok) nextStun355=GetTickCount64()+6000;
        grenade01_toast(ok ? "Stun projector fired" : "Projector busy",1200);
    } __except(EXCEPTION_EXECUTE_HANDLER) { grenade01_toast("Projector unavailable",1200); }
}

// Ledger::selected carries
// (press serial << 8) | bhwire::Bolt for 300 ms after the press, else 0.
namespace wristone62 {
inline uint32_t serial = 0;
inline DWORD at = 0;
inline void press() { serial = (serial + 1) & 0xffffffu; if (!serial) serial = 1; at = GetTickCount(); }
inline DWORD selected() { return serial && GetTickCount() - at < 300 ? (DWORD(serial) << 8) | DWORD(bhwire::Bolt) : 0; }
inline uint32_t launcher(uintptr_t body) { // the worn right-forearm item id (dart57Row / whip57Row checked it is the launcher)
    const auto inv = body ? kja_cb_native::field<uintptr_t>(body, 0x1150) : 0;
    const auto it = inv ? ordnance_host::worn(inv, 256) : 0;
    const uint32_t id = it ? kja_cb_native::field<uint32_t>(it, 0x14) : 0;
    return id == KJA_ITEM_NONE ? 0 : id;
}
}
// The Alt+G picker's wrist blaster row, Classic only (patch_wheelbolt57_v001 docstring): the worn
// all-in-one's bolt property (WRISTBOLT57) or a kja_bhbolt on the right forearm, with the bolt learned (device 3).
bool bolt57Row(uintptr_t body, uint32_t& item, uint8_t& property) {
    __try {
        const bool classic62 = kja::galaxy_travel204::classic355 && kja::galaxy_travel204::classic355();
        if (!enabled || fault || !body || (!classic62 && !(kja_enemy::runtime.live() && kja_enemy::runtime.in.action))) return false;
        const auto inv=kja_cb_native::field<uintptr_t>(body,0x1150);
        const auto stats=kja_cb_native::field<uintptr_t>(body,0x1198);
        if (!inv || !stats || !learned(stats,3,true)) return false;
        if (const auto all=allInOneWorn355(inv)) {
            const int p=wristProperty355(all,bhwire::Bolt);
            if (p>=0) { item=kja_cb_native::field<uint32_t>(all,0x14); property=uint8_t(p); return item && item!=KJA_ITEM_NONE; }
        }
        const auto it=ordnance_host::worn(inv,256);
        if (!it || kja_cb_native::field<uint32_t>(it,0x0c)!=devices[3].base ||
            !tag_matches(3,kja_cb_native::field<const char*>(it,0x28))) return false;
        const int p=wristProperty355(it,bhwire::Bolt);
        if (p<0) return false;
        item=kja_cb_native::field<uint32_t>(it,0x14); property=uint8_t(p);
        return item && item!=KJA_ITEM_NONE;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}
void fireBolt57(uintptr_t body) {
    __try {
        uint32_t id=0; uint8_t property=0;
        if (!bolt57Row(body,id,property) || !kja_item_runtime::original_select || !kja_item_runtime::authorized(body)) {
            grenade01_toast("Wrist blaster unavailable",1600); return;
        }
        if (!(kja::galaxy_travel204::classic355 && kja::galaxy_travel204::classic355())) {
            wristone62::press();
            log("WRISTONE62 v001 wheel bolt press=%u item=%08x property=%u", wristone62::serial, id, unsigned(property));
            grenade01_toast("Wrist blaster", 900); return;
        }
        const auto target=kja_target02::force_target();
        const auto enemy=kja_target02::resolve_hostile(kja_target02::client(),target);
        const auto victim=enemy ? kja_item_native::resolve(kja_item_native::server(),target) : 0;
        if (!victim || kja_cb_native::hp(victim)<=0) { grenade01_toast("Aim at a hostile target",1600); return; }
        const auto at=kja_item_native::field<kja_vec3>(victim,0x94);
        // The personal bar's own selection: WRISTBOLT57 makes it playerJetClassic's Bolt ability (nativeImpact + burst).
        const auto ok=kja_item_runtime::select(body,0,id,property,0,target,&at,ordnance_host::context.area,0);
        log("WHEELBOLT57 fire item=%08x property=%u target=%08x ok=%d",id,unsigned(property),target,int(ok));
        grenade01_toast(ok ? "Wrist blaster fired" : "Wrist blaster busy",1200);
    } __except(EXCEPTION_EXECUTE_HANDLER) { grenade01_toast("Wrist blaster unavailable",1200); }
}

uint32_t wristItemId(DWORD actor,DWORD kind) {
    __try {
        const auto body=kja_blaster_native::actor(actor);
        const auto item=body?calokit01Worn(body,kind):0;
        return item?kja_cb_native::field<uint32_t>(item,0x14):0;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return 0; }
}

// ORDNANCE243 submits one release, on the host game thread, with a JA-space sight direction.
bool queueWristRocket(uint32_t actor,uint32_t area,uint32_t epoch,uint32_t item,
                      trackrocket243::Mode mode,trackrocket243::Vec sight,uint64_t edge) {
    using namespace trackrocket243;
    const auto& rt=kja_enemy::runtime;
    if (!hostEnabled || !enabled || !rt.live() || !rt.in.action || !rt.in.focus ||
        rt.in.loading || rt.in.scripted || rt.in.paused || rt.player!=actor || rt.area!=area ||
        !epoch || !item || !edge || !finite(sight) || !(length(sight)>.01f)) return false;
    Worn gear{};
    if (!sample(actor,area,gear,true) || !canUse(mode,gear.right==bhwire::Rocket,(gear.mask&trackingMask)!=0) ||
        wristItemId(actor,bhwire::Rocket)!=item || !channel().open(true)) return false;
    FireRequest prior{};
    const uint32_t pid=GetCurrentProcessId();
    if (channel().readFire(prior) && prior.host==pid && prior.actor==actor && prior.area==area &&
        prior.epoch==epoch && prior.edge>=edge) return false;
    channel().postFire({pid,area,actor,epoch,item,GetTickCount(),edge,mode,sight});
    return true;
}

#include "bhkit57_g5_host_v001.inl" // Own Whipcord / Toxic Darts feats + the Toxic Darts row
#include "bhkit57_whip_host_v003.inl" // The whipcord + tied-up stun + per-body cord
#include "ordnance243_native_wrist_v001.inl"

void frame(bool allowed, DWORD actor, DWORD area, DWORD epoch, DWORD tick, unsigned __int64 qpc) {
    if (!enabled) return;
    flightHintReady = false;
    Worn gear{};
    const bool usable = allowed && !fault && actor && actor != 0x7f000000u &&
        area && area != 0x7f000000u && epoch && qpc && sample(actor, area, gear,true);
    if (usable) playergear256FinishLastUse(actor,area,epoch,gear);
    else playergear256Exhausted = {};
    if (kja_calo_host::playerWristReview()) {
        const DWORD hook=0; // usableHook never matched (that .uti carries kja_bhrocket)
        const auto kind=kja_calo_host::playerWristKind();
        const uint32_t own62=usable ? kja_calo_host::playerOwnItem62() : 0;
        const auto item=own62 ? own62 : kind==2 ? hook : !usable || !kind ? 0 :
            kind==bhwire::Flame && gear.flameItem ? gear.flameItem : wristItemId(actor,kind);
        kja_calo_host::playerWristWorn(usable,actor,area,epoch,item);
        if (hook) kja_calo_host::playerWristHook(actor,area,epoch,hook);
    }
    auto* shared = bhwire::link().acquire(usable);
    if (!shared) return;
    const DWORD pid = GetCurrentProcessId();
    auto* book = bhwire::ledger(*shared, pid, usable);
    DWORD target=0,generation=0,hitSerial=0,hitItem=0,cable=0; float a[3]{},b[3]{};
    if (book) {
        static DWORD previousBelt=0;
        if (usable) {
            const bool same = book->magic == bhwire::Magic && book->actor == actor &&
                book->area == area && book->epoch == epoch && book->profile == profile;
            unsigned revision=jettravel243::beltRevision(book->mask);
            if(!same || gear.beltItem!=previousBelt) revision=jettravel243::nextBeltRevision(revision);
            previousBelt=gear.beltItem;
            const auto mask=gear.mask|(revision<<jettravel243::beltRevisionShift);
            const bool changed = !same || book->left != gear.left || book->right != gear.right ||
                book->belt != gear.belt || book->mask != mask;
            if (!same || !bhwire::valid(book->pools)) book->pools = bhwire::initial();
            book->magic = bhwire::Magic;
            book->pid = pid;
            book->actor = actor;
            book->area = area;
            book->epoch = epoch;
            book->profile = profile;
            book->stamp = GetTickCount();
            book->left = gear.left;
            book->right = gear.right;
            book->belt = gear.belt;
            book->mask = mask;
            auto& hook=shared->hooks[book-shared->books];
            const bool tool=false; // Hooks keeps the jet thrust + modifiers
            if (!same) hook={};
            if (!tool || hook.item!=ordnance_host::hookItem || hook.command!=ordnance_host::hookSerial) {
                const DWORD thrust=hook.thrust; hook={}; hook.thrust=thrust;
            }
            hook.modifiers=(ordnance_host::down(VK_SPACE)?1u:0u) |
                (ordnance_host::down(VK_CONTROL)?2u:0u) | (ordnance_host::down(VK_SHIFT)?4u:0u);
            hudThrust=std::clamp(hook.thrust*.01f,.55f,1.25f);
            if (tool) {
                hook.item=ordnance_host::hookItem; hook.command=ordnance_host::hookSerial;
                if (hook.cableStamp && GetTickCount()-hook.cableStamp<120) {
                    cable=hook.cableStamp; std::copy_n(hook.start,3,a); std::copy_n(hook.end,3,b);
                }
                if (hook.hit && !hook.consumed) {
                    hook.consumed=1;
                    if (GetTickCount()-hook.when<=250) {
                        target=hook.hit;generation=hook.generation;hitSerial=hook.command;hitItem=hook.item;
                    }
                }
            }
            hudFuel=book->pools.fuel;
            book->selected = wristone62::selected();
            flightHintReady = gear.belt == 1;
            book->flameItem = gear.flameItem;
            const bool inputSafe = gear.flameItem && (ordnance_host::flameInput.item || ordnance_host::customFlameKey) &&
                flameInputContext(actor,area,epoch);
            book->flameInput = inputSafe ? ordnance_host::flameInput : bhwire::FlameInput{};
            book->flameContext = inputSafe ? ordnance_host::flameContext : 0;
            book->flameFallback = inputSafe && flameFallbackAllowed();
            book->flameRejected = gear.rejected & (1u<<bhwire::Flame);
            shared->gates[tick % bhwire::GateCount] = {qpc, pid, actor};
            static DWORD lastRejected = 0;
            if (changed || lastRejected != gear.rejected) {
                log("BHGEAR02 loadout profile=%lu actor=%08lx left=%lu right=%lu belt=%lu admitted=%lu feat_missing=%lu",
                    book->profile, actor, gear.left, gear.right, gear.belt, gear.mask, gear.rejected);
            }
            lastRejected = gear.rejected;
        } else {
            // Age/authority is checked for every frame. Keep pool state across a brief pause.
            book->stamp = GetTickCount() - 750;
            auto& pending=bhwire::exchange(*shared,book);
            bhwire::cancelUnfired(pending,*book,pending.seq,pending.kind);
            if (pending.live.pose) {
                pending.live.stop=static_cast<DWORD>(flamelive273::Stop::Authority);
                pending.read=pending.written;
                pending.phase=bhwire::Denied;
            }
        }
    }
    bhwire::link().release();
    static DWORD lastCable=0;
    if (cable && cable!=lastCable && (!lastCable || cable-lastCable>=32)) {
        blaster13n::grapnelCable361(a,b);lastCable=cable;
    }
    if (target && kja_calo_host::grappleImpact361(actor,area,target,generation)) {
        if (auto* state=bhwire::link().acquire(false)) {
            auto* current=bhwire::ledger(*state,pid,false);
            if (current && current->actor==actor && current->area==area && current->epoch==epoch) {
                auto& h=state->hooks[current-state->books];
                if (h.command==hitSerial && h.item==hitItem && h.hit==target && h.generation==generation)
                    h.pull=1;
            }
            bhwire::link().release();
        }
    }
    whip57Frame(usable, actor); // The cord
    g5Frame(actor); // The feats come with Wrist Ordnance
    if (!usable) kja_calo_host::playerLiveFlameStop(!kja_enemy::runtime.in.loading);
    calokit01WristFrame(usable, actor, area, epoch,gear.flameItem);
}
}

// Both hosted products use the exact live equipped-slot/feat reader.
bool boba162Equipped(uint32_t actor,uint32_t area) {
    bhgear02_host::Worn gear{};
    return bhgear02_host::enabled && !bhgear02_host::fault && bhgear02_host::sample(actor,area,gear) &&
        gear.belt==1 && kja_mandjet50::allowsInArea(actor,area);
}
