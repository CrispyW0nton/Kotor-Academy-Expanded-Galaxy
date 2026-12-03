#pragma once
// M17 single final/release owner. Bounded value ledger; no native calls or hooks.
// Native capture/lookup and the five installed seams are supplied by the bridge.
#include "headdispatch_api_proposal_HEADMODEL01_v002.h"
#include <array>
#include <cstring>
#include <cstdint>
namespace kja_headdispatch_owner {
namespace D=kja_headdispatch_proposal;
struct HeadPolicy {bool active=false,overrides=false,closing=false;uint16_t appearance=0xffff;uint8_t sex=0xff;uint64_t generation=0;};
struct Snapshot {uint32_t actor=0;uintptr_t head=0;uint64_t location=0;uint16_t appearance=0xffff;uint8_t sex=0xff;uint32_t head_item=0x7f000000u;D::ResRef model{};HeadPolicy policy{};};
inline uint16_t policy_row(const Snapshot& s)noexcept{return s.policy.active?(s.policy.overrides?s.policy.appearance:uint16_t(0xffff)):s.appearance;}
inline uint8_t policy_sex(const Snapshot& s)noexcept{return s.policy.active&&s.policy.overrides?s.policy.sex:s.sex;}
inline bool same_policy(const HeadPolicy& a,const HeadPolicy& b)noexcept{return a.active==b.active&&a.overrides==b.overrides&&a.appearance==b.appearance&&a.sex==b.sex&&a.generation==b.generation;} // Closing is read-only status; retain existing children until native unload.

struct Services {void* context=nullptr;bool(*on_thread)(void*)noexcept=nullptr;
 bool(*capture)(void*,uintptr_t,D::Provenance,Snapshot&)noexcept=nullptr;
 bool(*lookup)(void*,uint32_t,D::Provenance,Snapshot&)noexcept=nullptr;
 bool(*interested)(void*,uint16_t)noexcept=nullptr;bool(*interested_snapshot)(void*,const Snapshot&)noexcept=nullptr;
 bool(*resolver_current)(void*,const D::ResolveEvent&)noexcept=nullptr; // Missing native seam: default null.
};
inline bool model_valid(const D::ResRef& ref){bool text=false,ended=false;for(char c:ref.bytes){if(!c){ended=true;continue;}if(ended||!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'))return false;text=true;}return text;}
inline bool same_model(const D::ResRef& a,const D::ResRef& b){return std::memcmp(a.bytes,b.bytes,16)==0;}
inline bool valid(const Snapshot& s,D::Provenance path=D::Provenance::unknown){return s.actor&&(s.actor!=0x7f000000u||path==D::Provenance::preview_bit0)&&s.head&&s.location&&s.appearance!=0xffff&&policy_sex(s)<=1&&model_valid(s.model);}
struct InvocationServices {void* context=nullptr;bool(*on_thread)(void*)noexcept=nullptr;bool(*current)(void*,const D::InvocationObservation&)noexcept=nullptr;};
class Owner {
 struct Scope {bool live=false;uint64_t location=0,epoch=0;D::Provenance path=D::Provenance::unknown;unsigned references=0;};
 struct Record {bool live=false;Snapshot snapshot{};D::Identity identity{};D::Provenance path=D::Provenance::unknown;uint16_t appearance=0xffff;unsigned scope=0;uint64_t serial=0;};
 InvocationServices invocation_io_{};bool invocation_configured_=false,invocation_ready_=false;uint64_t invocation_serial_=0;
 Services io_{};std::array<Scope,64> scopes_{};std::array<Record,256> records_{};D::Subscriber subscriber_{};
 D::Subscriber hair_observer_{};bool observer_ready_=false,observer_subscribed_=false,observing_=false,observer_faulted_=false;uint64_t observer_serial_=0;
 uint64_t sequence_=0,generation_=0,area_=0;bool configured_=false,final_ready_=false,release_ready_=false,subscribed_=false,emitting_=false,draining_=false,faulted_=false;
 bool thread()const{return configured_&&io_.on_thread&&io_.on_thread(io_.context);}
 Record* record(uint32_t actor){for(auto& r:records_)if(r.live&&r.identity.creature_id==actor)return &r;return nullptr;}
 const Record* record(uint32_t actor)const{for(const auto& r:records_)if(r.live&&r.identity.creature_id==actor)return &r;return nullptr;}
 uint64_t next(uint64_t& n){if(n==~uint64_t(0)){faulted_=true;return 0;}return ++n;}
 void release(Record& r,D::ReleaseReason why){
  if(!r.live)return;const D::ReleaseEvent event{r.identity,next(sequence_),why};const auto slot=r.scope;r.live=false;
  if(slot<scopes_.size()&&scopes_[slot].live&&scopes_[slot].references){if(!--scopes_[slot].references)scopes_[slot]={};}
  ++count.releases; // Withdraw identity before external cleanup can reenter.
  if(event.serial&&subscribed_&&subscriber_.before_release)subscriber_.before_release(subscriber_.context,event);
 }
 static bool observe_invocation_api(void* self,const D::InvocationObservation& e){return static_cast<Owner*>(self)->observe_invocation(e);}
 static bool observe(void* self,const D::ResolveEvent& e){return static_cast<Owner*>(self)->observe_resolver(e);}
 static void observer_fault(void* self)noexcept{static_cast<Owner*>(self)->abort_observer();}
 static bool sub(void* self,const D::Subscriber& s){return static_cast<Owner*>(self)->subscribe(s);}
 static bool unsub(void* self,D::Consumer c){return static_cast<Owner*>(self)->unsubscribe(c);}
public:
 struct Counters {uint64_t finals=0,releases=0,refused=0,late_releases=0,capacity=0,reentrant=0,exceptions=0,observed=0,observer_refused=0,observer_reentrant=0,observer_faults=0;};Counters count{};
 Owner()=default;Owner(const Owner&)=delete;Owner& operator=(const Owner&)=delete;
 bool configure(const Services& services){if(configured_||subscribed_||observer_subscribed_||!services.on_thread||!services.capture||!services.lookup||!services.interested||!services.on_thread(services.context))return false;io_=services;configured_=true;return true;}
 // Call only after exact loaded bytes and all five native hooks are admitted.
 // These are capabilities from that installer, not an INI bypass or art approval.
 bool qualify(bool final_seam,bool release_seams){if(!thread()||subscribed_||emitting_||draining_||faulted_)return false;final_ready_=final_seam;release_ready_=release_seams;return final_ready_&&release_ready_;}
 bool qualify_resolver_observer(bool owned_invocation){if(!thread()||observer_subscribed_||observing_||observer_faulted_||faulted_||!io_.resolver_current)return false;observer_ready_=owned_invocation;return observer_ready_;}
 bool configure_invocation(const InvocationServices& services){if(invocation_configured_||observer_subscribed_||!services.on_thread||!services.current||!services.on_thread(services.context))return false;invocation_io_=services;invocation_configured_=true;return true;}
 bool invocation_thread()const{return invocation_configured_&&invocation_io_.on_thread&&invocation_io_.on_thread(invocation_io_.context);}
 bool qualify_invocation_observer(bool owned){if(!invocation_thread()||observer_subscribed_||observing_||(owned&&(observer_faulted_||faulted_)))return false;invocation_ready_=owned;return true;}
 void abort_invocation()noexcept{invocation_ready_=false;abort_observer();}
 bool observe_invocation(const D::InvocationObservation& e){
  if(observing_){++count.observer_reentrant;return false;}
  if(!invocation_thread()||!invocation_ready_||!observer_subscribed_||!hair_observer_.observe_invocation||observer_faulted_||faulted_||!e.serial||e.serial<=invocation_serial_||!e.native_thread||e.site_rva!=0x45b50a||e.resume_rva!=0x45b50f||e.call_slot!=0x78||e.origin!=D::InvocationOrigin::retained_s1_unclassified||!D::anonymous(e)||!invocation_io_.current(invocation_io_.context,e)){++count.observer_refused;return false;}
  struct Guard{bool& flag;Guard(bool& f):flag(f){flag=true;}~Guard(){flag=false;}}guard(observing_);invocation_serial_=e.serial;D::InvocationObservation copy=e;
  try{hair_observer_.observe_invocation(hair_observer_.context,copy);++count.observed;return true;}catch(...){abort_invocation();return false;}
 }
 void abort_observer()noexcept{observer_faulted_=true;observer_ready_=false;observing_=false;++count.observer_faults;}
 bool observe_resolver(const D::ResolveEvent& e){
  if(observing_){++count.observer_reentrant;return false;}
  if(!thread()||!observer_ready_||!observer_subscribed_||!hair_observer_.observe_resolve||observer_faulted_||faulted_||!D::valid(e.identity)||!D::known(e.provenance)||!e.serial||e.serial<=observer_serial_||e.appearance==0xffff||e.descriptor_head!=0xff||!io_.resolver_current){++count.observer_refused;return false;}
  bool ended=false,text=false;for(unsigned char c:e.native_model.bytes){if(!c){ended=true;continue;}if(ended||!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_')){++count.observer_refused;return false;}text=true;}
  if(!text||!io_.resolver_current(io_.context,e)){++count.observer_refused;return false;}
  struct Guard{bool& value;explicit Guard(bool& v):value(v){value=true;}~Guard(){value=false;}} guard(observing_);
  observer_serial_=e.serial;D::ResolveEvent copy=e;
  try{hair_observer_.observe_resolve(hair_observer_.context,copy);++count.observed;return true;}catch(...){abort_observer();return false;}
 }
 D::OwnerAPI api(){D::OwnerAPI a;a.owner=this;a.subscribe=sub;a.unsubscribe=unsub;a.final_fe_qualified=final_ready_&&!faulted_;a.release_qualified=release_ready_&&!faulted_;
  // No model override detour, so HEADMODEL's resolver/recovery claims stay false.
  a.resolver_qualified=false;a.recovery_qualified=false;a.resolver_observer_qualified=observer_ready_&&!observer_faulted_&&!faulted_;a.observe_resolve=observe;a.observer_fault=observer_fault;a.invocation_observer_qualified=invocation_ready_&&!observer_faulted_&&!faulted_;a.observe_invocation=observe_invocation_api;return a;}
 bool subscribe(const D::Subscriber& s){
  if(s.consumer==D::Consumer::hair){
   const bool full=s.observe_resolve&&!s.observe_invocation&&thread()&&observer_ready_;
   const bool anonymous=s.observe_invocation&&!s.observe_resolve&&invocation_thread()&&invocation_ready_;
   if((!full&&!anonymous)||observer_faulted_||faulted_||observing_||draining_||!s.context||s.resolve||s.model_loaded||s.finalize_fe||s.after_final_fe||s.before_release)return false;
   if(observer_subscribed_)return hair_observer_.context==s.context&&hair_observer_.observe_resolve==s.observe_resolve&&hair_observer_.observe_invocation==s.observe_invocation;
   hair_observer_=s;observer_subscribed_=true;return true;
  }
  return false; // Final/release attachment consumer retired; numeric role 3 is rejected.
 }
 bool unsubscribe(D::Consumer consumer){
  if(consumer==D::Consumer::hair){if((!thread()&&!invocation_thread())||observing_||draining_)return false;hair_observer_={};observer_subscribed_=false;return true;}
  return false; // Only the unchanged HAIR observer can unsubscribe.
 }
 size_t size()const{size_t n=0;for(const auto& r:records_)n+=r.live;return n;}
 bool faulted()const{return faulted_;}
 bool identity(uint32_t actor,D::Identity& out)const noexcept{if(!thread()||faulted_)return false;const auto* r=record(actor);if(!r)return false;out=r->identity;return true;}
 bool resolve(const D::Identity& identity,Snapshot& fresh)const{
  if(!thread()||faulted_||!D::valid(identity))return false;const auto* r=record(identity.creature_id);if(!r||!D::same(r->identity,identity))return false;
  try{if(!io_.lookup(io_.context,identity.creature_id,r->path,fresh)||!valid(fresh,r->path))return false;}catch(...){return false;}
  return fresh.actor==r->snapshot.actor&&fresh.head==r->snapshot.head&&fresh.location==r->snapshot.location&&fresh.appearance==r->snapshot.appearance&&fresh.sex==r->snapshot.sex&&fresh.head_item==r->snapshot.head_item&&same_policy(fresh.policy,r->snapshot.policy)&&same_model(fresh.model,r->snapshot.model);
 }
 bool complete(uintptr_t creature,uint16_t appearance,int alignment,int tier,D::Provenance path,bool native_complete,bool headtex_enabled=false,bool headtex_row=false,bool logging=false){
  if(!thread()||faulted_||!subscribed_||!final_ready_||!release_ready_||!native_complete||!D::known(path)||appearance==0xffff||alignment<0||alignment>100||tier<0||tier>4){++count.refused;return false;}
  if(emitting_||draining_){++count.reentrant;return false;}
  struct Guard {bool& value;explicit Guard(bool& v):value(v){value=true;}~Guard(){value=false;}} guard(emitting_);
  try{
   Snapshot fresh;if(!io_.capture(io_.context,creature,path,fresh)||!valid(fresh,path)||fresh.appearance!=appearance){++count.refused;return false;}
   auto* old=record(fresh.actor);
   if(!(io_.interested_snapshot?io_.interested_snapshot(io_.context,fresh):io_.interested(io_.context,appearance))){if(old)release(*old,D::ReleaseReason::fe_unload);return false;}
   if(old&&(old->snapshot.head!=fresh.head||old->snapshot.location!=fresh.location||old->snapshot.sex!=fresh.sex||old->snapshot.head_item!=fresh.head_item||!same_policy(old->snapshot.policy,fresh.policy)||!same_model(old->snapshot.model,fresh.model)||old->path!=path)){
    // This may be an area transfer with a surviving head. Invalidate before
    // recreating fresh children; never dereference the old cached parent.
    release(*old,D::ReleaseReason::fe_unload);++count.late_releases;old=nullptr;
   }
   Record* r=old;
   if(!r){
    for(auto& free:records_)if(!free.live){r=&free;break;}if(!r){++count.capacity;return false;}
    unsigned scope=unsigned(scopes_.size());for(unsigned i=0;i<scopes_.size();++i)if(scopes_[i].live&&scopes_[i].location==fresh.location&&scopes_[i].path==path){scope=i;break;}
    if(scope==scopes_.size()){for(unsigned i=0;i<scopes_.size();++i)if(!scopes_[i].live){scope=i;break;}if(scope==scopes_.size()){++count.capacity;return false;}
     const auto epoch=next(area_);if(!epoch)return false;scopes_[scope]={true,fresh.location,epoch,path,0};}
    const auto gen=next(generation_);if(!gen)return false;
    *r={true,fresh,{fresh.actor,scopes_[scope].epoch,gen},path,appearance,scope,0};++scopes_[scope].references;
   }
   r->snapshot=fresh;r->appearance=appearance;r->serial=next(sequence_);if(!r->serial)return false;
   D::FinalFE event;event.identity=r->identity;event.serial=r->serial;event.appearance=appearance;event.provenance=path;event.alignment=alignment;event.tier=tier;event.applied_model=fresh.model;event.native_complete=true;
   // No authenticated effective-image reader is claimed here. Scalp models have
   // their own authored atlas; callers must omit unknown-material collars.
   event.effective_ref_known=false;event.headtex_enabled=headtex_enabled;event.headtex_has_row=headtex_row;event.logging_enabled=logging;
   const auto identity=r->identity;const auto serial=r->serial;subscriber_.after_final_fe(subscriber_.context,event);
   r=record(identity.creature_id);if(!r||!D::same(r->identity,identity)||r->serial!=serial)return false;++count.finals;return true;
  }catch(...){++count.exceptions;faulted_=true;return false;}
 }
 void before_unload(uintptr_t gob,bool full)noexcept{
  if(!thread()||!gob||draining_)return;
  try{for(auto& r:records_)if(r.live&&r.snapshot.head==gob)release(r,full?D::ReleaseReason::full_unload:D::ReleaseReason::fe_unload);}catch(...){++count.exceptions;faulted_=true;}
 }
 void withdraw(uint32_t actor)noexcept{if(!thread()||emitting_||draining_)return;try{if(auto* r=record(actor))release(*r,D::ReleaseReason::fe_unload);}catch(...){faulted_=true;++count.exceptions;}}
 void preview_before_rebuild(uint32_t actor)noexcept{if(!thread())return;try{auto* r=record(actor);if(r&&r->path==D::Provenance::preview_bit0)release(*r,D::ReleaseReason::preview_before_rebuild);}catch(...){faulted_=true;++count.exceptions;}}
 void preview_leave()noexcept{if(!thread())return;try{for(auto& r:records_)if(r.live&&r.path==D::Provenance::preview_bit0)release(r,D::ReleaseReason::preview_leave);}catch(...){faulted_=true;++count.exceptions;}}
 void sweep()noexcept{if(!thread()||emitting_||draining_)return;try{for(auto& r:records_)if(r.live){Snapshot fresh;if(!resolve(r.identity,fresh))release(r,D::ReleaseReason::area_exit);}}catch(...){faulted_=true;++count.exceptions;}}
};
} // namespace kja_headdispatch_owner
