#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// DUELFX01 portable policy ONLY. No native adapter, transport, camera, damage.
// input or automatic-defence changes. A default-on setting does not qualify an
// asset pair. The caller must supply measured contact_fit and both lease gates.
namespace kja_duelfx {
enum class Shape : unsigned { none=0, single=2, two_handed=3, dual=4, unarmed=10 }; // Unarmed = K2 animation class 10
// Numeric classes are from kja_equipment_v001.h, not JA saber style enums.
inline bool one(unsigned w) { return w==1 || w==3 || w==4; }
inline bool staff(unsigned w) { return w==2 || w==5; }
inline Shape shape(unsigned right,unsigned left) {
    if(one(right)&&one(left))return Shape::dual;
    if((staff(right)&&!left)||(staff(left)&&!right))return Shape::two_handed;
    if(one(right)&&!left)return Shape::single;
    // Left-only needs its own spatial qualification; never reflect a clip by guess.
    return Shape::none;
}
inline bool supported(Shape s) { return s==Shape::single||s==Shape::two_handed||s==Shape::dual||s==Shape::unarmed; }
struct Config {
    bool enabled=true, melee=true, first_person_arms=true, trace=true;
    unsigned chance_pct=15, pair_cooldown_ms=6000, roll_cooldown_ms=600;
    unsigned duration_ms=1000, blend_in_ms=100, blend_out_ms=120;
};
struct Actor {
    uint32_t id=0,generation=0,owner_epoch=0,equipment_revision=0;
    bool operator==(const Actor& b)const {
        return id==b.id&&generation==b.generation&&owner_epoch==b.owner_epoch&&equipment_revision==b.equipment_revision;
    }
    bool valid()const { return id&&generation&&owner_epoch; }
};
inline bool before(const Actor& a,const Actor& b) {
    if(a.id!=b.id)return a.id<b.id;
    if(a.generation!=b.generation)return a.generation<b.generation;
    if(a.owner_epoch!=b.owner_epoch)return a.owner_epoch<b.owner_epoch;
    return a.equipment_revision<b.equipment_revision;
}
struct Contact {
    Actor a{},b{};
    uint64_t session=0,scene_epoch=0,now_ms=0,age_ms=0;
    uint32_t swing_a=0,swing_b=0;
    Shape shape_a=Shape::none,shape_b=Shape::none;
    double distance_squared=0,height_delta=0;
    bool action_mode=false,authoritative_contact=false,alive=false,hostile=false,grounded=false;
    bool facing=false,pain_ready=false,lock_free=false,animation_free=false,in_hand=false;
    bool attack_or_auto_parry=false,lockable_or_qualified_melee=false;
    bool ownership_fresh=false,leases_available=false,native_hits_suppressed=false;
    bool assets_ready=false,contact_fit=false,contains_melee=false;
};
enum class Gate {
    ok,off,scope,identity,stale,weapon,contact,geometry,facing,pain,lock,animation,
    authority,assets,duplicate,cooldown,busy,capacity,roll
};
inline const char* name(Gate x) {
    static const char* const names[]={"ok","off","scope","identity","stale","weapon","contact","geometry","facing","pain","lock","animation",
        "authority","assets","duplicate","cooldown","busy","capacity","roll"};
    return names[unsigned(x)];
}
inline Gate eligible(const Config& c,const Contact& x) {
    if(!c.enabled)return Gate::off;
    if(!x.action_mode||!x.alive||!x.hostile||!x.grounded)return Gate::scope;
    if(!x.a.valid()||!x.b.valid()||x.a.id==x.b.id||!x.session||!x.scene_epoch)return Gate::identity;
    if(x.age_ms>100||!x.ownership_fresh)return Gate::stale;
    if(!supported(x.shape_a)||!supported(x.shape_b)||(!c.melee&&x.contains_melee)||!x.in_hand||!x.lockable_or_qualified_melee)return Gate::weapon;
    if(!x.authoritative_contact||!x.attack_or_auto_parry||(!x.swing_a&&!x.swing_b))return Gate::contact;
    if(!std::isfinite(x.distance_squared)||!std::isfinite(x.height_delta)||x.distance_squared<64.0||x.distance_squared>6400.0||std::abs(x.height_delta)>18.0)return Gate::geometry;
    if(!x.facing)return Gate::facing;
    if(!x.pain_ready)return Gate::pain;
    if(!x.lock_free)return Gate::lock;
    if(!x.animation_free||!x.leases_available)return Gate::animation;
    if(!x.native_hits_suppressed)return Gate::authority;
    if(!x.assets_ready||!x.contact_fit)return Gate::assets;
    return Gate::ok;
}
struct Pair {
    Actor lo{},hi{};uint32_t lo_swing=0,hi_swing=0;
    explicit Pair(const Contact& x) {
        const bool flip=before(x.b,x.a);lo=flip?x.b:x.a;hi=flip?x.a:x.b;
        lo_swing=flip?x.swing_b:x.swing_a;hi_swing=flip?x.swing_a:x.swing_b;
    }
    bool same(const Pair& b)const { return lo==b.lo&&hi==b.hi; }
    bool same_swing(const Pair& b)const { return same(b)&&lo_swing==b.lo_swing&&hi_swing==b.hi_swing; }
};
// One serialized game-thread owner. No eviction of a live cooldown and no
// concurrent pairing of one actor with two opponents. Both-side clash reports
// have the same canonical pair/swing key and get exactly one roll.
class Ledger {
    struct Entry {
        Actor lo{},hi{};uint32_t lo_swing=0,hi_swing=0;
        uint64_t rolled=0,accepted=0;bool used=false,has_roll=false,has_accept=false,reserved=false;
        bool same(const Pair& p)const { return used&&lo==p.lo&&hi==p.hi; }
        bool swing(const Pair& p)const { return same(p)&&has_roll&&lo_swing==p.lo_swing&&hi_swing==p.hi_swing; }
    } e[64]{};
    uint64_t session_=0,scene_=0,last_now_=0;
    static bool within(uint64_t then,uint64_t now,unsigned limit) { return now>=then&&now-then<limit; }
public:
    void reset() { for(auto& x:e)x=Entry{};session_=scene_=last_now_=0; }
    Gate roll(const Config& c,const Contact& x,unsigned sample_0_99) {
        const Gate g=eligible(c,x);if(g!=Gate::ok)return g;
        if(sample_0_99>=100)return Gate::roll;
        if(session_!=x.session||scene_!=x.scene_epoch||x.now_ms<last_now_) {
            reset();session_=x.session;scene_=x.scene_epoch;
        }
        last_now_=x.now_ms;const Pair p(x);Entry* slot=nullptr;
        for(auto& a:e) {
            if(a.same(p)){slot=&a;break;}
        }
        if(slot&&slot->swing(p))return Gate::duplicate;
        if(slot&&(slot->reserved||(slot->has_accept&&within(slot->accepted,x.now_ms,c.pair_cooldown_ms))||
            (slot->has_roll&&within(slot->rolled,x.now_ms,c.roll_cooldown_ms))))return Gate::cooldown;
        for(const auto& a:e)if(a.reserved&&(a.lo==p.lo||a.hi==p.lo||a.lo==p.hi||a.hi==p.hi))return Gate::busy;
        if(!slot)for(auto& a:e)if(!a.used||(!a.reserved&&(!a.has_accept||!within(a.accepted,x.now_ms,c.pair_cooldown_ms))&&
            (!a.has_roll||!within(a.rolled,x.now_ms,c.roll_cooldown_ms)))){slot=&a;break;}
        if(!slot)return Gate::capacity;
        if(!slot->same(p)){*slot=Entry{};slot->used=true;slot->lo=p.lo;slot->hi=p.hi;}
        slot->lo_swing=p.lo_swing;slot->hi_swing=p.hi_swing;slot->rolled=x.now_ms;slot->has_roll=true;
        if(sample_0_99>=std::min(c.chance_pct,100u))return Gate::roll;
        // This is a reservation, not evidence that either native body played.
        slot->reserved=true;return Gate::ok;
    }
    bool commit(const Contact& x) {
        if(session_!=x.session||scene_!=x.scene_epoch)return false;
        const Pair p(x);for(auto& a:e)if(a.swing(p)&&a.reserved&&x.now_ms>=a.rolled){a.accepted=x.now_ms;a.has_accept=true;return true;}return false;
    }
    void release(const Contact& x) {
        if(session_!=x.session||scene_!=x.scene_epoch)return;
        const Pair p(x);for(auto& a:e)if(a.swing(p))a.reserved=false;
    }
};
struct Clips { const char* attack=nullptr;const char* parry=nullptr; };
// Weighted pick of the exchange row V=1..5 from "w1 w2 w3 w4 w5" (0..100 each; missing, short or all-zero text
// 3 2 3 3 2), never `last` again while another row has weight. Presentation only: no roll, damage, timing or input.
inline unsigned pick_variant(const char* weights,unsigned last,uint32_t random_bits) {
    unsigned w[5]={3,2,3,3,2},parsed[5]{},n=0;
    if(weights) {
        const char* c=weights;
        while(*c&&n<5) {
            while(*c==' '||*c==','||*c=='\t')++c;
            if(*c<'0'||*c>'9')break;
            unsigned v=0;while(*c>='0'&&*c<='9'){v=v*10u+unsigned(*c-'0');if(v>100u)v=100u;++c;}
            parsed[n++]=v;
        }
        unsigned sum=0;for(unsigned i=0;i<n;++i)sum+=parsed[i];
        if(n==5&&sum)for(unsigned i=0;i<5;++i)w[i]=parsed[i];
    }
    unsigned total=0;for(unsigned i=0;i<5;++i)if(i+1!=last)total+=w[i];
    if(!total)return last>=1&&last<=5?last:1u; // only `last` has weight
    unsigned r=random_bits%total;
    for(unsigned i=0;i<5;++i){if(i+1==last||!w[i])continue;if(r<w[i])return i+1;r-=w[i];}
    return 1u;
}
inline Clips clips(Shape s,unsigned variant) {
    // Every K2 stock exchange row of the shape (cNaV attack / cNpV parry, V=1..5; S_Female02 > S_Female01 > S_Male02 >
    // S_Male01 chain, all 1.466670 s. Rows 1 and 3 resolve to the exact 13m strings.
    if(s==Shape::unarmed) { // S_Male02 c10aV + S_Male01 c10pV, 1.466670 s, one clock
        static const char* const ha[5]={"c10a1","c10a2","c10a3","c10a4","c10a5"};
        static const char* const hp[5]={"c10p1","c10p2","c10p3","c10p4","c10p5"};
        return variant>=1&&variant<=5?Clips{ha[variant-1],hp[variant-1]}:Clips{};
    }
    if(variant>=1&&variant<=5&&supported(s)) {
        static const char* const attack[3][5]={{"c2a1","c2a2","c2a3","c2a4","c2a5"},{"c3a1","c3a2","c3a3","c3a4","c3a5"},{"c4a1","c4a2","c4a3","c4a4","c4a5"}};
        static const char* const parry[3][5]={{"c2p1","c2p2","c2p3","c2p4","c2p5"},{"c3p1","c3p2","c3p3","c3p4","c3p5"},{"c4p1","c4p2","c4p3","c4p4","c4p5"}};
        const unsigned k=unsigned(s)-2u;return Clips{attack[k][variant-1],parry[k][variant-1]};
    }
    if(variant!=1&&variant!=3)return {};
    switch(s) {
    case Shape::single:return variant==1?Clips{"c2a1","c2p1"}:Clips{"c2a3","c2p3"};
    case Shape::two_handed:return variant==1?Clips{"c3a1","c3p1"}:Clips{"c3a3","c3p3"};
    case Shape::dual:return variant==1?Clips{"c4a1","c4p1"}:Clips{"c4a3","c4p3"};
    default:return {};
    }
}
using FormSet = unsigned(*)(uint32_t form_id,Shape a,Shape b);
inline unsigned exchange_set(uint32_t form_id,Shape a,Shape b,FormSet resolve=nullptr) {
    // SABERFORMS may return a registered presentation set. Unknown IDs use the
    // baseline set, never a guessed style, feat, animation index or balance rule.
    const unsigned set=resolve?resolve(form_id,a,b):0;return set<=1?set:0;
}
inline double blend(const Config& c,uint64_t elapsed_ms) {
    if(!c.duration_ms||elapsed_ms>=c.duration_ms)return 0;
    const double a=c.blend_in_ms?std::min(1.0,double(elapsed_ms)/c.blend_in_ms):1.0;
    const double b=c.blend_out_ms?std::min(1.0,double(c.duration_ms-elapsed_ms)/c.blend_out_ms):1.0;
    const auto smooth=[](double t){return t*t*(3.0-2.0*t);};return smooth(std::min(a,b));
}
struct Timeline {
    // Every endpoint is per-clip metadata. These values are the inspected
    // cNp1 baseline markers, not guessed frame indices. Runtime must pin them.
    double source[5]{0,.3,.7,1.233333,1.466667};
    double target[5]{0,.20,.48,.84,1};
    bool valid()const {
        for(unsigned i=0;i<5;++i)if(!std::isfinite(source[i])||!std::isfinite(target[i])||source[i]<0||target[i]<0||
            (i&&(source[i]<=source[i-1]||target[i]<=target[i-1])))return false;
        return source[0]==0&&target[0]==0&&target[4]==1;
    }
    double cursor(double phase)const {
        if(!valid()||!std::isfinite(phase))return -1;
        phase=std::clamp(phase,0.0,1.0);
        for(unsigned i=1;i<5;++i)if(phase<=target[i])return source[i-1]+(source[i]-source[i-1])*(phase-target[i-1])/(target[i]-target[i-1]);
        return source[4];
    }
};
// Native adapter contract: prepare is read-only and validates both actors.
// run-generation ownership, gates, clip pins and spatial fit. Neither body may
// render DUELFX until both starts have produced and progressed an owned run.
// rollback must release ONLY runs created by this transaction (RUNOWN01/02).
template<class Adapter> bool begin_pair(Adapter& a) {
    if(!a.prepare(0)||!a.prepare(1))return false;
    if(!a.start(0)){a.rollback(0);return false;}
    if(!a.start(1)){a.rollback(1);a.rollback(0);return false;}
    if(!a.created(0)||!a.created(1)){a.rollback(1);a.rollback(0);return false;}
    return true;
}
// Called on later unpaused native ticks, never synchronously assumed by begin.
// False means keep both presentation weights zero; timeout is the caller's
// bounded abort. Revalidate identities and all live gates before committing.
template<class Adapter> bool pair_progressed(Adapter& a) {
    return a.identity(0)&&a.identity(1)&&a.progressed(0)&&a.progressed(1);
}
} // namespace kja_duelfx
