//  GPL-2.0-only. Include after game headers. No ET_NPC in SP: NPC membership is e->NPC.
#pragma once
#include <cmath>
namespace kja_groundclip13q_ja {
inline bool on(){static cvar_t* cv=gi.cvar("kja_groundclip13q","1",CVAR_ARCHIVE);
 static bool logged=false;if(!logged){logged=true;gi.Printf("GROUNDCLIP13Q JA config enabled=%d floor=validated_trace up_only=1 max_lift_u=32\n",cv->integer);}return cv->integer!=0;}
struct Seen {uint32_t id=0;const char* cause=nullptr;float dz=0;};
inline Seen seen[64]{};inline unsigned cursor=0;
// Probe from one step above the feet, then validate the complete destination hull.
// No floor, wall, startsolid, low ceiling or obstructed destination: preserve the old safety refusal.
inline bool raise(gentity_t* e,uint32_t id,vec3_t origin,const char* cause){
 if(!on()||!e||!e->inuse||!e->client||!e->NPC)return false;
 for(int i=0;i<3;++i)if(!std::isfinite(origin[i]))return false;
 vec3_t from,to;VectorCopy(origin,from);VectorCopy(origin,to);
 const float feet=origin[2]+e->mins[2];from[2]=feet+32.f;to[2]=feet-64.f;
 trace_t t;gi.trace(&t,from,nullptr,nullptr,to,e->s.number,MASK_SOLID,G2_NOCOLLIDE,0);
 if(t.startsolid||t.allsolid||t.fraction>=1.f||t.plane.normal[2]<.7f||!std::isfinite(t.endpos[2]))return false;
 const float dz=t.endpos[2]-feet;if(!(dz>0.f)||dz>32.f)return false;
 vec3_t at;VectorCopy(origin,at);at[2]+=dz+.01f;
 trace_t fit;gi.trace(&fit,at,e->mins,e->maxs,at,e->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
 if(fit.startsolid||fit.allsolid)return false;
 origin[2]=at[2];Seen* entry=nullptr;
 for(auto& s:seen)if(s.id==id&&s.cause==cause){entry=&s;break;}
 const bool changed=!entry||std::fabs(entry->dz-dz)>.01f;
 if(!entry)entry=&seen[cursor++%64];*entry={id,cause,dz};
 if(changed)gi.Printf("GROUNDCLIP13Q clamp id=%08x actor=%d cause=%s dz_u=%.4f floor_u=%.4f\n",id,e->s.number,cause,double(dz+.01f),double(t.endpos[2]));
 return true;
}
inline void body(gentity_t* e,uint32_t id,const char* cause){
 if(!e||!e->client)return;vec3_t at;VectorCopy(e->client->ps.origin,at);
 if(!raise(e,id,at,cause))return;
 G_SetOrigin(e,at);VectorCopy(at,e->client->ps.origin);VectorCopy(at,e->currentOrigin);
 // Do not manufacture ground ownership or erase velocity during a flight/drop.
 gi.linkentity(e);
}
inline bool down_anim(int a){return a>=BOTH_KNOCKDOWN1&&a<=BOTH_KNOCKDOWN5||a==BOTH_RELEASED;}
inline int getup(int a){switch(a){case BOTH_KNOCKDOWN2:return BOTH_GETUP2;case BOTH_KNOCKDOWN3:return BOTH_GETUP3;
 case BOTH_KNOCKDOWN4:case BOTH_RELEASED:return BOTH_GETUP4;case BOTH_KNOCKDOWN5:return BOTH_GETUP5;default:return BOTH_GETUP1;}}
}
