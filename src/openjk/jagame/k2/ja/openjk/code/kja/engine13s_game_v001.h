#pragma once
#include "protocol/engine13s_wire_v001.h"
// Called AFTER view, pose, handoff and NPC pose publication. Existing module
// pairing, BSP hash, object and spawn validation produce g; none is replaced.
static void KJA_Engine13SView(const kja_ja_block& view){
    static kja_engine13s_wire::Mapping wire;static kja_mod::Mapping modules;
    static kja_mod_request r{};kja_mod_status g{};kja_engine13s_wire::Hold h{};
    if(!wire.open(false)||!kja_mod::read(wire.data->hold,h)||!h.active||!h.ticket
        ||!kja_engine13s_wire::fresh(h.qpc)||!modules.open(false)
        ||!kja_mod::read(modules.data->request,r)||!kja_mod::fresh(r.qpc)
        ||!kja_mod::read(modules.data->game,g)||!kja_mod::fresh(g.qpc)
        ||!r.epoch||!kja_mod_identity(r,g)||!memchr(h.module,0,sizeof(h.module))
        ||strcmp(h.module,r.module)||strcmp(g.map,view.map_name)
        ||!(view.flags&KJA_JA_RUNNING)||(view.flags&KJA_JA_DEAD)
        ||!(view.fov_x_deg>0.f&&view.fov_x_deg<180.f&&view.fov_y_deg>0.f&&view.fov_y_deg<180.f))return;
    kja_engine13s_wire::Proof p{};p.ticket=h.ticket;p.qpc=view.qpc;p.epoch=r.epoch;
    p.host_frame=input.frame;p.view_frame=view.frame;
    p.flags=kja_engine13s_wire::resident|kja_engine13s_wire::paired|kja_engine13s_wire::view_ready;
    if((view.flags&KJA_JA_INPUT_LIVE)&&input.player_owner==KJA_OWNER_JA&&!kja_script_blocked(&input))
        p.flags|=kja_engine13s_wire::input_live;
    Q_strncpyz(p.module,r.module,sizeof(p.module));Q_strncpyz(p.map,g.map,sizeof(p.map));
    kja_mod::put(wire.data->proof,p);
}
