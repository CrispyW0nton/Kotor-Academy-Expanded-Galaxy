#pragma once
#include <cmath>
#include "chargen_lifecycle_RACE01UI_v001.h"
#include "saber_custom_SABER01_v008.h"

namespace kja_saber01 {
// Opaque MOCK/native-adapter ownership IDs, never retained engine pointers. The native
// equip route is preferred but unqualified. Gob fallback needs RT-RE Q5's whole chain.
struct PreviewIdentity {
    uint64_t session=0, generation=0;uint32_t creature=0;
    uintptr_t parent=0,scene=0;
};
inline bool same(PreviewIdentity a,PreviewIdentity b) {
    return a.session==b.session&&a.generation==b.generation&&a.creature==b.creature&&a.parent==b.parent&&a.scene==b.scene;
}
struct PreviewIO {
    virtual ~PreviewIO()=default;
    virtual bool resolve(const kja_chargen_choices::PreviewContext&,PreviewIdentity&)=0;
    virtual uint64_t create(PreviewIdentity,const Resolved&)=0;
    virtual bool attach(uint64_t,unsigned hand)=0;
    virtual bool light(uint64_t)=0;
    // Must be idempotent, noexcept and safe for an invalidated creature. Full fallback
    // chain: detach vt+50, scene removal vt+4C, deleting destructor vt+0(flag=1).
    // Native adapter must intercept preview replacement BEFORE the engine frees children.
    virtual void release(uint64_t) noexcept=0;
};
class Preview {
    PreviewIO& io_;
    PreviewIdentity identity_{};
    std::vector<Resolved> design_;
    std::array<uint64_t,2> owned_{};
public:
    explicit Preview(PreviewIO& io):io_(io){}
    Preview(const Preview&)=delete;Preview& operator=(const Preview&)=delete;
    ~Preview(){clear();} // IO must outlive this controller
    void clear() noexcept {for(auto& h:owned_)if(h){io_.release(h);h=0;}design_.clear();identity_={};}
    size_t owned() const {return size_t(owned_[0]!=0)+size_t(owned_[1]!=0);}
    bool update(const kja_chargen_choices::PreviewContext& ctx,const std::vector<Resolved>& design,bool focused) {
        if(ctx.event==kja_chargen_choices::PreviewEvent::leave||!focused||design.empty()||design.size()>2){clear();return true;}
        try {
        PreviewIdentity current;
        if(!io_.resolve(ctx,current)||!current.session||!current.generation||!current.creature||current.session!=ctx.session_epoch) {
            clear();return false;
        }
        bool unchanged=same(current,identity_)&&design.size()==design_.size();
        if(unchanged)for(size_t i=0;i<design.size();++i)unchanged=unchanged&&same(design[i],design_[i]);
        if(unchanged)return true;
        // Allocate the descriptor copy before acquiring native resources. No
        // throwing vector allocation remains after create/attach/light.
        auto next_design=design;
        clear();identity_=current;
        for(unsigned hand=0;hand<design.size();++hand) {
            const auto handle=io_.create(current,design[hand]);
            if(hand&&handle&&handle==owned_[0]){clear();return false;}
            owned_[hand]=handle;
            if(!owned_[hand]||!io_.attach(owned_[hand],hand)||!io_.light(owned_[hand])){clear();return false;}
        }
        design_=std::move(next_design);return true;
        } catch(...){clear();return false;}
    }
};
} // namespace kja_saber01

