//  GPL-2.0-only. Explicit two-peer opt-in; no changes with the cvar at zero.
static bool party02Holding=false;
static kja_handoff::Request party02Request{};
static void Party02Read(){
    party02Holding=false;
    const auto& r=kja_handoff_ja::request;
    if(!kja_handoff_ja::shared||!g_entities[0].client
        ||!kja_party02::request_valid(r,input,gi.cvar("kja_party_continuous","0",0)->integer!=0,
                                     kja::now(),kja::frequency()))return;
    party02Request=r;party02Holding=true;
    // Keep JA ownership and valid pose publication. Hold only simulation until
    // the host has received a paired new-actor pose; no native movement window.
    live=true;follow=false;frozen=true;
    FollowPlayer(&g_entities[0]);
}
static void Party02Publish(const kja_ja_block& view){
    if(!party02Holding||!kja_handoff_ja::shared)return;
    // EquipmentStatus is produced after EquipmentApply; revision ties this view
    // to the new leader's complete item/power identity channel.
    kja_loadout load{};kja_get_loadout(&input,&load);
    kja_equipment_status equipment{};memcpy(&equipment,view.reserved,sizeof(equipment));
    if(!kja_valid_loadout(&load)||load.player_id!=party02Request.actor
        ||equipment.tag!=KJA_EQUIP_TAG||!equipment.valid||equipment.revision!=load.revision)return;
    kja_handoff::Status s{};s.frame=view.frame;s.qpc=view.qpc;
    s.epoch=party02Request.epoch;s.token=party02Request.token;
    s.actor=load.player_id;s.area=party02Request.area;s.host_frame=input.frame;
    s.feet=view.feet_k2;s.yaw=view.body_yaw_k2;
    s.flags=kja_handoff::ready|kja_party02::ack_flag;
    if(kja_handoff_ja::exact_clear(&g_entities[0]))s.flags|=kja_handoff::clear;
    kja_handoff_ja::wire_write(kja_handoff_ja::shared->ja,s);
}
