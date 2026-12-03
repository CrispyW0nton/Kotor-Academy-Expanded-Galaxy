// Original MDJET13S1. Included after HOLSTER13S1 v005; same Registry/IO, factory guard and ownership hook.
#include "mdjet13s1_wire_v002.h"
#include "mdjet13s1_sockets_v004.h"
namespace mdjet13s1 {
namespace hc=kja_holster01;namespace hn=kja_holster01_native;namespace mw=mdjet13s1_wire;
bool burst=false,meshes=false,assets=false;int feat_id=-1;
mw::Channel channel;mw::Request request;uint64_t queued=0,issued=0,fx_at=0;uint32_t serial=0,audio_serial=0;
constexpr unsigned Capacity=KJA_CB_ENTITIES+1;
struct Actor {
    hn::IO io;hc::Registry<hn::IO> registry;
    uint32_t id=0,area=0;uintptr_t body=0;kja_fpv01::Root identity{};
    hc::TRS trs{};bool seen=false;uint32_t refused=0;
    Actor():registry(io){}
    void forget(){registry.forget_all();id=area=0;body=0;identity={};refused=0;}
};
Actor actors[Capacity];
uintptr_t body_now(uint32_t id){auto c=kja_enemy_native::creature(id);return c?kja_enemy_native::gob_of(kja_enemy_native::client_creature(c)):0;}
bool current(Actor& a){if(!a.body||body_now(a.id)!=a.body)return false;auto r=hn::root(a.body);return r.part&&r.same(a.identity);}
void release(Actor& a){a.registry.release_all(current(a)?a.body:0);}
bool owned(uintptr_t g){for(auto& a:actors)if(a.registry.owned(g)&&a.io.ours(g))return true;return false;}
void cut(uint32_t id){for(auto& a:actors)if(a.id==id){release(a);a.forget();}}
void configure(const wchar_t* ini){
    burst=GetPrivateProfileIntW(L"kja",L"md13s1_jetpack_burst",0,ini)!=0;
    meshes=GetPrivateProfileIntW(L"kja",L"md13s1_jetpack_mesh",0,ini)!=0;
    assets=GetPrivateProfileIntW(L"kja",L"md13s1_jetpack_assets_qualified",0,ini)!=0;
    feat_id=int(GetPrivateProfileIntW(L"kja",L"md13s1_jetpack_feat",-1,ini));
    request.session=(GetCurrentProcessId()^uint32_t(GetTickCount64()))|1u;
    log("MDJET13S1 config burst=%d mesh=%d assets=%d feat=%d attach_owner=HOLSTER13S1_v005 default=off",int(burst),int(meshes),int(assets),feat_id);
}
bool feat(uint32_t id){
    if(feat_id<0||feat_id>65534||GetCurrentThreadId()!=game_thread)return false;
    uint16_t wanted=uint16_t(feat_id),out=0;
    return kja_enemy_native::feats(id,&wanted,1,&out,1)==1&&out==wanted;
}
const mdjet13s1_fit::Row* fit(const char* body){for(const auto& r:mdjet13s1_fit::rows)if(hc::ieq(r.body,body)&&r.cpu_ok)return &r;return nullptr;}
bool command(const std::string& text){
    auto p=kja_devcon::parse(text);if(!p.error.empty()||p.words.empty()||kja_devcon::lower(p.words[0])!="mdjet")return false;
    if(p.words.size()==2&&kja_devcon::lower(p.words[1])=="burst"){
        if(serial&&GetTickCount64()>=issued&&GetTickCount64()-issued<mdjet13s1_core::CooldownMs+mdjet13s1_core::LandMs){devcon_print("MDJET13S1 refused: burst cooldown");return true;}
        if(!burst||!meshes||!assets||feat_id<0||!holster13s1::enabled)devcon_print("MDJET13S1 refused: switches, qualified mesh and a provisioned K2 jetpack feat are required");
        else {queued=GetTickCount64();devcon_print("MDJET13S1 queued for up to 5 s; close console on walkable ground (no key is claimed)");}
    }else devcon_print("MDJET13S1: mdjet burst; 0.65 m anchored rise/hover/descent, 2 s cutoff; feat and safe ground required");
    return true;
}
bool paint(uint32_t id,uint32_t area){
    if(!id||id==KJA_ITEM_NONE||!feat(id))return false;
    const auto creature=kja_enemy_native::creature(id);
    const auto& rt=kja_enemy::runtime;
    const char* areaModule=rt.area==area && rt.module[0] ? rt.module :
        module_rt.area==area ? module_rt.module : "";
    if (!kja_mandjet50::allows(areaModule,polled_equipment.player_id,id,creature)) return false;
    const auto* arena=testmap02::own(id,area,creature,false);
    if(arena&&testmap02::flyer(arena->role))return false;
    Actor* a=nullptr;for(auto& x:actors)if(x.id==id)a=&x;
    if(!a)for(auto& x:actors)if(!x.id){a=&x;break;}
    if(!a)return false;a->seen=true;
    auto body=body_now(id);if(!body||!hn::body_ok(body))return false;
    auto root=hn::root(body);if(!root.part)return false;
    if(a->body&&(a->body!=body||a->area!=area||!root.same(a->identity))){release(*a);a->forget();a->seen=true;}
    a->id=id;a->area=area;a->body=body;a->identity=root;
    char model[33]{};if(!hn::model_name(body,model))return false;auto row=fit(model);
    if(!row){release(*a);if(a->refused!=1)log("MDJET13S1 actor=%08x body=%s attach=refused reason=no_qualified_socket",id,model);a->refused=1;return false;}
    a->registry.validate(body);hc::Socket socket{};socket.ok=true;socket.hook=row->hook;socket.trs=row->trs;
    // A refusal is latched for this exact body identity; never allocate every frame.
    if(a->refused==2)return false;
    auto result=a->registry.ensure(0,id,body,hc::Stow::back,"mdj13s1_pack",socket,1);
    if(result!=hc::Result::ok&&result!=hc::Result::kept){a->refused=2;log("MDJET13S1 actor=%08x attach=refused reason=%s",id,hc::result_name(result));return false;}
    a->trs=socket.trs;
    if(result==hc::Result::ok)log("MDJET13S1 actor=%08x body=%s attach=jetpack node=%s",id,model,row->hook);
    return true;
}
void before_skin(uintptr_t gob){
    if(!gob||GetCurrentThreadId()!=game_thread||hn::context.faulted)return;
    auto s=kja_script::read();if(s.loading||s.no_world||s.fault)return;
    for(auto& a:actors)if(a.registry.owned(gob)&&current(a)&&a.registry.mine(a.body,gob)){
        a.io.place(gob,a.trs);auto r=hn::root(gob);if(!r.part)return;
        const bool fp=a.id==polled_equipment.player_id&&(fpv01_render||fpv08_fp_on());
        __try{*reinterpret_cast<uint8_t*>(r.part+0x2c)=fp?0:1;}__except(EXCEPTION_EXECUTE_HANDLER){}return;
    }
}
bool nozzle(Actor& a,const char* name,kja_vec3& p){
    if(!current(a)||!a.registry.mine(a.body,a.registry.rec[0].child))return false;
    auto root=hn::root(a.registry.rec[0].child);uintptr_t part=0;float pos[3]{};
    __try{if(!root.part||!hn::part_named_raw(root.part,name,0,part)||!hn::world_pos(part,pos))return false;}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
    p={pos[0],pos[1],pos[2]};return kja_vert::finite(p);
}
void feedback(uint64_t now,bool allowed){
    if(!allowed||!channel.data||now<fx_at)return;mw::Status s{};
    if(!mw::read(channel.data->ja,s)||!mw::fresh(s.qpc,kja::now(),kja::frequency())||!s.thrust||s.session!=request.session||
       s.actor!=request.actor||s.area!=request.area||s.epoch!=request.epoch||s.serial!=request.serial||now<issued||now-issued>=mdjet13s1_core::TimeoutMs)return;
    fx_at=now+100;
    if(audio_serial!=s.serial){audio_serial=s.serial;kja_vec3 at{request.anchor.x,request.anchor.y,request.anchor.z};
        __try{kja_vfx_native::sound("pl_flameburst",at,15);}__except(EXCEPTION_EXECUTE_HANDLER){}}
    for(auto& a:actors)if(a.id==s.actor)for(const char* node:{"nozzle_l","nozzle_r"}){
        kja_vec3 pos{};if(!nozzle(a,node,pos))continue;
        // Stock K2 models, native timed-visual branch (no target/path/damage). 120 ms lifetime bounds the tail after cancellation.
        __try{kja_vfx_native::make("fx_flame01",pos,{0,0,-1},1,120);kja_vfx_native::make("plc_smoke",pos,{0,0,-1},1,120);}
        __except(EXCEPTION_EXECUTE_HANDLER){return;}
    }
}
void frame(const kja_ja_block* j,bool loading,bool no_world){
    if(GetCurrentThreadId()!=game_thread)return;const auto scene=kja_script::read();const auto now=GetTickCount64();
    if(loading||no_world||scene.loading||scene.no_world||scene.fault){for(auto& a:actors)a.forget();queued=0;request.serial=0;request.enabled=0;
        if(++request.session==0)++request.session;if(channel.data){request.qpc=kja::now();mw::write(channel.data->k2,request);}return;}
    const bool ready=meshes&&assets&&feat_id>=0&&holster13s1::enabled&&native_enabled&&hn::guard();
    const auto& cb=combat_stream.state;const auto area=cb.area_id;
    for(auto& a:actors)a.seen=false;bool player_pack=false;
    if(ready){player_pack=paint(polled_equipment.player_id,area);
        for(unsigned i=0;i<std::min(unsigned(cb.entity_count),unsigned(KJA_CB_ENTITIES));++i){auto id=cb.entities[i].object_id;
            if(id!=polled_equipment.player_id){kja_enemy_native::Facts facts{};if(kja_enemy_native::facts(id,facts,false)&&facts.area==area)paint(id,area);}}
    }
    for(auto& a:actors)if(a.id&&!a.seen){release(a);a.forget();}
    const bool active=ready&&player_pack&&burst&&control.active&&control.combat_mode==KJA_COMBAT_ACTION&&output.player_owner==KJA_OWNER_JA&&
        !host.paused&&!host.gui&&!kja_script_blocked(&output)&&!scene.pause&&vertical.enabled&&vertical.actor.valid&&vertical.actor.alive&&
        vertical.actor.id==polled_equipment.player_id&&vertical.actor.area==area&&kja_vert::valid(vertical.rules)&&vertical.rules.safe_landing_only==1&&
        std::min(vertical.rules.global_cap,vertical.rules.module_cap)>0&&j&&kja::valid_pose(*j)&&mw::fresh(j->qpc,kja::now(),kja::frequency())&&
        !(j->flags&(KJA_JA_DEAD|KJA_JA_FOLLOWING));
    if(!burst&&!channel.data)return;if(!channel.open(true))return;
    request.enabled=active;request.feat=active&&feat(polled_equipment.player_id);request.landing=0;
    kja_vert_native::Query q{game_thread,polled_equipment.player_id,area};kja_vert::Surface ground{};
    if(queued&&now>=queued&&now-queued>5000){queued=0;log("MDJET13S1 refused reason=queued_timeout");}
    if(queued&&active&&request.feat&&(j->flags&KJA_JA_ON_GROUND)&&now>=issued&&(!serial||now-issued>=mdjet13s1_core::CooldownMs+mdjet13s1_core::LandMs)&&
        kja_vert::exact(q,j->feet_k2,vertical.rules,ground)&&std::fabs(j->feet_k2.z-ground.point.z)<=vertical.rules.ground_tolerance){
        request.actor=polled_equipment.player_id;request.area=area;request.epoch=vertical.epoch;
        if(++serial==0)++serial;request.serial=serial;request.anchor={ground.point.x,ground.point.y,ground.point.z};issued=now;request.issued_ms=uint32_t(now);queued=0;fx_at=0;
        log("MDJET13S1 actor=%08x burst=%u request=grounded epoch=%u",request.actor,serial,request.epoch);
    }
    if(active&&request.actor==polled_equipment.player_id&&request.area==area&&request.epoch==vertical.epoch){
        kja_vec3 a{request.anchor.x,request.anchor.y,request.anchor.z};
        request.landing=kja_vert::exact(q,a,vertical.rules,ground)&&std::fabs(ground.point.z-a.z)<=.02f;
    }
    request.enabled=active&&request.serial&&now>=issued&&now-issued<mdjet13s1_core::TimeoutMs;
    request.qpc=kja::now();mw::write(channel.data->k2,request);feedback(now,request.enabled&&request.feat&&request.landing);
}
} // namespace mdjet13s1
