// DROIDGEAR53. Private to the NPCMODES01 combat translation unit.
namespace kja_nmja {
constexpr unsigned DroidGearTag53=0x44475335u;
bool droidGearSeat53(int i) {
    return i>=0 && !input.actors[i].token && input.actors[i].spell==DroidGearTag53;
}

bool droidGearIntent53(const Slot& s,const gentity_t* e) {
    return e->enemy && s.gear_enemy==e->enemy->s.number && s.gear_aim_at==level.time && s.gear_aligned;
}

Config droidGearConfig53(Config cfg) {
    // Long-range sentry fire can be read inside the normal live engagement band.
    cfg.sniper_min_cm=std::min(cfg.sniper_min_cm,1050u);
    cfg.power_levels=std::max(cfg.power_levels,3u);
    return cfg;
}

void droidGearCancel53(Slot& s) {
    s.mode.pending=s.mode.armed=false;
    s.mode.ack_at=0;
    s.gear_rapid_at=s.gear_rapid_until=0;
}

void droidGearShot53(Slot& s,const gentity_t* e,const Config& cfg) {
    const bool rapid=s.mode.mode==Rapid;
    if (s.mode.shot(cfg,uint64_t(level.time))<0) return;
    if (!rapid || !droidGearIntent53(s,e) || s.gear_rapid_until>level.time) {
        s.gear_rapid_at=s.gear_rapid_until=0;
        return;
    }
    s.gear_rapid_at=int(s.mode.next);
    s.gear_rapid_until=s.gear_rapid_at+500;
}
}

unsigned KJA_DroidGear53SniperMinCm(gentity_t* e) {
    using namespace kja_nmja;
    return droidGearSeat53(index(e))?droidGearConfig53(input.cfg).sniper_min_cm:1600u;
}

DroidGearFire53 KJA_DroidGear53Plan(gentity_t* e) {
    using namespace kja_nmja;
    const int i=index(e);
    if (!droidGearSeat53(i) || input.frozen || !e->enemy) return {};
    const auto& s=slots[i];
    unsigned target=KJA_ITEM_NONE,generation=0;
    if (s.gear_enemy!=e->enemy->s.number || !KJA_CompIdentity(e->enemy,target,generation) ||
        target!=s.gear_target || generation!=s.gear_target_generation) return {};
    return {s.mode.pending,s.gear_rapid_until>level.time?s.gear_rapid_at:0};
}

void KJA_DroidGear53Aim(gentity_t* e,bool aligned,bool ready) {
    using namespace kja_nmja;
    const int i=index(e);
    if (!droidGearSeat53(i)) return;
    auto& s=slots[i];
    const int enemy=e->enemy?e->enemy->s.number:-1;
    unsigned target=KJA_ITEM_NONE,generation=0;
    if (!e->enemy || !KJA_CompIdentity(e->enemy,target,generation)) aligned=false;
    if (s.gear_enemy!=enemy || s.gear_target!=target || s.gear_target_generation!=generation || !aligned)
        droidGearCancel53(s);
    s.gear_enemy=enemy;
    s.gear_target=target;
    s.gear_target_generation=generation;
    s.gear_aim_at=level.time;
    s.gear_aligned=aligned;
    s.gear_ready=ready;
}

