// Included inside hk147game with the current live NPC lease.

void tacticEvent(const Slot& s,const Glue& z,const char* name,float range,unsigned cue) {
    gi.Printf("HKTACTIC181 %s sim=%d host=%u area=%08x id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u range_m=%.2f retreat_from_m=%.2f closing_mps=%.2f\n",
        name,level.time,k2.host_epoch,k2.area_id,s.id,s.generation,s.epoch,cue,z.hkTargetId,z.hkTargetGen,
        range,z.hkRetreatStart,z.hkTactics.motion.closing);
}

#include "hkfists181_peer_v001.inl"

void flameSweep(Slot& s,gentity_t* e,Glue& z,float range) {
    if (z.hkSweepPart>=3 || level.time<z.hkSweepAt) return;
    constexpr float offsets[]={-12.f,0.f,12.f};
    vec3_t from,angles{},direction;
    CalcEntitySpot(e,SPOT_WEAPON,from);
    angles[YAW]=z.hkSweepYaw+offsets[z.hkSweepPart];
    AngleVectors(angles,direction,nullptr,nullptr);
    G_PlayEffect("kja/forcevfx05/retail_flame_jet",from,direction);
    if (!z.hkSweepPart) tacticEvent(s,z,"flame_sweep",range,s.calo.kitTell);
    ++z.hkSweepPart;
    z.hkSweepAt=level.time+65;
}
