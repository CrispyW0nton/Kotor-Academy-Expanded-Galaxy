// Included after cg_local.h; coordinates are in JA units.
#include <cmath>
namespace kj3view {
inline void shellVertex(polyVert_t& v,const float center[3],float radius,int i,int j) {
    const float u=i/20.f,w=j/8.f;
    const float az=6.2831853f*u,el=3.14159265f*(w-.5f);
    const float radial=radius*std::cos(el);
    v.xyz[0]=center[0]+radial*std::cos(az);
    v.xyz[1]=center[1]+radial*std::sin(az);
    v.xyz[2]=center[2]+radius*std::sin(el);
    v.st[0]=u*4; v.st[1]=w*2;
    v.modulate[0]=105;v.modulate[1]=186;v.modulate[2]=250;v.modulate[3]=63;
}
inline void domes() {
    auto read=kj3sp::api().dome;
    if(!read)return;
    const qhandle_t shader=cgi_R_RegisterShader("gfx/kj3/dome");
    float center[3],radius=0;
    for(unsigned k=0;read(k,center,&radius);++k) {
        if(!(radius>0))continue;
        for(int j=0;j<8;++j)for(int i=0;i<20;++i) {
            polyVert_t v[4];
            shellVertex(v[0],center,radius,i,j);shellVertex(v[1],center,radius,i+1,j);
            shellVertex(v[2],center,radius,i+1,j+1);shellVertex(v[3],center,radius,i,j+1);
            cgi_R_AddPolyToScene(shader,4,v);
        }
    }
}
inline void echoes(centity_t* c,const refEntity_t& body) {
    auto read=kj3sp::api().echo;
    if(!read || !c || !c->gent)return;
    for(unsigned which=0;which<2;++which) {
        refEntity_t copy=body;
        if(!read(c->gent,which?140:70,copy.origin))continue;
        VectorCopy(copy.origin,copy.oldorigin);
        copy.customShader=cgi_R_RegisterShader("gfx/kj3/echo");
        copy.shaderRGBA[0]=164;copy.shaderRGBA[1]=210;copy.shaderRGBA[2]=245;
        copy.shaderRGBA[3]=which?20:41;
        cgi_R_AddRefEntityToScene(&copy);
    }
}
}
