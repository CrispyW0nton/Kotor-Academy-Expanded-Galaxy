// GPL-2.0-only. DUELCAM13O v001 (Claude 2026-11-15): read-only duel query for the third-person camera.
// Included at the end of duelfx02_ja_v002.inl (unit kja_combat_impl_CB01_v001.cpp), outside the duelfx02_ja namespace.
// Reads the existing lock state only (motion_side: motion_live && pending && lock_event == request.event); writes nothing.
// Caller: kja_duelcam_DUELCAM13O_v001.h (unit kja_game.cpp), once per rendered third-person frame.
bool KJA_DuelCam13oPair(int* opponent){
 using namespace duelfx02_ja;
 if(opponent)*opponent=-1;
 gentity_t* self=&g_entities[0];
 if(!self->inuse||!self->client||!motion_side(self))return false;
 const gentity_t* other=motion[0].ent==self?motion[1].ent:motion[0].ent;
 if(!other||other==self||!other->inuse||!other->client)return false;
 if(opponent)*opponent=other->s.number;
 return true;
}
