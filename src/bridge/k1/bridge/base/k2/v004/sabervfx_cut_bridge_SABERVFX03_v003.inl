// SABERVFX03 cut caps v003 (SABERBODY13M second pass, Nov 14 2026). Included after SABERVFX01 in the sole compiled x86 root.
// No new detour. v003 = v002 (below) + three review fixes, each behind the v002 switches or a new default-on switch:
//  * Includes saberspray_bridge_SABERBODY13M_v002.inl (truthful hook word, first-person smoke guard; review M1/S2).
//  * Thrown-saber cuts (review S1): DISM13M's CB01 v002 after_throw_kill presents a synthetic K2_throw cut that has NO cut_gate
//    receipt, so colour() refused it (cut_skip reason=colour, no cap). colour() now recognises exactly that cut and nothing else
//    (no receipt at all; attacker = player; the DISM13M throw sequence space; dismember kind; this host epoch; created within 0.25 s;
//    the player's primary weapon is a saber class) and takes the primary blade's colour (K2 throws the primary blade only).
//    Switch sabervfx_cut_throw_colour (default 1). A receipt that exists but does not match is still refused, exactly as v002.
//  * Read robustness (review S3): a cached bone index whose name no longer matches falls back to the name search (v002 failed the
//    read and so retired the side). A draw/skin-time read failure retires a side only when its identity is gone (the piece's Gob,
//    model or root changed, or the asset bounds fail) or after 30 consecutive failed reads; otherwise the frame is skipped (the last
//    frame is not drawn because it is no longer fresh), as v001 did.
// v002 vs v001 (sabervfx_cut_bridge_SABERVFX03_v001.inl):
// v002 vs v001 (sabervfx_cut_bridge_SABERVFX03_v001.inl):
//  * CAPCOVER: the geometry table is regenerated for every shipped profile (sabervfx_cut_geometry_SABERVFX03_v002.h, 120 role
//    assets = 60/60 profiles at 13l); the name + MDL sha + MDX sha gate is unchanged. A cut that cannot be drawn now logs
//    `SABERVFX03 cut_skip reason=no_geometry|identity|read|colour` (on change) instead of returning silently.
//  * CAPFACE: the authored cap triangles are drawn on BOTH stump and piece: charred crust (alpha) + additive embers flickering with
//    value noise (1 +- 0.5 at 2 Hz, JKA caps_glow `rgbGen wave noise 1 0.5 0 2`), a white-hot onset (default 0.25 s), polygon offset.
//    Procedural textures (own art), uploaded inside kja_sabervfx05_gl::render's scoped/restored GL state; untextured fallback.
//  * Life: up to sabervfx_cut_life_s (default 30 s = DISM04 piece lifetime) with a 16-cut pool (v001: 4 s, 8 cuts); each side
//    expires on its own (DISM04 destroys the piece at its lifetime; the stump stays with the corpse).
//  * The live Gob scale (+0x1e0) is applied exactly as MESHCOLL01 composes it (v001 ignored it).
//  * The v001 rim (2.5 s) and smoke column (4 s) are kept unchanged under their switches.
//  * The SABERBODY13M SPRAY (saberspray13m) is drawn here too, independent of the cut switches.
// DISM53: color-pass samples use the latched Gob transform and final DISM04 Part locals.
// Only the current submitted pose can feed the overlay. DISM04 owns cut and piece retirement.
#include "sabervfx_cut_policy_SABERVFX03_v002.h"
#include "sabervfx_cut_geometry_SABERVFX03_v002.h"
#include "ragdism10_generated_geometry_v001.h"
#include "saberspray_bridge_SABERBODY13M_v002.inl"
namespace sabervfx03b {
using namespace kja_sabervfx03b2;
Pool pool{};
// SABERVFX4: requested defaults ON; successful-cut/hash/identity gates retained.
sabervfx01::Setting cut_glow{true,1},cut_smoke{true,1},cut_face{true,1};
float cut_life=life_default_s,onset_s=onset_default_s;
bool sampling_fault=false,cut_cooling=true;
int face_route=-1;char skip_last[96]{};
bool throw_colour_on=true;constexpr unsigned miss_limit=30;
Key key(const kja_dism4::Entry& e){return {e.born,e.id.target,e.id.generation,e.id.area,e.id.session};}
const char* role(const Binding& b){return b.piece?"piece":"stump";}
const char* follow_mode(const Binding& b){return b.piece?"detached_pose":"corpse_pose";}
void log_side(const char* event,const Slot& s,unsigned side,const char* reason){
    const auto& b=s.binding[side];
    log("DISM53 %s victim=%08x gen=%u entry=%u side=%s attach_target=%08x follow_mode=%s visible_frames=%u reason=%s",
        event,s.event.key.source,s.event.key.generation,s.event.key.entry,role(b),b.object,follow_mode(b),
        s.visible_frames[side],reason);
}
void retire_side(Slot& s,unsigned side,const char* reason){
    if(!s.side_alive[side])return;
    log_side("retire",s,side,reason);s.side_alive[side]=false;
    if(!s.side_alive[0]&&!s.side_alive[1])s=Slot{};
}
void finish(Slot& s,const char* reason){
    retire_side(s,0,reason);retire_side(s,1,reason);
}
void clear_transient(){saberspray13m::clear();}
void clear(const char* reason){for(auto& s:pool.slots)finish(s,reason);clear_transient();}
void hold(){clear("world_hold");}
bool caps_on(){return (cut_glow.on&&cut_glow.gain>0)||(cut_smoke.on&&cut_smoke.gain>0)||(cut_face.on&&cut_face.gain>0);}
bool active(){return caps_on()&&sabervfx01::enabled&&!sampling_fault&&!kja_dism4_native::faulted&&
    !kja_dism4_native::runtime.backend.fault&&!kja_dism4_native::runtime.backend.pose_probe_bad&&
    !kja_dism4_native::lifecycle.holding&&!kja_dism4_native::lifecycle.torn;}
void skip(const char* why,const char* asset,uint32_t entry){
    char now[96]{};_snprintf_s(now,sizeof now,_TRUNCATE,"%s|%s",why,asset?asset:"-");
    if(!strcmp(now,skip_last))return;memcpy(skip_last,now,sizeof now); // log on change of reason/asset only
    log("SABERVFX03 cut_skip v002 reason=%s asset=%s entry=%u geometry=%u",why,asset?asset:"-",entry,geometry_count);
}
// DISMALL355: cut faces of the generated parts, read once from patches/kja_dismember_caps.txt ("cap <resref> <mdl sha> <mdx sha> points edges faces").
struct Caps355 {
    std::vector<std::string*> text;std::vector<Point*> points;std::vector<Edge*> edges;std::vector<Face*> faces;std::vector<Asset> assets;std::map<std::string,size_t> by;
    const char* keep(const std::string& s){text.push_back(new std::string(s));return text.back()->c_str();}
    void load(const std::wstring& path){
        std::ifstream in(path.c_str());if(!in)return;in.imbue(std::locale::classic());std::string tag;std::map<std::string,const char*> bones;
        while(in>>tag&&tag=="cap"){
            std::string name,mdl,mdx;unsigned np=0,ne=0,nf=0;
            if(!(in>>name>>mdl>>mdx>>np>>ne>>nf)||np<3||np>point_limit||!ne||ne>edge_limit||!nf||nf>face_limit||mdl.size()!=64||mdx.size()!=64||assets.size()>=8192)return;
            auto* p=new Point[np];auto* e=new Edge[ne];auto* f=new Face[nf];bool ok=true;
            for(unsigned i=0;ok&&i<np;++i){ok=bool(in>>p[i].count)&&p[i].count>=1&&p[i].count<=4;
                for(unsigned k=0;ok&&k<p[i].count;++k){std::string bone;auto& x=p[i].influence[k];
                    ok=bool(in>>bone>>x.weight>>x.local.x>>x.local.y>>x.local.z)&&bone.size()<=64&&std::isfinite(x.weight)&&x.weight>0&&x.weight<=1.001f&&finite(x.local);
                    if(ok){auto& b=bones[bone];if(!b)b=keep(bone);x.bone=b;}}}
            for(unsigned i=0;ok&&i<ne;++i)ok=bool(in>>e[i].a>>e[i].b)&&e[i].a<np&&e[i].b<np;
            for(unsigned i=0;ok&&i<nf;++i)ok=bool(in>>f[i].a>>f[i].b>>f[i].c)&&f[i].a<np&&f[i].b<np&&f[i].c<np;
            if(!ok){delete[] p;delete[] e;delete[] f;return;}
            points.push_back(p);edges.push_back(e);faces.push_back(f);by[name]=assets.size();
            assets.push_back({keep(name),keep(mdl),keep(mdx),p,np,e,ne,f,nf});
        }
    }
};
Caps355 caps355;
const Asset* geometry_of(const kja_dism4::Asset& a){
    {const auto it=caps355.by.find(a.name);if(it!=caps355.by.end()&&a.mdl_sha==caps355.assets[it->second].mdl_sha&&a.mdx_sha==caps355.assets[it->second].mdx_sha)return &caps355.assets[it->second];}
    for(const auto& candidate:kja_sabervfx03b2::geometry)
        if(a.name==candidate.name&&a.mdl_sha==candidate.mdl_sha&&a.mdx_sha==candidate.mdx_sha)return &candidate;
    for(const auto& candidate:kja_sabervfx03b2::ragdism10_geometry)
        if(a.name==candidate.name&&a.mdl_sha==candidate.mdl_sha&&a.mdx_sha==candidate.mdx_sha)return &candidate;
    return nullptr;
}
bool faces_ready(const kja_dism4::Profile& p){
    const auto* stump=geometry_of(p.subtree?p.patch:p.body);
    const auto* piece=geometry_of(p.part);
    return p.part.name.rfind("kja_d2",0)==0||(stump&&stump->face_count&&piece&&piece->face_count); // DISMALL355: a generated part never waits for its glow
}
struct NodePose {char name[65]{};kja_pose::T pose{};double scale=1;};
struct Tree {NodePose nodes[256]{};unsigned count=0;};
// The live PartTRS chain used by DISM04 attach/resolve_query, with fixed scratch and explicit depth/node bounds. v002: the root
// carries the Gob scale exactly as MESHCOLL01 (root translation * gs, cumulative scale gs * part scales).
bool tree(uintptr_t g,uintptr_t part,int parent,unsigned depth,Tree& out,double gob_scale){
    using kja_dism4_native::at;
    if(!part||depth>=128||out.count>=256||at<uintptr_t>(part,0x40)!=g)return false;
    const auto node=at<uintptr_t>(part,4);if(!node)return false;
    const char* name=reinterpret_cast<const char*(__thiscall*)(uintptr_t)>(0x44b350)(node);
    if(!name)return false;const size_t size=strnlen(name,65);if(!size||size>64)return false;
    const auto local=at<kja_pose::PartTRS>(part,8);if(!kja_pose::unit_trs(local))return false;
    const unsigned index=out.count++;auto& n=out.nodes[index];memcpy(n.name,name,size);n.name[size]=0;
    for(size_t i=0;i<size;++i)if(n.name[i]>='A'&&n.name[i]<='Z')n.name[i]+=32;
    n.pose=kja_pose::from_native(local);n.scale=local.scale;
    if(parent>=0){n.pose.p=n.pose.p*out.nodes[parent].scale;n.pose=kja_pose::mul(out.nodes[parent].pose,n.pose);n.scale*=out.nodes[parent].scale;}
    else{n.pose.p=n.pose.p*gob_scale;n.scale*=gob_scale;}
    if(!std::isfinite(n.scale)||n.scale<=0||n.scale>100)return false;
    const auto children=at<uintptr_t>(part,0x30);const auto count=at<uint32_t>(part,0x34);
    if(count>128||(!children&&count))return false;
    for(unsigned i=0;i<count;++i){const auto child=at<uintptr_t>(children,i*4);
        if(!child||at<uintptr_t>(child,0x3c)!=part||!tree(g,child,int(index),depth+1,out,gob_scale))return false;}
    return true;
}
// Called only inside read_frame's SEH boundary, on the qualified game thread.
// v003: gone=true only when the side can never be read again (identity or static asset bounds); other failures are transient.
bool read_frame_impl(Binding& binding,Frame& result,bool& gone,const kja_vec3& p,const float* q){
    using kja_dism4_native::at;gone=true;
    const auto* a=binding.asset;const auto g=binding.gob;
    if(!a||!g||!binding.object||kja_dism4_native::visual_gob(binding.object)!=g||
       at<uintptr_t>(g,0x84)!=binding.model||at<uintptr_t>(g,0x98)!=binding.root||
       !a->point_count||a->point_count>point_limit||!a->edge_count||a->edge_count>edge_limit||a->face_count>face_limit)return false;
    gone=false;
    const float gs=at<float>(g,0x1e0);if(!std::isfinite(gs)||gs<=0||gs>100)return false; // same bound as MESHCOLL01
    Tree poses{};if(!tree(g,binding.root,-1,0,poses,double(gs)))return false;
    const double norm=double(q[0])*q[0]+double(q[1])*q[1]+double(q[2])*q[2]+double(q[3])*q[3];
    if(!std::isfinite(norm)||norm<.98||norm>1.02||!kja_fpmuzzle::finite(kja_fpmuzzle::vec(p)))return false;
    const auto rotation=kja_pose::quaternion(q[1],q[2],q[3],q[0]);Frame f{};
    for(unsigned i=0;i<a->point_count;++i){const auto& pt=a->points[i];if(!pt.count||pt.count>4)return false;
        kja_pose::V point{};double weight=0;
        for(unsigned j=0;j<pt.count;++j){const auto& inf=pt.influence[j];const NodePose* bone=nullptr;
            if(binding.cached){const unsigned k=binding.node[i][j];if(k<poses.count&&!strcmp(poses.nodes[k].name,inf.bone))bone=&poses.nodes[k];}
            if(!bone)for(unsigned n=0;n<poses.count;++n)if(!strcmp(poses.nodes[n].name,inf.bone)){bone=&poses.nodes[n];binding.node[i][j]=uint8_t(n);break;} // v003: stale cache -> name search
            if(!bone||!std::isfinite(inf.weight)||inf.weight<=0)return false;
            const auto local=kja_pose::V{inf.local.x*bone->scale,inf.local.y*bone->scale,inf.local.z*bone->scale};
            point=point+(kja_pose::rotate(bone->pose,local)+bone->pose.p)*inf.weight;weight+=inf.weight;
        }
        if(std::abs(weight-1)>1e-4)return false;
        point=kja_pose::rotate(rotation,point);f.p[i]={p.x+float(point.x),p.y+float(point.y),p.z+float(point.z)};
        if(!finite(f.p[i]))return false;
    }
    binding.cached=true;f.count=a->point_count;
    for(unsigned i=0;i<a->edge_count;++i){const auto edge=a->edges[i];if(edge.a>=a->point_count||edge.b>=a->point_count)return false;
        f.cap.centre=f.cap.centre+(f.p[edge.a]+f.p[edge.b])*(.5f/a->edge_count);}
    for(unsigned i=0;i<a->face_count;++i){const auto t=a->faces[i];if(t.a>=a->point_count||t.b>=a->point_count||t.c>=a->point_count)return false;}
    V normal{};
    for(unsigned i=0;i<a->edge_count;++i){const auto e=a->edges[i];const V pa=f.p[e.a],pb=f.p[e.b];normal=normal+cross(pa-f.cap.centre,pb-f.cap.centre);
        f.cap.radius=std::max(f.cap.radius,std::max(length(pa-f.cap.centre),length(pb-f.cap.centre)));}
    const float size=length(normal);if(!std::isfinite(size)||size<1e-7f||!finite(f.cap.centre)||
        !std::isfinite(f.cap.radius)||f.cap.radius<=0||f.cap.radius>10)return false;
    f.cap.axis=normal*(1/size);f.frame=::frame;f.qpc=kja::now();f.gob_scale=gs;result=f;return true;
}
bool read_frame(Binding& binding,Frame& result,bool& gone,const kja_vec3& p,const float* q){
    gone=false;__try{return read_frame_impl(binding,result,gone,p,q);}__except(EXCEPTION_EXECUTE_HANDLER){sampling_fault=true;return false;}
}
Binding bind(uint32_t id,const kja_dism4::Asset& a,uint32_t entry){
    const Asset* data=geometry_of(a);if(!id)return {};
    if(!data){skip("no_geometry",a.name.c_str(),entry);return {};}
    const auto g=kja_dism4_native::visual_gob(id);if(!g){skip("identity",a.name.c_str(),entry);return {};}
    Binding b{};b.gob=g;b.model=kja_dism4_native::at<uintptr_t>(g,0x84);b.root=kja_dism4_native::at<uintptr_t>(g,0x98);b.asset=data;b.object=id;return b;
}
// v003 (S1): exactly the DISM13M K2_throw cut (CB01 v002 after_throw_kill: hit_sequence = throw_sequence, even, from 0x40000000,
// wrapping below 0x7ffffff0; cut.sequence = hit_sequence + 1; attacker = the player; kind = dismember; qpc = now at creation).
uint32_t throw_colour(const kja_cut_event& c){
    const auto& st=combat_stream.state;
    if(!throw_colour_on||st.player_id==KJA_ITEM_NONE||c.attacker!=st.player_id||c.target==st.player_id||c.kind!=KJA_CB_DISMEMBER||
       c.host_epoch!=st.host_epoch||c.hit_sequence<0x40000000u||c.hit_sequence>=0x7ffffff0u||(c.hit_sequence&1u)||c.sequence!=c.hit_sequence+1)return 0xffffffffu;
    const auto now=kja_cb::now(),freq=kja_cb::frequency();
    if(!c.qpc||now<c.qpc||!freq||double(now-c.qpc)/double(freq)>.25)return 0xffffffffu;
    const auto& w=polled_equipment.right; // K2 throws the primary blade only (SABERVFX03C hands=primary_only)
    if(!w.object_id||w.object_id==KJA_ITEM_NONE||(w.weapon_class!=KJA_W_SABER&&w.weapon_class!=KJA_W_SHORT&&w.weapon_class!=KJA_W_STAFF))return 0xffffffffu;
    log("SABERVFX03 throw_colour v003 target=%08x hit=%u colour=%u route=K2_throw_primary_blade",c.target,c.hit_sequence,w.color); // per thrown-saber cut
    return w.color;
}
uint32_t colour(uint32_t session,const kja_cut_event& c){
    const auto* r=combat_stream.cut_gate.receipt(session,c);
    if(!r)return throw_colour(c); // v003: only when NO receipt exists; a receipt that does not match stays refused below
    if(!r->lethal||r->target!=c.target||r->generation!=c.target_generation||r->attacker!=c.attacker||r->qpc!=c.qpc)return 0xffffffffu;
    const auto weapon=combat_stream.cut_weapon[c.hit_sequence%KJA_CB_EVENTS];
    if(weapon!=KJA_W_SABER&&weapon!=KJA_W_SHORT&&weapon!=KJA_W_STAFF)return 0xffffffffu;
    return combat_stream.cut_colour[c.hit_sequence%KJA_CB_EVENTS];
}
Slot* find_slot(const kja_dism4::Entry& e){
    const auto k=key(e);
    for(auto& s:pool.slots)if(s.event.qpc&&same(s.event.key,k))return &s;
    return nullptr;
}
void release(const kja_dism4::Entry& e,kja_dism4::Why why){
    if(auto* s=find_slot(e))finish(*s,kja_dism4::why_name(why));
}
void release_piece(const kja_dism4::Entry& e){
    if(auto* s=find_slot(e))for(unsigned side=0;side<s->event.cap_count;++side)
        if(s->side_alive[side]&&s->binding[side].piece&&s->binding[side].object==e.part){
            retire_side(*s,side,"piece_released");return;
        }
}
void success_impl(const kja_dism4::Entry& e){
    if(!active())return;
    const auto& p=*e.profile;
    const auto& stump_asset=p.subtree?p.patch:p.body;
    // Commit object identities now; the first native color submission supplies the first drawable pose.
    Slot s{};s.event.key=key(e);s.event.corpse=e.id.target|0x80000000u;
    s.event.blade_colour=e.blade_colour==0xffffffffu?8u:e.blade_colour;s.event.qpc=kja::now();
    s.seed=e.born*2654435761u^e.id.target;s.mechanical=p.mechanical;
    Binding candidate[2]={bind(e.body,stump_asset,e.born),bind(e.part,p.part,e.born)};
    candidate[1].piece=true;
    for(const auto& b:candidate){
        if(!b.asset)continue;
        const auto side=s.event.cap_count++;s.binding[side]=b;s.side_alive[side]=true;
        log_side("attach",s,side,"committed");
    }
    if(!s.event.cap_count)return;
    auto& destination=pool.slots[pool.insertion()];
    finish(destination,"pool_replaced");destination=s;skip_last[0]=0;
    log("SABERVFX03 event kind=cut_fx v003 glow=%d smoke=%d face=%d entry=%u caps=%u faces=%u/%u life_s=%.1f onset_ms=%u pool=%u/%u",
        int(cut_glow.on&&cut_glow.gain>0),int(cut_smoke.on&&cut_smoke.gain>0),int(cut_face.on&&cut_face.gain>0),
        e.born,s.event.cap_count,s.binding[0].asset->face_count,
        s.event.cap_count>1?s.binding[1].asset->face_count:0u,cut_life,unsigned(onset_s*1000+.5f),pool.size(),cut_limit);
}
void success(const kja_dism4::Entry& e){
    __try{success_impl(e);}__except(EXCEPTION_EXECUTE_HANDLER){sampling_fault=true;clear("sampling_fault");}
}
void skin(uintptr_t gob,const kja_vec3& draw_position,const float* draw_rotation){
    if(GetCurrentThreadId()!=game_thread||!active())return;
    const auto now=kja::now(),freq=kja::frequency();
    for(auto& slot:pool.slots){
        if(!slot.event.qpc||!alive(slot.event.qpc,now,freq,cut_life))continue;
        for(unsigned side=0;side<slot.event.cap_count;++side){
            if(!slot.side_alive[side]||slot.binding[side].gob!=gob)continue;
            auto& sample=slot.drawn[side];bool gone=false;
            if(read_frame(slot.binding[side],sample,gone,draw_position,draw_rotation)){
                slot.event.cap[side]=sample.cap;slot.misses[side]=0;
            }else{
                sample.qpc=0;
                if(sampling_fault){clear("sampling_fault");return;}
                if(gone||++slot.misses[side]>=miss_limit)
                    retire_side(slot,side,gone?"identity":"pose_misses");
            }
        }
    }
}
bool drawable(const Slot& slot,unsigned side,uint64_t now){
    const auto& sample=slot.drawn[side];
    return slot.side_alive[side]&&sample.qpc&&sample.qpc<=now&&sample.frame==::frame;
}
void submitted(Slot& slot,unsigned side){
    auto& total=slot.visible_frames[side];
    const auto& sample=slot.drawn[side];
    if(total&&slot.last_visible_frame[side]==sample.frame)return;
    slot.last_visible_frame[side]=sample.frame;
    if(++total==1||total%120==0)log_side("visible",slot,side,"overlay_submission");
}
sabervfx01::V vec(V p){return {p.x,p.y,p.z};}
void tint(uint32_t colour,float age,float alpha){
    static const float rgb[][3]={{.15f,.45f,1.f},{1.f,.08f,.04f},{1.f,.4f,.05f},{1.f,.9f,.1f},
        {.1f,1.f,.2f},{.15f,.35f,1.f},{.65f,.15f,1.f},{.2f,1.f,1.f},{.85f,.9f,1.f},{.4f,1.f,.65f},{.8f,.45f,.15f}};
    const unsigned c=KJA_COLOR_ENUM(colour);const auto& blade=rgb[c<=KJA_COLOR_LAST?c:0];
    const float warm=clamp01(age/.45f),early=age<.2f?.25f*(1-age/.2f):0;
    const float r=1,g=.95f*(1-warm)+.24f*warm,b=.68f*(1-warm)+.015f*warm;
    glColor4f(r*(1-early)+blade[0]*early,g*(1-early)+blade[1]*early,b*(1-early)+blade[2]*early,alpha);
}
// One layer of a cap's authored triangles. tile < 4 = atlas tile (textured route); per-vertex alpha jitter only when untextured.
void triangles(const Slot& slot,unsigned side,const Plane& basis,unsigned tile,float r,float g,float b,float alpha,bool textured,float age,V bias){
    const auto& f=slot.drawn[side];const auto* a=slot.binding[side].asset;float s0=0,t0=0,s1=1,t1=1;
    if(textured)kja_saberbody13m::tile_rect(tile,s0,t0,s1,t1);
    const uint32_t tick=uint32_t(std::floor(age*2.f));glBegin(GL_TRIANGLES);
    for(unsigned i=0;i<a->face_count;++i){const unsigned idx[3]={a->faces[i].a,a->faces[i].b,a->faces[i].c};
        for(unsigned k=0;k<3;++k){const V pt=f.p[idx[k]];float s,t;tile_uv(basis,f.cap.centre,f.cap.radius,pt,s,t);
            float va=alpha;if(!textured&&tile==3)va*=.35f+.65f*hash01(idx[k]*31u+slot.seed+tick*977u); // ember cells without a texture
            glColor4f(r,g,b,va);glTexCoord2f(s0+(s1-s0)*s,t0+(t1-t0)*t);sabervfx01::vertex(vec(pt+bias));}}
    glEnd();
}
void draw_faces(const kja_fpmuzzle::Camera& camera,bool textured,uint64_t now,uint64_t freq){
    const float gain=std::min(2.f,cut_face.gain);
    glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-1.f,-2.f); // JKA marks/caps use polygonOffset too
    for(auto& slot:pool.slots){if(!slot.event.qpc)continue;const float age=float(double(now-slot.event.qpc)/double(freq));
        const float env=face(age,cut_life);if(env<=0)continue;
        for(unsigned side=0;side<slot.event.cap_count;++side){
            if(!drawable(slot,side,now)||!slot.binding[side].asset->face_count)continue;
            const auto& f=slot.drawn[side];
            const Plane basis=plane(f.cap.axis,slot.seed+side*7u);
            const auto toward=sabervfx01::unit(camera.eye-vec(f.cap.centre));const V bias{float(toward.x*.002),float(toward.y*.002),float(toward.z*.002)};
            auto& first=slot.first_visible[side];
            if(!first)first=now;
            const float heat_age=float(double(now-first)/double(freq));
            // Onset begins at this side's first drawable pose.
            glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
            if(!slot.mechanical){
                if(textured)triangles(slot,side,basis,2,1,1,1,.92f*env*std::min(1.f,gain),true,age,bias);
                else triangles(slot,side,basis,2,.07f,.045f,.03f,.85f*env*std::min(1.f,gain),false,age,bias);
            }
            // 2 embers: flicker 1 +- 0.5 @ 2 Hz for the whole life, hotter and yellower for the first 2.5 s
            const float hot=clamp01(1-age/1.5f),level=flicker(age,slot.seed+side)*(1+1.5f*glow(age))*gain*env;
            const float er=1,eg=.42f+.40f*hot,eb=.10f+.35f*hot;glBlendFunc(GL_SRC_ALPHA,GL_ONE);
            for(float left=level;left>.01f;left-=1)triangles(slot,side,basis,3,er,eg,eb,std::min(1.f,left)*(textured?1.f:.8f),textured,age,bias);
            // 3 white-hot onset at the cut moment
            const float o=onset(heat_age,onset_s);
            if(o>0){if(textured)glDisable(GL_TEXTURE_2D);triangles(slot,side,basis,4,1,.97f,.85f,o*std::min(1.f,gain),false,age,bias);if(textured)glEnable(GL_TEXTURE_2D);}
            if(!slot.mechanical||level>.01f||o>0)submitted(slot,side);
        }
    }
    glDisable(GL_POLYGON_OFFSET_FILL);glBlendFunc(GL_SRC_ALPHA,GL_ONE);
}
void draw(const kja_fpmuzzle::Camera& camera,uint64_t){
    const bool caps=active();
    // Capture the overlay clock after the native pose samples. Consume the same snapshot in all three layers.
    const auto now=kja::now(),freq=kja::frequency();bool faces=false;
    for(auto& slot:pool.slots){
        if(!slot.event.qpc)continue;
        if(!alive(slot.event.qpc,now,freq,cut_life)){finish(slot,"fade_complete");continue;}
        if(!caps)continue;
        for(unsigned side=0;side<slot.event.cap_count;++side)
            if(drawable(slot,side,now)&&slot.binding[side].asset->face_count)faces=true;
    }
    faces=faces&&cut_face.on&&cut_face.gain>0;const bool spray=saberspray13m::any();
    if(faces||spray){
        const bool textured=kja_sabervfx05_gl::render(camera,[&](kja_sabervfx05_gl::Texture& texture){
            glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,texture.id);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,GLsizei(kja_saberbody13m::atlas_size),GLsizei(kja_saberbody13m::atlas_size),0,GL_RGBA,GL_UNSIGNED_BYTE,saberspray13m::atlas);
            if(faces)draw_faces(camera,true,now,freq);if(spray)saberspray13m::draw(camera,true);
            glBindTexture(GL_TEXTURE_2D,0);glDisable(GL_TEXTURE_2D);});
        if(!textured){if(faces)draw_faces(camera,false,now,freq);if(spray)saberspray13m::draw(camera,false);}
        if(face_route!=int(textured)){face_route=int(textured);
            log("SABERVFX03 face_draw v002 route=%s faces=%d spray=%d",textured?"textured_scoped":"untextured_fallback",int(faces),int(spray));}
    }
    if(!caps){glBlendFunc(GL_SRC_ALPHA,GL_ONE);return;}
    const auto right=sabervfx01::unit(sabervfx01::cross(camera.forward,{0,0,1}));
    const auto up=sabervfx01::unit(sabervfx01::cross(right,camera.forward));
    for(auto& slot:pool.slots){if(!slot.event.qpc)continue;
        const float age=float(double(now-slot.event.qpc)/double(freq));
        for(unsigned side=0;side<slot.event.cap_count;++side){if(!drawable(slot,side,now))continue;
            const auto& f=slot.drawn[side];const auto* a=slot.binding[side].asset;
            if(cut_glow.on&&cut_glow.gain>0&&(glow(age)>0||(cut_cooling&&age<4))){
                const float width=std::clamp(f.cap.radius*.12f,.006f,.020f);
                for(unsigned pass=0;pass<(glow(age)>0?3u:1u);++pass){
                    glBlendFunc(GL_SRC_ALPHA,glow(age)>0?GL_ONE:GL_ONE_MINUS_SRC_ALPHA);glBegin(GL_QUADS);
                    const float spread=width*(pass==0?3.f:pass==1?1.4f:.45f);
                    const float alpha=glow(age)*(pass==0?.12f:pass==1?.4f:.85f)*cut_glow.gain;
                    if(glow(age)>0)tint(slot.event.blade_colour,age,alpha);
                    else glColor4f(.035f,.025f,.02f,float((1-age/4)*.6)*cut_glow.gain);
                    for(unsigned i=0;i<a->edge_count;++i){const V ea=f.p[a->edges[i].a],eb=f.p[a->edges[i].b];
                        V across=cross(f.cap.axis,eb-ea);const float len=length(across);if(len<1e-6f)continue;
                        across=across*(spread/len);const V offset=f.cap.axis*.004f;const auto toward=sabervfx01::unit(camera.eye-vec(f.cap.centre));
                        const V bias{float(toward.x*.006),float(toward.y*.006),float(toward.z*.006)};
                        sabervfx01::vertex(vec(ea+across+offset+bias));sabervfx01::vertex(vec(eb+across+offset+bias));
                        sabervfx01::vertex(vec(eb-across+offset+bias));sabervfx01::vertex(vec(ea-across+offset+bias));
                    }glEnd();}
                submitted(slot,side);
            }
            if(!slot.mechanical&&cut_smoke.on&&cut_smoke.gain>0&&smoke(age)>0){
                glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
                // Six fixed sprite slices form a narrow column; no emitter/object.
                for(unsigned i=0;i<6;++i){const float emitted=age-i*.1f;if(emitted<0)continue;
                    const float puff=std::fmod(emitted,.6f);
                    const float rise=.012f+puff*.42f;const float radius=std::clamp(f.cap.radius*.35f,.025f,.065f)+puff*.035f;
                    const auto pt=vec(f.cap.centre)+sabervfx01::V{.008*std::sin(puff*4+i),.006*std::cos(puff*3+i),rise};
                    sabervfx01::disc(pt,right,up,radius,.32f,.30f,.27f,smoke(age)*(1-puff/.6f)*.30f*cut_smoke.gain);
                }
                submitted(slot,side);
            }
        }
    }
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
}
void configure(const wchar_t* ini){
    // Source-only: live pixels remain the director's gate; defaults requested ON.
    cut_glow=sabervfx01::setting(ini,L"sabervfx_cut_glow",L"sabervfx_cut_glow_gain");
    cut_smoke=sabervfx01::setting(ini,L"sabervfx_cut_smoke",L"sabervfx_cut_smoke_gain");
    cut_face=sabervfx01::setting(ini,L"sabervfx_cut_face",L"sabervfx_cut_face_gain");
    cut_glow.on=GetPrivateProfileIntW(L"kja",L"sabervfx_cut_glow",1,ini)!=0;
    cut_smoke.on=GetPrivateProfileIntW(L"kja",L"sabervfx_cut_smoke",1,ini)!=0;
    cut_face.on=GetPrivateProfileIntW(L"kja",L"sabervfx_cut_face",1,ini)!=0;
    {wchar_t text[48]{};GetPrivateProfileStringW(L"kja",L"sabervfx_cut_life_s",L"30",text,48,ini);cut_life=clamp_life(float(wcstod(text,nullptr)));}
    onset_s=float(std::clamp<int>(GetPrivateProfileIntW(L"kja",L"sabervfx_cut_onset_ms",250,ini),0,2000))*.001f;
    cut_cooling=GetPrivateProfileIntW(L"kja",L"score13l_cut_cooling",1,ini)!=0;
    log("SCORE13L cut cooling=%d route=existing_DISM04_bindings glow_ms=2500 fade_ms=4000",int(cut_cooling));
    throw_colour_on=GetPrivateProfileIntW(L"kja",L"sabervfx_cut_throw_colour",1,ini)!=0;
    {std::wstring caps(ini);const auto at=caps.find_last_of(L"\\/");if(at!=std::wstring::npos&&caps355.assets.empty()){const auto t0=GetTickCount64();
        caps355.load(caps.substr(0,at+1)+L"kja_dismember_caps.txt");
        log("DISMALL355 caps=%u profiles=%u ms=%u",unsigned(caps355.assets.size()),unsigned(kja_dism4_native::runtime.config.profiles.size()),unsigned(GetTickCount64()-t0));}}
    clear("configure");sampling_fault=false;face_route=-1;skip_last[0]=0;
    auto& runtime=kja_dism4_native::runtime;runtime.on_cut=success;runtime.on_cut_dispose=release;
    runtime.on_cut_piece_retire=release_piece;
    kja_dism4_native::cut_faces_ready=faces_ready;kja_dism4_native::cut_colour=colour;kja_dism4_native::cut_skin=skin;kja_dism4_native::cut_hold=hold;
    unsigned faces=0;for(const auto& g:kja_sabervfx03b2::geometry)faces+=g.face_count;
    log("SABERVFX03 config v003 cut_glow=%d cut_smoke=%d cut_face=%d glow_gain=%.2f smoke_gain=%.2f face_gain=%.2f max_cuts=%u life_s=%.1f onset_ms=%u cap_space=K2_world gob_scale=applied geometry=%u faces=%u dini=%.12s glow_ms=2500 smoke_ms=4000 cap_refresh=native_color_submission tex=procedural throw_colour=%d retire=identity_or_%u_misses bone_cache=name_fallback",
        int(cut_glow.on),int(cut_smoke.on),int(cut_face.on),cut_glow.gain,cut_smoke.gain,cut_face.gain,cut_limit,cut_life,unsigned(onset_s*1000+.5f),
        geometry_count,faces,geometry_dini_sha,int(throw_colour_on),miss_limit);
    saberspray13m::configure(ini);
}
}
