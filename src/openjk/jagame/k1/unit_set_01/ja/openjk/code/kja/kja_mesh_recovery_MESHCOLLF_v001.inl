// GPL-2.0-only. Included inside kja_ms_game, after inside(). No native hooks.
// MESHCOLLF v001 + TOPSTAB13M v001/v002 (Claude 2026-11-14; carried by TOPSTAB13N as edits of this file). 13l: 71 moving_triangle exits, 13 > 1 m, telemetry z 0.00 -> 2.71 m in
// ~93 ms with no jump (a borhek gore missed on K2, physics launched). D (kja_limbpush 1): creature skin that moves into a GROUNDED
// player no longer moves him by its raw displacement and never lifts him first: the exit search tries the smallest sideways exit,
// then at most 0.45 m up, and the push becomes a horizontal shove of at most 6 m/s. The v001 sequence remains the fallback, so no
// player is ever left inside a mesh. C (kja_ride_hold 1): a push from the creature the player rides re-snaps him onto that
// creature's walkable surface under his support polygon (full box + path checked), so its own skin never unseats him.
// TOPSTAB13M v002 (review S2): in ground mode the exit order is lateral (<= 1 m), up <= 0.45 m, bounded repair (rise <= 0.45 m),
// horizontal ray fan, world floor, and only then the v001 lifts (up_clearance, the rising fan). Other callers keep the v001 order.
bool f_ground_mode=false;V f_push_dir{};
// Emergency recovery has its own bounded work ledger. Exhaustion never turns
// off Stand, Carry, Camera or the independent blade/accepted-hit channel.
constexpr unsigned FRecoveryTests=262144;
struct FWork {unsigned left=FRecoveryTests;bool complete=true;};
template<class F> bool f_scan(Entry& e,kja_mesh::Bounds box,F visit,FWork& work){
    if(e.surface.branches.empty())return true;unsigned stack[64]{},n=1;
    while(n){const auto& br=e.surface.branches[stack[--n]];
        if(!kja_mesh::overlap(box.lo,box.hi,br.bounds.lo,br.bounds.hi))continue;
        if(!br.count){if(n+2>64){work.complete=false;return false;}stack[n++]=br.left;stack[n++]=br.right;continue;}
        for(unsigned j=br.begin;j<br.begin+br.count;++j){
            if(!work.left){work.complete=false;return false;}--work.left;
            const auto& t=e.surface.triangles[e.surface.order[j]];
            if(!visit(e.surface.vertices[t.a],e.surface.vertices[t.b],e.surface.vertices[t.c]))return true;
        }
    }return true;
}
bool f_active(const Entry& e,uint32_t flag){
    const auto now=W::now(),freq=W::frequency();
    return identity(e)&&e.route.mesh&&(config.flags&W::Enabled)&&(config.flags&flag)&&C::glue.haveK2&&config.cookie==cookie&&config.area==C::glue.k2.area_id&&!(C::glue.k2.flags&KJA_CR_K_PAUSED)
        &&kja_mc3::fresh(config.qpc,now,freq,slow_us,policy.age_frames+policy.leave)&&kja_mc3::fresh(C::glue.k2.qpc,now,freq,slow_us,policy.age_frames+policy.leave)&&e.route.retained(now,freq,slow_us,policy);
}
bool f_inside(Entry& e,V p,FWork& work){
    if(e.surface.branches.empty())return false;const auto& bb=e.surface.branches[0].bounds;
    if(!kja_mesh::overlap(p,p,bb.lo,bb.hi))return false;
    unsigned votes=0;
    for(V d:{V{1,.173f,.319f},V{.237f,1,.113f},V{.181f,.293f,1}}){
        const V end=p+d*128.f;kja_mesh::Bounds box;box.add(p);box.add(end);std::vector<float> hits;
        f_scan(e,box,[&](V a,V b,V c){auto h=kja_mesh::segment(p,end,a,b,c);if(h.hit&&h.t>1e-7f)hits.push_back(h.t);return true;},work);
        if(!work.complete)return true;std::sort(hits.begin(),hits.end());unsigned count=0;float last=-1;
        for(float t:hits)if(t-last>1e-6f){++count;last=t;}votes+=count&1;
    }return votes>=2;
}
bool f_clear(V centre,V half,uint32_t flag,FWork& work,Entry** culprit=nullptr){
    for(const auto& e:entries)if(e.valid&&e.route.mesh&&(config.flags&flag)&&!f_active(e,flag)){work.complete=false;return false;}
    const V h{std::max(0.f,half.x-.0001f),std::max(0.f,half.y-.0001f),std::max(0.f,half.z-.0001f)};
    for(auto& e:entries)if(f_active(e,flag)){
        bool overlap=false;kja_mesh::Bounds box;box.add(centre-half);box.add(centre+half);
        f_scan(e,box,[&](V a,V b,V c){if(kja_ms::repair_box(centre,h,centre,a,b,c).overlap){overlap=true;return false;}return true;},work);
        if(!work.complete||overlap||f_inside(e,centre,work)){if(culprit)*culprit=&e;return false;}
    }return work.complete;
}
bool f_world(V origin,V dest,V offset,V half,int mask){
    vec3_t a,b,lo,hi;units(origin,a);units(dest,b);units(offset-half,lo);units(offset+half,hi);trace_t tr;
    base_trace(&tr,a,lo,hi,b,0,mask,G2_NOCOLLIDE,0);
    return !tr.startsolid&&!tr.allsolid&&tr.fraction==1;
}
bool f_path(V origin,V dest,V offset,V half,uint32_t flag,int mask,FWork& work){
    if(!f_world(origin,dest,offset,half,mask))return false;
    // Exiting an already intersecting mesh is intentional. A second creature
    // which did not contain the start must still obstruct the recovery path.
    for(auto& e:entries)if(f_active(e,flag)){
        bool overlap=false;kja_mesh::Bounds start;start.add(origin+offset-half);start.add(origin+offset+half);
        f_scan(e,start,[&](V a,V b,V c){overlap=overlap||kja_ms::repair_box(origin+offset,half,origin+offset,a,b,c).overlap;return !overlap;},work);
        if(overlap||f_inside(e,origin+offset,work))continue;
        kja_mesh::Bounds path;path.add(origin+offset-half);path.add(origin+offset+half);path.add(dest+offset-half);path.add(dest+offset+half);bool blocked=false;
        f_scan(e,path,[&](V a,V b,V c){const auto h=kja_mesh::swept_box(origin+offset,dest+offset,half,a,b,c);blocked=h.hit&&h.t<1;return !blocked;},work);
        if(blocked||!work.complete)return false;
    }
    return f_clear(dest+offset,half,flag,work);
}
void f_exit_line(Entry* e,V start,V end,const char* method){
    static uint64_t next[2]{};const unsigned index=channel==W::Camera?1:0;const auto now=W::now();if(now<next[index])return;next[index]=now+W::frequency()/4;
    const V d=end-start;const float m=length(d);const V n=m>0?d*(1.f/m):V{};
    gi.Printf("MESHCOLLF exit dir=%.4f,%.4f,%.4f distance_m=%.4f method=%s target=%08x\n",n.x,n.y,n.z,m,method,e?e->id:0);
}
bool f_escape(V origin,V offset,V half,V safe,V& out,uint32_t flag,int mask,bool floor){
    FWork work;Entry* source=nullptr;if(f_clear(origin+offset,half,flag,work,&source)){out=origin;return true;}
    if(!work.complete)return false;
    if(f_ground_mode&&flag==W::Stand){ // TOPSTAB13M D: smallest sideways exit first (16 directions from the push direction), then <= 0.45 m up
        static const float rings[8]={.06f,.12f,.2f,.3f,.45f,.6f,.8f,1.f};
        const float base=std::atan2(f_push_dir.y,f_push_dir.x);
        for(float r:rings)for(unsigned k=0;k<16;++k){const float a=base+float((k+1)/2)*(k&1?1.f:-1.f)*.39269908f;
            const V side=origin+V{std::cos(a)*r,std::sin(a)*r,0};
            if(f_path(origin,side,offset,half,flag,mask,work)){out=side;f_exit_line(source,origin,out,"lateral_first");return true;}
            if(!work.complete)return false;}
        for(unsigned k=1;k<=12;++k){const V top=origin+V{0,0,.45f*float(k)/12};
            if(f_path(origin,top,offset,half,flag,mask,work)){out=top;f_exit_line(source,origin,out,"up_capped");return true;}
            if(!work.complete)return false;}
    }
    // Larger bodies get 16 iterations and 1.25*scale metres, rather than
    // six iterations / 35 cm. Every accepted endpoint is checked again.
    const float scale=source?source->scale:1.f,cap=scale>1.2f?1.25f*scale:.65f;
    // Prefer a reachable top even when the box centre is already above a
    // sloping face and its lower corners still intersect it. Centre rays alone
    // have no forward crossing in that case.
    float up_reach=1.5f*scale;
    if(flag==W::Camera&&source&&!source->surface.branches.empty())up_reach=std::min(64.f,std::max(up_reach,source->surface.branches[0].bounds.hi.z-(origin.z+offset.z)+half.z+.02f));
    // TOPSTAB13M v002 S2: in ground mode (a creature limb pushing a grounded player) no lift over 0.45 m comes before the bounded
    // repair (rise <= 0.45 m), the horizontal ray fan and the world floor; the v001 order is unchanged for every other caller.
    const bool ground=f_ground_mode&&flag==W::Stand;
    auto up_clearance=[&]()->int{
        for(unsigned k=1;k<=32;++k){const V top=origin+V{0,0,up_reach*float(k)/32};
            if(f_path(origin,top,offset,half,flag,mask,work)){out=top;f_exit_line(source,origin,out,"up_clearance");return 1;}
            if(!work.complete)return -1;
        }
        return 0;};
    if(!ground){const int r=up_clearance();if(r)return r>0;}
    V candidate=origin;
    for(unsigned pass=0;pass<(scale>1.2f?16u:10u);++pass){
        bool found=false;float depth=1e30f;V delta{};
        for(auto& e:entries)if(f_active(e,flag)){
            kja_mesh::Bounds box;box.add(candidate+offset-half);box.add(candidate+offset+half);
            f_scan(e,box,[&](V a,V b,V c){auto r=kja_ms::repair_box(candidate+offset,half,safe+offset,a,b,c);if(r.overlap&&r.depth<depth){depth=r.depth;delta=r.delta;found=true;}return true;},work);
        }
        if(!work.complete)break;if(!found)break;candidate=candidate+delta+kja_mesh::unit(delta)*.004f;
        if(length(candidate-origin)>cap)break;
        if(ground&&candidate.z-origin.z>.45f)continue; // v002 S2: no repair exit that lifts a grounded player more than 0.45 m here
        if(f_path(origin,candidate,offset,half,flag,mask,work)){out=candidate;f_exit_line(source,origin,out,"scaled_repair");return true;}
    }
    // Test actual triangle intersections along a finite fan. The full player
    // box, all admitted meshes and swept world/other actors qualify an exit.
    struct Exit {V p;float d;bool top;bool flat;};std::vector<Exit> exits;
    const V centre=origin+offset;
    const V dirs[]={{0,0,1},{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{1,1,0},{1,-1,0},{-1,1,0},{-1,-1,0},{1,0,1},{-1,0,1},{0,1,1},{0,-1,1},{0,0,-1}};
    for(unsigned k=0;k<sizeof(dirs)/sizeof(dirs[0]);++k){const V dir=kja_mesh::unit(dirs[k]),end=centre+dir*64.f;kja_mesh::Bounds ray;ray.add(centre);ray.add(end);
        for(auto& e:entries)if(f_active(e,flag))f_scan(e,ray,[&](V a,V b,V c){
            const auto h=kja_mesh::segment(centre,end,a,b,c);if(!h.hit||h.t<1e-7f)return true;
            const V n=kja_mesh::unit(kja_mesh::cross(b-a,c-a));const float den=std::fabs(kja_mesh::dot(n,dir));if(den<.05f)return true;
            const float extent=std::fabs(n.x)*half.x+std::fabs(n.y)*half.y+std::fabs(n.z)*half.z;
            const float d=64.f*h.t+(extent+.004f)/den;
            if(d<=64&&exits.size()<256)exits.push_back({origin+dir*d,d,k==0&&d<=1.5f*scale,dirs[k].z==0});return true;
        },work);
        if(!work.complete)return false;
    }
    std::sort(exits.begin(),exits.end(),[](const Exit& a,const Exit& b){return a.top!=b.top?a.top>b.top:a.d<b.d;});
    auto try_exits=[&](int which)->int{ // 0 = every exit (v001), 1 = horizontal only, 2 = the rest (ground mode, after the floor and the lift)
        for(const auto& x:exits){if((which==1&&!x.flat)||(which==2&&x.flat))continue;
            if(f_path(origin,x.p,offset,half,flag,mask,work)){out=x.p;f_exit_line(source,origin,out,x.top?"ray_up":which==1?"ray_fan_flat":"ray_fan");return 1;}
            if(!work.complete)return -1;}
        return 0;};
    {const int r=try_exits(ground?1:0);if(r)return r>0;}
    if(floor&&source&&!source->surface.branches.empty()){
        const auto& bb=source->surface.branches[0].bounds;const V middle=(bb.lo+bb.hi)*.5f;
        const float rx=(bb.hi.x-bb.lo.x)*.5f+half.x+.15f,ry=(bb.hi.y-bb.lo.y)*.5f+half.y+.15f;
        for(unsigned k=0;k<16;++k){const float angle=float(k)*6.28318530718f/16;
            V above{middle.x+std::cos(angle)*rx,middle.y+std::sin(angle)*ry,std::max(origin.z,bb.hi.z-offset.z+half.z+.1f)};
            V below=above;below.z=bb.lo.z-offset.z-half.z-4;
            vec3_t a,b,lo,hi;units(above,a);units(below,b);units(offset-half,lo);units(offset+half,hi);trace_t tr;
            base_trace(&tr,a,lo,hi,b,0,CONTENTS_SOLID|CONTENTS_TERRAIN|CONTENTS_PLAYERCLIP,G2_NOCOLLIDE,0);
            if(tr.startsolid||tr.allsolid||tr.fraction>=1||tr.plane.normal[2]<.7f)continue;
            V at=from(tr.endpos)+V{0,0,.004f};
            if(f_path(origin,at,offset,half,flag,mask,work)){out=at;f_exit_line(source,origin,out,"world_floor");return true;}
            if(!work.complete)return false;
        }
    }
    if(ground){int r=up_clearance();if(r)return r>0;r=try_exits(2);if(r)return r>0;} // v002 S2: the lifts last in ground mode
    return false;
}
bool f_recover(pmove_t* pm){
    if(!f_on())return true;Channel gate(W::Stand);const V lo=from(pm->gent->mins),hi=from(pm->gent->maxs),offset=(lo+hi)*.5f,half=(hi-lo)*.5f;
    const V origin=from(pm->ps->origin);V out{};
    if(!f_escape(origin,offset,half,support.valid?support.safe:origin,out,W::Stand,pm->tracemask,true)){
        fallback("MESHCOLLF_exit_unavailable_world_or_budget",0);return false;
    }
    if(length(out-origin)>.0001f){units(out,pm->ps->origin);VectorCopy(pm->ps->origin,pm->gent->currentOrigin);pm->ps->velocity[2]=std::max(0.f,pm->ps->velocity[2]);}
    return true;
}
bool f_push(pmove_t* pm,Entry& e,V delta){
    const V origin=from(pm->ps->origin),lo=from(pm->gent->mins),hi=from(pm->gent->maxs);const float distance=length(delta);
    const double seconds=e.qpc>e.previous_qpc?double(e.qpc-e.previous_qpc)/W::frequency():0;
    const bool rider=support.valid&&support.id==e.id;
    if(ts13_limb_on()&&!rider&&pm->ps->groundEntityNum!=ENTITYNUM_NONE&&pm->ps->velocity[2]<=100){ // TOPSTAB13M D: grounded player
        const V away=origin-e.origin;f_push_dir=V{delta.x,delta.y,0};if(length(f_push_dir)<.01f)f_push_dir=V{away.x,away.y,0};
        const auto shove=kja_ts13::limb_shove(delta,float(seconds>0?seconds:.05),away);
        f_ground_mode=true;const bool ok=f_recover(pm);f_ground_mode=false;
        if(ok){kja_ts13::apply_shove(pm->ps->velocity,shove,metres);ts13_limb_line(e,distance,length(from(pm->ps->origin)-origin),from(pm->ps->origin).z-origin.z,shove.speed);return true;}
        // no capped exit: the v001 push below (never leave the player inside a mesh)
    }
    const unsigned steps=kja_mc4::carry_steps(distance,seconds);if(!steps)return f_recover(pm);
    FWork work;
    for(auto& other:entries)if(&other!=&e&&f_active(other,W::Stand)){
        kja_mesh::Bounds path;path.add(origin+(lo+hi)*.5f-(hi-lo)*.5f);path.add(origin+(lo+hi)*.5f+(hi-lo)*.5f);path.add(origin+delta+lo);path.add(origin+delta+hi);bool blocked=false;
        f_scan(other,path,[&](V a,V b,V c){const auto h=kja_mesh::swept_box(origin+(lo+hi)*.5f,origin+delta+(lo+hi)*.5f,(hi-lo)*.5f,a,b,c);blocked=h.hit;return !blocked;},work);
        if(blocked||!work.complete)return f_recover(pm);
    }
    V applied{};
    for(unsigned k=1;k<=steps;++k){const V at=origin+delta*(float(k)/steps);
        if(!f_world(from(pm->ps->origin),at,(lo+hi)*.5f,(hi-lo)*.5f,pm->tracemask))break;
        units(at,pm->ps->origin);VectorCopy(pm->ps->origin,pm->gent->currentOrigin);applied=at-origin;
    }
    if(length(applied)>.0001f)f_exit_line(&e,origin,origin+applied,"moving_triangle");
    const bool ok=f_recover(pm);
    if(ok&&rider)ts13_resnap(pm,e,length(applied)); // TOPSTAB13M C: the ridden creature's own skin never unseats its rider
    return ok;
}
bool f_camera(float* eye,float radius){
    Channel gate(W::Camera);const V start{eye[0],eye[1],eye[2]},half{radius,radius,radius};V out{};
    if(!f_escape(start,{},half,start,out,W::Camera,CONTENTS_SOLID|CONTENTS_TERRAIN|CONTENTS_PLAYERCLIP,false)){
        fallback("MESHCOLLF_camera_exit_unavailable",0);return false;
    }
    // Smooth only through positions that are still exterior and world-clear.
    // If the moving skin overtakes that path, snap to the qualified exit now.
    static V previous{};static uint64_t at=0,last_cookie=0;static uint32_t area=0;static V previousStartCS13N{};static cvar_t* camStabCS13N=nullptr;static int camStabLoggedCS13N=-1;if(!camStabCS13N)camStabCS13N=gi.cvar("kja_camstab_eye","1",0);const bool offsetCS13N=camStabCS13N&&camStabCS13N->integer;if(int(offsetCS13N)!=camStabLoggedCS13N){camStabLoggedCS13N=int(offsetCS13N);gi.Printf("CAMSTAB13N eye v001 smooth=%s (offset: only the recovery offset eases at 8/s; a clear eye follows the player exactly)\n",offsetCS13N?"offset":"position");} // CAMSTAB13N v001
    const auto now=W::now();
    if(at&&now>=at&&now-at<W::frequency()/4&&last_cookie==cookie&&area==config.area){
        const float alpha=1-std::exp(-8.f*float(double(now-at)/W::frequency()));const V smooth=offsetCS13N?start+((previous-previousStartCS13N)+((out-start)-(previous-previousStartCS13N))*alpha):previous+(out-previous)*alpha;FWork work; // CAMSTAB13N: 13m eye trailed the player by v/8 s with no mesh near
        if(f_path(previous,smooth,{},half,W::Camera,CONTENTS_SOLID|CONTENTS_TERRAIN|CONTENTS_PLAYERCLIP,work)&&f_world(start,smooth,{},half,CONTENTS_SOLID|CONTENTS_TERRAIN|CONTENTS_PLAYERCLIP))out=smooth;
    }
    previous=out;previousStartCS13N=start;at=now;last_cookie=cookie;area=config.area; // CAMSTAB13N: start kept for the offset ease
    eye[0]=out.x;eye[1]=out.y;eye[2]=out.z;return true;
}

// Resolve incoming triangle motion before static repair chooses a side. This
// includes partial overlaps, not only a limb which crossed the entire box.
bool f_moving(pmove_t* pm,uint32_t carried_id,V carried){
    const V lo=from(pm->gent->mins),hi=from(pm->gent->maxs),offset=(lo+hi)*.5f,half=(hi-lo)*.5f;
    FWork work;
    for(auto& e:entries)if(f_active(e,W::Stand)&&!e.old.empty()&&e.used_motion!=e.serial){
        e.used_motion=e.serial;const V centre=from(pm->ps->origin)+offset,shift=e.id==carried_id?carried:V{};
        kja_mesh::Bounds box;box.add(centre-half);box.add(centre+half);V push{};float best=0;
        unsigned stack[64]{},n=1;if(e.surface.branches.empty())continue;
        while(n){const unsigned index=stack[--n];const auto& br=e.surface.branches[index];auto bounds=br.bounds;
            if(index<e.old_bounds.size()){bounds.add(e.old_bounds[index].lo+shift);bounds.add(e.old_bounds[index].hi+shift);}
            if(!kja_mesh::overlap(box.lo,box.hi,bounds.lo,bounds.hi))continue;
            if(!br.count){if(n+2>64){work.complete=false;break;}stack[n++]=br.left;stack[n++]=br.right;continue;}
            for(unsigned j=br.begin;j<br.begin+br.count;++j){
                if(!work.left){work.complete=false;break;}--work.left;const auto& t=e.surface.triangles[e.surface.order[j]];
                const V a=e.surface.vertices[t.a],b=e.surface.vertices[t.b],c=e.surface.vertices[t.c],oa=e.old[t.a]+shift,ob=e.old[t.b]+shift,oc=e.old[t.c]+shift;
                const auto hull=kja_ms::motion_box(centre,centre,half,a,b,c,oa,ob,oc);if(!hull.hit||!hull.startsolid)continue;
                Hit contact;contact.point=kja_mesh::closest(centre,oa,ob,oc);kja_mesh::barycentric(contact,oa,ob,oc);
                const V delta=kja_ms::anchor(a,b,c,contact.u,contact.v)-contact.point;V normal=kja_mesh::unit(centre-contact.point);
                if(kja_mesh::dot(normal,normal)<.5f)normal=kja_mesh::unit(delta);
                const float advance=kja_mesh::dot(delta,normal);if(advance<=.0001f)continue;
                const float extent=std::fabs(normal.x)*half.x+std::fabs(normal.y)*half.y+std::fabs(normal.z)*half.z;
                const float gap=std::max(0.f,kja_mesh::dot(centre-contact.point,normal)-extent);
                const float fraction=std::max(0.f,std::min(1.f,(advance-gap+.004f)/advance));const V displacement=delta*fraction;
                if(length(displacement)>best){best=length(displacement);push=displacement;}
            }
            if(!work.complete)break;
        }
        if(!work.complete){fallback("MESHCOLLF_motion_budget",e.id);return false;}
        if(best>.0001f&&!f_push(pm,e,push))return false;
    }return true;
}