namespace kja_saber01 {
struct PreviewParent {
    PreviewIdentity identity{};
    uintptr_t gob=0,scene=0; // comparison tokens; parent is re-resolved for every call
};
inline bool same(const PreviewParent& a,const PreviewParent& b) {
    return same(a.identity,b.identity)&&a.gob==b.gob&&a.scene==b.scene;
}
struct PreviewModel { char model[17]{},animation[33]{}; };

// Single ownership ledger, independent of the engine. Ops owns the native call
// boundary. Head-Gob attachments belong to the generic head attachment helper, never to this registry.
template<class Ops> class GobPreviewIO final:public PreviewIO {
    struct Entry {
        uint64_t token=0;
        uintptr_t gob=0;
        PreviewParent parent{};
        PreviewModel model{};
        unsigned cleanup=0,hand=2;
        bool uncertain_delete=false,release_requested=false,busy=false;
    };
    Ops& ops_;
    std::array<Entry,2> entries_{};
    kja_chargen_choices::PreviewContext context_{};
    PreviewParent current_{};
    uint64_t serial_=0;
    bool resolved_=false;
    Entry* find(uint64_t id) {for(auto& e:entries_)if(id&&e.token==id)return &e;return nullptr;}
    bool current(const Entry& e) {
        PreviewParent p{};
        if(!resolved_||!ops_.resolve(context_,p))return false;
        p.identity.parent=p.gob;p.identity.scene=p.scene;return same(p,e.parent);
    }
public:
    static constexpr const char* owner_key="SABER01b.hand";
    explicit GobPreviewIO(Ops& ops):ops_(ops){}
    GobPreviewIO(const GobPreviewIO&)=delete;
    GobPreviewIO& operator=(const GobPreviewIO&)=delete;
    ~GobPreviewIO(){drain();}
    size_t outstanding() const {size_t n=0;for(const auto& e:entries_)n+=size_t(e.token!=0);return n;}
    bool resolve(const kja_chargen_choices::PreviewContext& c,PreviewIdentity& out) override {
        out={};resolved_=false;
        if(c.event!=kja_chargen_choices::PreviewEvent::update||!c.body||!c.session_epoch)return false;
        PreviewParent p{};
        if(!ops_.resolve(c,p)||!p.gob||!p.scene||!p.identity.generation||!p.identity.creature||
           p.identity.session!=c.session_epoch)return false;
        p.identity.parent=p.gob;p.identity.scene=p.scene;
        // A replacement missed by the owner's pre-event still cannot reuse handles.
        // Child Gobs detach, but are not deleted, when a parent is lost.
        if(!same(current_,p))drain();
        context_=c;current_=p;out=p.identity;resolved_=true;return true;
    }
    uint64_t create(PreviewIdentity id,const Resolved& design) override {
        if(!resolved_||!same(id,current_.identity)||serial_==UINT64_MAX)return 0;
        for(const auto& e:entries_)if(e.release_requested)return 0;
        Entry* slot=nullptr;for(auto& e:entries_)if(!e.token){slot=&e;break;}
        if(!slot)return 0;
        PreviewModel model{};
        if(!ops_.model(design,model))return 0;
        PreviewParent p{};
        if(!ops_.resolve(context_,p))return 0;
        p.identity.parent=p.gob;p.identity.scene=p.scene;if(!same(p,current_))return 0;
        // No allocations or throwing descriptor copies after ownership acquisition.
        const auto gob=ops_.create(model);
        if(!gob)return 0;
        for(const auto& e:entries_)if(e.gob==gob)return 0; // never double-own an engine handle
        slot->token=++serial_;slot->gob=gob;slot->parent=p;slot->model=model;
        return slot->token;
    }
    bool attach(uint64_t token,unsigned hand) override {
        auto e=find(token);
        if(!e||hand>=2||e->release_requested||!current(*e))return false;
        if(e->hand<2)return e->hand==hand;
        for(const auto& other:entries_)if(other.token!=token&&other.token&&other.hand==hand&&same(other.parent,e->parent))return false;
        if(!ops_.attach(e->gob,e->parent,hand?"lhand":"rhand"))return false;
        e->hand=hand;return true;
    }
    bool light(uint64_t token) override {
        auto e=find(token);return e&&e->hand<2&&!e->release_requested&&current(*e)&&ops_.light(e->gob,e->model);
    }
    void release(uint64_t token) noexcept override {
        auto e=find(token);if(!e||e->uncertain_delete||e->busy)return;
        e->busy=true;
        e->release_requested=true;
        // Resume only stages known not to have completed. Destruction faults are
        // quarantined forever: retrying an uncertain delete risks a double free.
        if(e->cleanup==0){if(!ops_.detach(e->gob)){e->busy=false;return;}e->cleanup=1;}
        if(e->cleanup==1){if(!ops_.remove(e->gob)){e->busy=false;return;}e->cleanup=2;}
        if(e->cleanup==2){e->uncertain_delete=true;if(!ops_.destroy(e->gob)){e->busy=false;return;}*e={};}
    }
    void drain() noexcept {for(auto& e:entries_)if(e.token)release(e.token);resolved_=false;}
    // Bind this through RACE01-UI::add_before_rebuild once its owner implements
    // and qualifies that API. No subscription is inferred from an INI flag.
    void before_rebuild(const kja_chargen_choices::PreviewContext&) noexcept {drain();current_={};}
};

template<class Ops> class PreviewLifecycle {
    Preview& preview_;GobPreviewIO<Ops>& io_;
    kja_chargen_lifecycle::Lifecycle* bound_=nullptr;
    static void pre(void* p,const kja_chargen_choices::PreviewContext& c){static_cast<PreviewLifecycle*>(p)->before_rebuild(c);}
    static void invalidated(void* p,const char*){static_cast<PreviewLifecycle*>(p)->leave();}
public:
    PreviewLifecycle(Preview& preview,GobPreviewIO<Ops>& io):preview_(preview),io_(io){}
    PreviewLifecycle(const PreviewLifecycle&)=delete;
    PreviewLifecycle& operator=(const PreviewLifecycle&)=delete;
    // Binding only installs listener callbacks. It is not native coverage acceptance.
    // Keep this object alive for the entire lifecycle-owner lifetime (no unsubscribe API).
    bool bind(kja_chargen_lifecycle::Lifecycle& owner) {
        if(bound_&&bound_!=&owner)return false;
        bound_=&owner;
        return owner.add_before_rebuild(this,pre)&&owner.add_invalidate(this,invalidated);
    }
    void before_rebuild(const kja_chargen_choices::PreviewContext& ctx) noexcept {
        preview_.clear();io_.before_rebuild(ctx);
    }
    void leave() noexcept {preview_.clear();io_.drain();}
};

// Offline-tested state used by the item-23 native pane integration plan.
// Drawing is provided by the existing native GUI owner, not a renderer hook.
class HiltPaneState {
    double yaw_=0,resume_after_=0;
    unsigned hand_=0,count_=0;
    bool visible_=false,dragging_=false;
    static double wrap(double n) {n=std::fmod(n,360.0);return n<0?n+360.0:n;}
public:
    double yaw() const {return yaw_;}
    unsigned hand() const {return hand_;}
    unsigned model_count() const {return visible_?count_:0;}
    bool visible() const {return visible_;}
    bool show(unsigned count,unsigned hand,bool assets_accepted,bool native_panel_ready) {
        visible_=count>=1&&count<=2&&hand<count&&assets_accepted&&native_panel_ready;
        if(visible_){hand_=hand;count_=count;}else dragging_=false;return visible_;
    }
    void hide(){visible_=false;dragging_=false;}
    void begin_drag(){dragging_=visible_;}
    void end_drag(){if(dragging_)resume_after_=2.0;dragging_=false;}
    bool drag(double pixels) {
        if(!visible_||!dragging_||!std::isfinite(pixels)||std::abs(pixels)>4096)return false;
        yaw_=wrap(yaw_+pixels*0.5);return true;
    }
    bool tick(double seconds) {
        if(!visible_||dragging_||!std::isfinite(seconds)||seconds<0||seconds>0.25)return false;
        const double step=(std::max)(0.0,seconds-resume_after_);resume_after_=(std::max)(0.0,resume_after_-seconds);
        yaw_=wrap(yaw_+step*50.0);return true;
    }
    void new_hilt(){yaw_=0;resume_after_=0;dragging_=false;}
};
} // namespace kja_saber01

