// Included inside ff01_sp. BSP world points use metres; feet_offset is for
// entity origin conversion. The renderer consumes these world-space points.
struct VisualPending { kjfp::Event event; unsigned generation; forcevisible139::Sample sample; };
static VisualPending visual_pending[8]{};
static void visible_flush(const kjfp::State& state){
    for(auto& p:visual_pending){
        if(!p.event.serial)continue;
        if(p.event.area!=state.area||p.event.actor!=state.player||p.event.cast!=state.cast||
            GetTickCount()-p.sample.stamp>=120u||
            forcevisible139::write(p.event,p.generation,p.sample)!=forcevisible139::Write::busy)p={};
    }
}
static void visible_sample(const kjfp::Event& e,unsigned generation,
                           forcevisible139::Stage stage,const vec3_t a,const vec3_t b,
                           float units,float size,bool b_is_direction=false){
    if(!std::isfinite(units)||units<=0)return;
    const float direction_scale=b_is_direction?1.f:units;
    const forcevisible139::Sample sample{stage,GetTickCount(),
        {a[0]/units,a[1]/units,a[2]/units},
        {b[0]/direction_scale,b[1]/direction_scale,b[2]/direction_scale},size};
    const auto result=forcevisible139::write(e,generation,sample);
    // Flight republishes every think. Keep one-shot visuals across a short
    // mutex collision without replaying the contact or gameplay event.
    if(result==forcevisible139::Write::busy&&stage!=forcevisible139::flight)
        visual_pending[e.serial%8]={e,generation,sample};
}
