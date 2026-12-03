#pragma once
// Engine-only: include after kja_modrt_engine::decide. GPL-2.0-only.
#include "protocol/kja_ready13r_wire_v002.h"
#include "jkaready13r_policy_v002.h"
namespace kja_ready13r_engine {
static kja_ready13r_wire::Mapping wire;
static kja_ready13r_wire::Request request{};
static kja_modrt_engine::Decision decision;
static uint64_t ticket=0,loaded=0;
static bool used=false;
static void status(uint32_t state,uint64_t ready=0){
    if(!wire.data)return;
    kja_ready13r_wire::Status s{};s.ticket=request.ticket;s.state=state;s.ready_at=ready;
    Q_strncpyz(s.module,request.module,sizeof(s.module));kja_mod::put(wire.data->status,s);
}
static bool enabled(){return Cvar_Get("kja_engine13s","1",0)->integer!=0&&Cvar_Get("kja_jkaready13r","1",0)->integer!=0;}
static void poll(){
    if(!enabled()){ticket=loaded=0;used=false;wire.close();return;}
    if(!wire.open(false))return;
    kja_ready13r_wire::Request next{};
    if(!kja_mod::read(wire.data->request,next)||!kja_ready13r_wire::fresh(next)
        ||!kja_mod_name_valid(next.module)||next.stage<kja_ready13r::announced||next.stage>kja_ready13r::loading){
        ticket=loaded=0;used=false;return;}
    request=next;
    if(ticket!=request.ticket){
        // No invented player pose or object snapshot is sent to the GAME lane.
        // decide() uses only the map-preflight subset: enabled, launch row,
        // image/path BSP + objects2 SHA and global coordinate frame checks.
        static kja_mod_request preflight{};preflight={};
        Q_strncpyz(preflight.module,request.module,sizeof(preflight.module));
        decision=kja_modrt_engine::decide(preflight);
        ticket=request.ticket;loaded=0;used=false;
        status(decision.state==KJA_MOD_QUEUED?kja_ready13r::verified:kja_ready13r::refused);
        Com_Printf("JKAREADY13R verify module=%s ticket=%llu state=%u reason=%s\n",request.module,
            static_cast<unsigned long long>(ticket),decision.state,decision.reason);
    }
    if(decision.state!=KJA_MOD_QUEUED||decision.legacy||used||request.stage!=kja_ready13r::loading)return;
    char marker[32]{};Cvar_VariableStringBuffer("kja_ready13r_loaded",marker,sizeof(marker));
    char current[64]{};Cvar_VariableStringBuffer("mapname",current,sizeof(current));
    if(strtoull(marker,nullptr,10)==ticket&&!Q_stricmp(current,decision.map)){
        if(!loaded){loaded=ticket;const auto now=kja_mod::now();status(kja_ready13r::resident,now);
            Com_Printf("JKAREADY13R preload module=%s started_at=%llu ready_at=%llu hold_ms=0 phase=map_resident pairing=pending\n",
                request.module,static_cast<unsigned long long>(request.started_at),static_cast<unsigned long long>(now));}
        return;
    }
    // A coherent full MODRT request already under way takes priority. Never
    // queue a second devmap behind it, including when K2 finishes very quickly.
    static kja_mod::Mapping normal;static kja_mod_request r{};
    if(normal.open(false)&&kja_mod::read(normal.data->request,r)&&kja_mod::fresh(r.qpc)
        &&r.qpc>=request.started_at&&r.epoch&&r.epoch!=request.prior_epoch&&(r.flags&7)==7&&!strcmp(r.module,request.module)){
        used=true;status(kja_ready13r::consumed);return;}
    // Queue once. The marker executes AFTER devmap; equal map names alone are
    // never proof of a fresh save-load world.
    static uint64_t queued=0;if(queued==ticket)return;queued=ticket;
    char cmd[256];Com_sprintf(cmd,sizeof(cmd),"set kja_ready13r_loaded 0\ndevmap %s\nset kja_startup 1\nset kja_ready13r_loaded %llu\n",
        decision.map,static_cast<unsigned long long>(ticket));
    Cbuf_AddText(cmd);status(kja_ready13r::queued);
    Com_Printf("JKAREADY13R load module=%s ticket=%llu phase=parallel_map_load cache=engine_managed command=devmap\n",
        request.module,static_cast<unsigned long long>(ticket));
}
static bool consume(const kja_mod_request& r,const kja_modrt_engine::Decision& d,const char* current){
    // Re-run normal decide() before this call. Reuse only THIS preparation's
    // completed fresh map, with identical full content and frame evidence.
    if(r.epoch!=uint32_t(request.prior_epoch+1?request.prior_epoch+1:1)||!enabled()||used||!ticket||loaded!=ticket||!kja_ready13r_wire::fresh(request)
        ||d.state!=KJA_MOD_QUEUED||d.legacy||strcmp(r.module,request.module)||Q_stricmp(current,d.map)
        ||strcmp(d.map,decision.map)||memcmp(d.bsp,decision.bsp,32)||memcmp(d.objects2,decision.objects2,32)
        ||strcmp(d.frame_text,decision.frame_text))return false;
    used=true;status(kja_ready13r::consumed);
    Com_Printf("JKAREADY13R reuse module=%s epoch=%u ticket=%llu pairing=normal_MODRT01\n",r.module,r.epoch,
        static_cast<unsigned long long>(ticket));return true;
}
}