#if defined(KJA_SABER01_NATIVE) && defined(_MSC_VER) && defined(_M_IX86)
#include "native_run_generation_RUNOWN02_v001.h"
namespace kja_saber01_native {
// The lifecycle owner supplies a freshly validated preview creature only.
// No native pointer from this packet is cached or dereferenced after the call.
struct PreviewCreature {uintptr_t creature=0;uint64_t generation=0;};
using PreviewResolve=bool(*)(void*,const kja_chargen_choices::PreviewContext&,PreviewCreature&);
struct PreviewOwner {
    void* host=nullptr;
    PreviewResolve resolve=nullptr;
    bool before_rebuild_qualified=false; // owner receipt, not a replacement hook
};
// PT1WEAPON01: accept only the already-qualified KPM animation wrapper.
// Original EXE/thread/fault gates and every other Gob pin remain mandatory.
inline bool gob_play_bytes(Context& c) {
    if(!c.allowed())return false;
    __try {
        if(bytes(c,0x4e3270,"\x55\x8b\xec\x6a\xff\x68\xce\xc9\x94\x00",10))return true;
        const auto h=GetModuleHandleW(L"custom-animation-core.dll");
        return h&&kja_run_generation_native::qualified_hooks(h);
    }__except(EXCEPTION_EXECUTE_HANDLER){c.faulted=true;return false;}
}
inline bool gob_bytes(Context& c) {
    return table_bytes(c)&&
        bytes(c,0x7747d0,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\xfc",10)&&
        bytes(c,0x774849,"\xc2\x08\x00",3)&&
        bytes(c,0x99ee14,"\x80\x51\x76\x00",4)&&
        bytes(c,0x99eeac,"\xd0\x47\x77\x00",4)&&
        bytes(c,0x462320,"\x55\x8b\xec\x6a\xff\x68\x5b\xa1\x94\x00",10)&&
        bytes(c,0x4626cf,"\xc3",1)&&
        bytes(c,0x461670,"\x55\x8b\xec\x6a\xff\x68\xac\xa0\x94\x00",10)&&
        bytes(c,0x461892,"\xc2\x0c\x00",3)&&
        bytes(c,0x46d440,"\x55\x8b\xec\x83\xec\x08\x89\x4d\xf8\x8b",10)&&
        bytes(c,0x46d463,"\xc2\x04\x00",3)&&
        bytes(c,0x459d00,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x4d\xfc",10)&&
        bytes(c,0x459d29,"\xc2\x04\x00",3)&&
        gob_play_bytes(c)&&
        bytes(c,0x4e3a15,"\xc2\x10\x00",3)&&
        bytes(c,0x4e3a20,"\x55\x8b\xec\x83\xec\x14\x89\x4d\xec\xc7",10)&&
        bytes(c,0x4e3b48,"\xc2\x0c\x00",3)&&
        bytes(c,0x4587f0,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\x08",10)&&
        bytes(c,0x458830,"\xc2\x04\x00",3)&&
        bytes(c,0x98b5cc,"\x00\x9d\x45\x00",4)&&
        bytes(c,0x98b5e4,"\x70\x32\x4e\x00",4)&&
        bytes(c,0x98b618,"\x40\xd4\x46\x00\x70\x16\x46\x00",8)&&
        bytes(c,0x98b6d8,"\xf0\x87\x45\x00",4);
}
// This implements all native Gob calls. Parent identity and framing come only
// from the owner of PreviewContext; no retained creature pointer or new hook.
class GobOps {
    Context& c_;
    const kja_saber01::StockTemplates& stock_;
    PreviewOwner& owner_;
    bool cleanup_gate() const {
        return c_.exact&&c_.thread&&c_.thread==GetCurrentThreadId()&&
            GetModuleHandleW(nullptr)==reinterpret_cast<HMODULE>(0x400000);
    }
    static bool vtable(uintptr_t gob) {return gob&&*reinterpret_cast<uintptr_t*>(gob)==0x98b5cc;}
    bool cleanup(uintptr_t gob,unsigned phase) noexcept {
        if(!cleanup_gate())return false;
        Context cleanup_context=c_;cleanup_context.enabled=true;cleanup_context.faulted=false;
        if(!gob_bytes(cleanup_context))return false;
        __try {
            if(!vtable(gob))return false;
            if(phase==0)reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uintptr_t,const char*,int)>(0x461670)(gob,0,nullptr,0);
            else if(phase==1)reinterpret_cast<int(__thiscall*)(uintptr_t,uintptr_t)>(0x46d440)(gob,0);
            else reinterpret_cast<void*(__thiscall*)(uintptr_t,unsigned)>(0x459d00)(gob,1);
            return true;
        }__except(EXCEPTION_EXECUTE_HANDLER){c_.faulted=true;return false;}
    }
public:
    GobOps(Context& c,const kja_saber01::StockTemplates& stock,PreviewOwner& owner):c_(c),stock_(stock),owner_(owner){}
    bool resolve(const kja_chargen_choices::PreviewContext& ctx,kja_saber01::PreviewParent& p) {
        p={};if(!ctx.body||!owner_.before_rebuild_qualified||!owner_.resolve||!gob_bytes(c_))return false;
        __try {
            PreviewCreature who{};
            if(!owner_.resolve(owner_.host,ctx,who)||!who.creature||!who.generation)return false;
            if(*reinterpret_cast<uintptr_t*>(who.creature)!=0x99ee14)return false;
            // selector FF, updatePending=0: read only; never apply a deferred appearance.
            p.gob=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,unsigned,int)>(0x7747d0)(who.creature,0xff,0);
            if(!vtable(p.gob))return false;
            p.scene=*reinterpret_cast<uintptr_t*>(p.gob+0x94);
            p.identity={ctx.session_epoch,who.generation,uint32_t(who.creature),p.gob,p.scene};
            return p.scene!=0;
        }__except(EXCEPTION_EXECUTE_HANDLER){c_.faulted=true;return false;}
    }
    bool model(const kja_saber01::Resolved& design,kja_saber01::PreviewModel& out) {
        out={};if(!gob_bytes(c_)||design.converted)return false; // Native fallback until accepted producer binding
        if(!stock_.lookup(design.family,design.colour,out.model,[this](const char* n,uint16_t t){return native_exists(c_,n,t);},true))return false;
        // Read the effective animation name (powered idle id 0x129), respecting
        // Override. This uses the already-qualified C2DA API, not item powering.
        TableStorage table;bool made=false,ok=false;
        if(construct(c_,table,"animations",made)&&decode(c_,table)) {
            char name[256]{};
            if(cell_raw(c_,table,0x129,"name",name)) {
                const size_t n=strnlen(name,sizeof name);
                if(n&&n<sizeof out.animation&&std::strcmp(name,"****")!=0){std::memcpy(out.animation,name,n+1);ok=true;}
            }
        }
        if(made&&!kja_saber01_native::destroy(c_,table))ok=false;
        return ok&&!c_.faulted;
    }
    uintptr_t create(const kja_saber01::PreviewModel& model) {
        if(!gob_bytes(c_))return 0;
        __try {return reinterpret_cast<uintptr_t(__cdecl*)(const char*,const char*,int,int)>(0x462320)(model.model,"kja_sbr_preview",0,0);}
        __except(EXCEPTION_EXECUTE_HANDLER){c_.faulted=true;return 0;}
    }
    bool attach(uintptr_t gob,const kja_saber01::PreviewParent& p,const char* hook) {
        if(!gob_bytes(c_))return false;
        __try {
            if(!vtable(gob)||!vtable(p.gob))return false;
            if(!reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,const char*)>(0x4587f0)(p.gob,hook))return false;
            const auto behaviour=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uintptr_t,const char*,int)>(0x461670)(gob,p.gob,hook,0);
            if(!behaviour)return false;
            return reinterpret_cast<int(__thiscall*)(uintptr_t,uintptr_t)>(0x46d440)(gob,p.scene)!=0;
        }__except(EXCEPTION_EXECUTE_HANDLER){c_.faulted=true;return false;}
    }
    bool light(uintptr_t gob,const kja_saber01::PreviewModel& model) {
        if(!gob_bytes(c_))return false;
        __try {
            if(!vtable(gob)||!model.animation[0])return false;
            reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,float,unsigned,float)>(0x4e3270)(gob,model.animation,1.0f,0,0.0f);
            // A nonempty run is necessary, but lit pixels remain Claude's live gate.
            return reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,const char*,float*,float*)>(0x4e3a20)(gob,model.animation,nullptr,nullptr)!=0;
        }__except(EXCEPTION_EXECUTE_HANDLER){c_.faulted=true;return false;}
    }
    bool detach(uintptr_t g) noexcept {return cleanup(g,0);}
    bool remove(uintptr_t g) noexcept {return cleanup(g,1);}
    bool destroy(uintptr_t g) noexcept {return cleanup(g,2);}
};
using NativePreviewIO=kja_saber01::GobPreviewIO<GobOps>;
} // namespace kja_saber01_native
#endif
