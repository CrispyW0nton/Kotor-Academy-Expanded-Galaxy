#pragma once
// Kotor Academy holsters: where each put-away weapon hangs, when it hangs there, and who owns the hanging copy.
// Places were staged by hand on the game's own bodies (holster_staging, November 2026); this file only looks them up.
#include <cstdint>
#include <cstring>
#include <cmath>
#include <cstdlib>

namespace kja_holster01 {

// ------------------------------------------------------------------ small rigid-transform kit (rotations are w,x,y,z like K2 Parts)
struct V {double x=0,y=0,z=0;};
struct Q {double w=1,x=0,y=0,z=0;};
struct TRS {V p;Q q;};
inline V cross(const V& a,const V& b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline Q unit(const Q& q){
    const double n2=q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z;if(!(n2>0))return Q{};
    const double k=1.0/std::sqrt(n2);return {k*q.w,k*q.x,k*q.y,k*q.z};
}
inline Q conj(const Q& q){return {q.w,-q.x,-q.y,-q.z};}
inline Q mul(const Q& a,const Q& b){
    const V u{a.x,a.y,a.z},v{b.x,b.y,b.z},c=cross(u,v);
    return {a.w*b.w-(u.x*v.x+u.y*v.y+u.z*v.z),a.w*v.x+b.w*u.x+c.x,a.w*v.y+b.w*u.y+c.y,a.w*v.z+b.w*u.z+c.z};
}
inline V rotate(const Q& q,const V& v){
    const V u{q.x,q.y,q.z};V t=cross(u,v);t={2*t.x,2*t.y,2*t.z};const V s=cross(u,t);
    return {v.x+q.w*t.x+s.x,v.y+q.w*t.y+s.y,v.z+q.w*t.z+s.z};
}
inline TRS compose(const TRS& outer,const TRS& inner){
    const V moved=rotate(outer.q,inner.p);return {{outer.p.x+moved.x,outer.p.y+moved.y,outer.p.z+moved.z},unit(mul(outer.q,inner.q))};
}
inline TRS inverse(const TRS& t){const Q back=conj(t.q);const V p=rotate(back,t.p);return {{-p.x,-p.y,-p.z},back};}
inline Q turn(const V& axis,double degrees){const double half=degrees*0.0087266462599716478845,s=std::sin(half);return {std::cos(half),s*axis.x,s*axis.y,s*axis.z};}
// A place reflected through the body's middle plane (x): the left-hand twin of a right-hand place.
inline TRS mirror_x(const TRS& t){TRS m=t;m.p.x=-t.p.x;m.q.y=-t.q.y;m.q.z=-t.q.z;return m;}

// ------------------------------------------------------------------ weapon classes and the five carrying places
enum class Stow : uint8_t {none=0,hip,thigh,back,staff,back_gun};
inline const char* stow_name(Stow s){
    static const char* const text[]={"none","Hip","Thigh","Back","Staff","BackGun"};
    const unsigned i=unsigned(s);return i<sizeof(text)/sizeof(text[0])?text[i]:text[0];
}
// The shared equipment classes (protocol/kja_equipment_v001.h); the bridge static_asserts the values.
enum Class : uint32_t {c_none=0,c_saber=1,c_staff=2,c_short=3,c_melee=4,c_melee_staff=5,c_pistol=6,c_rifle=7,c_repeater=8,
    c_sniper=9,c_heavy=10,c_grenade=11,c_unknown=12,c_baton_pending=13};
struct Classify {
    uint32_t none_bases[16]{109};unsigned none_count=1; // 109: the cannon built into the Basilisk is never carried
    bool none(uint32_t base)const{
        unsigned i=0;while(i<none_count&&i<16&&none_bases[i]!=base)++i;
        return i<none_count&&i<16;
    }
};
constexpr uint32_t base_stun_baton=1;
inline Stow stow_of(uint32_t weapon_class,uint32_t base_item,const Classify& c){
    if(c.none(base_item))return Stow::none;
    if(base_item==base_stun_baton)return Stow::hip;
    struct Row {uint32_t cls;Stow place;};
    static constexpr Row table[]={
        {c_saber,Stow::hip},{c_short,Stow::hip},{c_staff,Stow::hip},       // every lightsaber travels with the belt rules (its row decides the spot)
        {c_pistol,Stow::thigh},
        {c_melee,Stow::back},{c_melee_staff,Stow::staff},
        {c_rifle,Stow::back_gun},{c_sniper,Stow::back_gun},{c_repeater,Stow::back_gun},{c_heavy,Stow::back_gun}};
    for(const auto& r:table)if(r.cls==weapon_class)return r.place;
    return Stow::none;
}
inline bool saber_class(uint32_t c){return c>=c_saber&&c<=c_short;}
inline bool gun_class(uint32_t c){return c>=c_pistol&&c<=c_heavy;}

// ------------------------------------------------------------------ sockets
struct Place6 {double x=0,y=0,z=0,rx=0,ry=0,rz=0;}; // metres, and degrees about the node's x, y, z in that order
inline TRS place_trs(const Place6& p){
    return {{p.x,p.y,p.z},unit(mul(turn({1,0,0},p.rx),mul(turn({0,1,0},p.ry),turn({0,0,1},p.rz))))};
}
struct Socket {const char* hook=nullptr;TRS trs{};bool ok=false;};
struct BodyRow {const char* body;uint8_t stow,side;const char* hook;float px,py,pz,qw,qx,qy,qz;uint8_t ok;};
// Row kinds: 1 single saber, 2 pistol at the thigh, 3 blade, 4 staff, 5 rifle, then the ones that need their own spot.
enum : uint8_t {row_hip_short=6,row_hip_double=7,row_hip_baton=8,row_hip_pistol=9,row_back_heavy=10};
inline uint8_t row_stow(Stow s,uint32_t weapon_class){
    switch(s){
    case Stow::hip:
        switch(weapon_class){
        case c_short:return row_hip_short;
        case c_staff:return row_hip_double;
        case c_pistol:return row_hip_pistol;
        case c_melee:case c_baton_pending:return row_hip_baton;
        default:return uint8_t(Stow::hip);}
    case Stow::back_gun:return weapon_class==c_repeater||weapon_class==c_heavy?uint8_t(row_back_heavy):uint8_t(Stow::back_gun);
    default:return uint8_t(s);}
}
inline const char* row_name(uint8_t kind){
    switch(kind){
    case row_hip_short:return "HipShort";case row_hip_double:return "HipDouble";case row_hip_baton:return "HipBaton";
    case row_hip_pistol:return "HipPistol";case row_back_heavy:return "BackHeavy";default:return stow_name(Stow(kind));}
}
inline bool ieq(const char* a,const char* b){
    if(!a||!b)return false;
    const auto low=[](char c){return c>='A'&&c<='Z'?char(c|0x20):c;};
    while(*a&&low(*a)==low(*b)){++a;++b;}
    return low(*a)==low(*b);
}
// Places for a body without rows: the staged plain male body.
struct Default {const char* hook[2];Place6 place;};
inline const Default& default_for(Stow s){
    static const Default table[]={{{nullptr,nullptr},{}},
        {{"pelvis_g","pelvis_g"},{0.1779,0.0946,-0.3357,174.289,3.417,90}},
        {{"rthigh_g","lthigh_g"},{0.1097,-0.084,-0.154,-95.679,-0.596,2.554}},
        {{"torsoupr_g","torsoupr_g"},{0.2218,-0.1126,0.3979,180,-33.215,90}},
        {{"torsoupr_g","torsoupr_g"},{0.1231,-0.1165,0.1761,-180,0.46,-0}},
        {{"torsoupr_g","torsoupr_g"},{0.0967,-0.1306,0.2134,-180,87.796,90}}};
    const unsigned i=unsigned(s);return table[i<6?i:0];
}
inline Place6 default_place(Stow s){return default_for(s).place;}
struct Config {
    bool enabled=true,party=false,rows=true,gui_release=true,dism_release=true,pair=true;
    Place6 places[6]{{},default_place(Stow::hip),default_place(Stow::thigh),default_place(Stow::back),default_place(Stow::staff),default_place(Stow::back_gun)};
    unsigned saber_away_ms=400,gun_away_ms=200,melee_away_ms=0;
    Classify classify{};
};
inline const BodyRow* find_row(const BodyRow* rows,unsigned n,const char* body,uint8_t kind,unsigned side){
    if(rows&&body)for(const BodyRow* r=rows;r!=rows+n;++r)if(r->stow==kind&&r->side==side&&ieq(r->body,body))return r;
    return nullptr;
}
inline Socket resolve(const Config& cfg,Stow s,unsigned side,const char* body,const BodyRow* rows,unsigned n,uint32_t weapon_class){
    Socket out{};
    if(s==Stow::none||side>1)return out;
    if(cfg.rows){
        // The exact kind first; a kind without its own row uses the place it is a variation of.
        const uint8_t exact=row_stow(s,weapon_class),plain=uint8_t(exact==row_back_heavy?Stow::back_gun:exact==row_hip_pistol?Stow::thigh:Stow::hip);
        const BodyRow* r=find_row(rows,n,body,exact,side);
        if(!r&&exact>uint8_t(Stow::back_gun))r=find_row(rows,n,body,plain,side);
        if(r){
            if(!r->ok)return out; // no clear spot on this body: it stays in the hand
            out.hook=r->hook;out.trs={{r->px,r->py,r->pz},unit(Q{r->qw,r->qx,r->qy,r->qz})};out.ok=true;return out;
        }
    }
    out.hook=default_for(s).hook[side];out.trs=place_trs(cfg.places[unsigned(s)]);
    if(side)out.trs=mirror_x(out.trs);
    out.ok=out.hook!=nullptr;return out;
}

// ------------------------------------------------------------------ in the hand, on the body, or nowhere
enum class Where : uint8_t {hand=0,body,nowhere};
inline const char* where_name(Where w){static const char* const text[]={"hand","body","nowhere"};return text[unsigned(w)<3?unsigned(w):0];}
struct Frame {
    bool enabled=true,live=false,drawn=false;
    bool first_person=false,gui=false,paused=false,scripted=false,dead=false,item_hiding=false;
    uint64_t now_ms=0;
};
struct HandIn {uint32_t weapon_class=c_none,base_item=~0u;bool hand_gob=false,thrown=false,socket_ok=true,pair_blocked=false;};
struct HandState {Where where=Where::hand;bool drawn_was=true,seen=false;uint64_t away_since=0;const char* reason="init";};
struct Decision {Where where=Where::hand;bool show_holster=false,hide_hand=false;const char* reason="init";};
inline unsigned away_ms(const Config& c,uint32_t cls){return saber_class(cls)?c.saber_away_ms:gun_class(cls)?c.gun_away_ms:c.melee_away_ms;}
inline Decision decide(const Config& cfg,const Frame& f,const HandIn& h,HandState& st){
    // Remember when the weapon was put away, so its own put-away motion can finish in the hand.
    if(!st.seen)st.away_since=0;
    else if(st.drawn_was&&!f.drawn)st.away_since=f.now_ms;
    const bool finishing=st.away_since!=0&&f.now_ms-st.away_since<away_ms(cfg,h.weapon_class);
    const bool carriable=stow_of(h.weapon_class,h.base_item,cfg.classify)!=Stow::none;
    Decision d{};
    const auto answer=[&]()->Decision{
        const auto is=[](Where w,const char* why){Decision x{};x.where=w;x.reason=why;return x;};
        // Reasons that have nothing to do with the weapon.
        if(!(cfg.enabled&&f.enabled))return is(Where::hand,"off");
        if(!f.live)return is(Where::hand,"native");
        // Reasons of the weapon itself.
        if(h.weapon_class==c_none)return is(Where::nowhere,"empty");
        if(!carriable)return is(Where::hand,"unstowed");
        if(!h.hand_gob)return is(Where::hand,"no_hand_gob");
        if(!h.socket_ok)return is(Where::hand,"refused");
        // Reasons of the moment.
        if(f.dead)return is(Where::hand,"dead");
        if(h.thrown)return is(Where::nowhere,"thrown");
        if(f.item_hiding)return is(Where::body,"item_anim");
        if(f.scripted)return is(Where::hand,"scripted");
        if(f.gui&&cfg.gui_release)return is(Where::hand,"gui");
        if(f.paused&&st.seen)return is(st.where,"paused");
        if(f.drawn)return is(Where::hand,"drawn");
        return finishing?is(Where::hand,"putting_away"):is(Where::body,"holstered");
    };
    d=answer();
    if(d.where==Where::body&&cfg.pair&&h.pair_blocked){d.where=Where::hand;d.reason="pair";} // both weapons or neither
    st.seen=true;st.drawn_was=f.drawn;st.where=d.where;st.reason=d.reason;
    d.show_holster=d.where==Where::body;d.hide_hand=d.show_holster&&!f.first_person;
    return d;
}
inline bool carry_refused(const HandIn& h,Stow s){return s!=Stow::none&&h.weapon_class!=c_none&&h.hand_gob&&!h.socket_ok;}
inline void pair_rule(const Config& cfg,HandIn (&in)[2],const Stow (&s)[2]){
    if(!cfg.pair){in[0].pair_blocked=in[1].pair_blocked=false;return;}
    const bool stuck[2]={carry_refused(in[0],s[0]),carry_refused(in[1],s[1])};
    in[0].pair_blocked=stuck[1];in[1].pair_blocked=stuck[0];
}
// A body that is about to be cut must carry nothing of ours.
inline bool release_before_cut(uint32_t target,uint32_t owner_right,uint32_t owner_left,uint32_t player){
    return target&&(target==player||target==owner_right||target==owner_left);
}

// ---------------------------------------------------------------------------------------------------------------- registry
// Only children returned by our own factory call enter this registry; at most one per hand. v002: IO::ours(child) re-checks the
// identity the IO recorded at create (root Part + model, plus the factory name tag when the Gob carries it) and IO::drop(child)
// forgets it, so a record whose address was reused by an engine Gob (after a load) is forgotten, never disposed. Saved body pointers are
// identity tokens: every native call on a record is preceded by IO::listed(body, child), which re-reads the CURRENT body's
// attachment table. A record whose child is no longer listed under the current body is forgotten without a native call
// (area teardown, appearance change, load: the engine frees attached children with their parent).
struct Record {uint32_t owner=0;uintptr_t body=0,child=0;Stow stow=Stow::none;uint32_t revision=0;char model[33]{},hook[33]{};};
enum class Result : uint8_t {ok=0,kept,faulted,no_model,no_hook,create,attach,place,guard};
inline const char* result_name(Result r){switch(r){case Result::ok:return "ok";case Result::kept:return "kept";case Result::faulted:return "refused:faulted";
    case Result::no_model:return "refused:no_model";case Result::no_hook:return "refused:no_hook";case Result::create:return "refused:create";
    case Result::attach:return "refused:attach";case Result::place:return "refused:place";default:return "refused:guard";}}
inline bool resref_ok(const char* m){if(!m||!*m)return false;size_t n=0;for(;m[n];++n){const char c=m[n];if(n>=16)return false;
    if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'))return false;}return n>0;}
template<class IO> class Registry {
    IO& io_;
public:
    Record rec[2]{};bool faulted=false;unsigned created=0,released=0,forgotten=0,native_calls=0;
    explicit Registry(IO& io):io_(io){}
    bool owned(uintptr_t child)const{return child&&(rec[0].child==child||rec[1].child==child);}
    unsigned size()const{return unsigned(rec[0].child!=0)+unsigned(rec[1].child!=0);}
    void forget(unsigned hand){if(hand<2&&rec[hand].child){io_.drop(rec[hand].child);rec[hand]={};++forgotten;}}
    bool mine(uintptr_t body,uintptr_t child){return body&&child&&io_.listed(body,child)&&io_.ours(child);}
    void forget_all(){forget(0);forget(1);}
    // Proper release (detach, scene removal, delete) only while the child is listed under `body` (the current body, or the
    // previous controlled body after a party switch in the same area); otherwise forgotten without a native call.
    bool release(unsigned hand,uintptr_t current_body){
        if(hand>1||!rec[hand].child)return true;
        Record r=rec[hand];rec[hand]={}; // retire first: native callbacks can re-enter
        if(!current_body||r.body!=current_body||!mine(current_body,r.child)){io_.drop(r.child);++forgotten;return true;}
        ++native_calls;const bool gone=io_.dispose(r.child);io_.drop(r.child);if(!gone){faulted=true;return false;} // never retry an uncertain delete
        ++released;return true;
    }
    void release_all(uintptr_t current_body){release(0,current_body);release(1,current_body);}
    // Keep, (re)create or refuse the holster Gob of one hand.
    Result ensure(unsigned hand,uint32_t owner,uintptr_t body,Stow stow,const char* model,const Socket& s,uint32_t revision){
        if(faulted)return Result::faulted;
        if(hand>1||!body||stow==Stow::none||!resref_ok(model))return Result::no_model;
        if(!s.ok||!s.hook||!*s.hook||std::strlen(s.hook)>32)return Result::no_hook;
        Record& r=rec[hand];
        if(r.child){
            const bool same=r.body==body&&r.owner==owner&&r.stow==stow&&r.revision==revision&&ieq(r.model,model)&&ieq(r.hook,s.hook);
            if(same&&mine(body,r.child))return Result::kept;
            if(!release(hand,body))return Result::faulted;
        }
        if(!io_.hook_exists(body,s.hook))return Result::no_hook;
        ++native_calls;const uintptr_t child=io_.create(model);
        if(!child)return Result::create;
        if(owned(child)||child==body){faulted=true;return Result::faulted;} // never double-own an engine handle
        Record next{};next.owner=owner;next.body=body;next.child=child;next.stow=stow;next.revision=revision;
        std::strncpy(next.model,model,32);std::strncpy(next.hook,s.hook,32);
        r=next;++created;
        if(!io_.attach(child,body,s.hook)){r={};++native_calls;if(!io_.dispose(child))faulted=true;io_.drop(child);return Result::attach;}
        if(!io_.place(child,s.trs)){release(hand,body);return Result::place;}
        return Result::ok;
    }
    // Per-frame validation: forget anything not attached to the current body any more (no native call).
    void validate(uintptr_t current_body){
        for(unsigned h=0;h<2;++h)if(rec[h].child&&(!current_body||rec[h].body!=current_body||!mine(current_body,rec[h].child)))forget(h);
    }
};

} // namespace kja_holster01
