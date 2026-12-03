#pragma once
#include <cstdint>
#include <cstring>
namespace kja_fpload {
enum class Presence { unknown, absent, present };
// The installed resource index can rule out a bank before reading its payloads.
// A positive result or unavailable index grants no admission. Full byte checks follow.
template<class R,class Lookup>
const R* first_absent(const R* resources,unsigned count,Lookup lookup){
 for(unsigned i=0;i<count;++i){
  const R& r=resources[i];
  if(lookup(r.name,r.type)==Presence::absent)return &r;
 }
 return nullptr;
}
template<class Lookup>bool missing_model_pair(const char* alias,Lookup lookup){
 return lookup(alias,3008)==Presence::absent||lookup(alias,2002)==Presence::absent;
}
enum class Role{arms,right,left};
struct Asset{const char* logical;const char* alias;Role role;const char* mdl_hash;const char* mdx_hash;uint32_t mdl_size,mdx_size;};
inline bool same_name(const char*a,const char*b){if(!a||!b)return false;for(unsigned i=0;i<17;++i){auto x=a[i],y=b[i];if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return false;if(!x)return i>0;}return false;}
struct Demand{uintptr_t data=0,wrapper=0,resource=0;uint32_t size=0;uint16_t type=0;bool owned=false,attempted=false;};
struct Counters{uint32_t loads=0,cache=0;};
enum class Acquire{ok,rejected,fault};enum class State{empty,held,creating,ready,quarantined};
// No destructor invokes native APIs. The native scene owner releases ONLY after
// its exact successful RemoveModel/destructor call. Uncertain state retains all
// storage/leases and cannot retry a possibly completed decrement.
template<class Api>class Witness{
 Api& api_;State state_=State::empty;const Asset* asset_=nullptr;Demand mdl_{},mdx_{};uintptr_t view_=0,gob_=0,model_=0;int index_=0;
 bool source_rejected_=false;
 bool fault(){state_=State::quarantined;return false;}
 bool close_known(){bool ok=true;if(mdx_.owned&&!api_.release(mdx_))ok=false;if(mdl_.owned&&!api_.release(mdl_))ok=false;if(!ok)return fault();state_=State::empty;asset_=nullptr;return true;}
 bool rejected(){close_known();return false;}
public:
 explicit Witness(Api&a):api_(a){} Witness(const Witness&)=delete;Witness&operator=(const Witness&)=delete;
 bool source_rejected() const {return source_rejected_;}
 uintptr_t create(uintptr_t view,const Asset&asset){
  source_rejected_=false;
  if(state_!=State::empty||!view||!api_.admit())return 0;
  if(api_.cached(asset.alias))return 0; // no cached-name hash inference
  asset_=&asset;view_=view;index_=api_.count(view);if(index_<0||index_>2)return 0;
  state_=State::held;
  auto x=api_.acquire(asset,true,mdl_);if(x==Acquire::fault){fault();return 0;}if(x!=Acquire::ok){source_rejected_=true;rejected();return 0;}
  x=api_.acquire(asset,false,mdx_);if(x==Acquire::fault){fault();return 0;}if(x!=Acquire::ok){source_rejected_=true;rejected();return 0;}
  if(!api_.admit()||api_.cached(asset.alias)||!api_.source(mdl_)||!api_.source(mdx_)||api_.count(view)!=index_){rejected();return 0;}
  const auto before=api_.counters();if(before.loads==UINT32_MAX||before.cache==UINT32_MAX){rejected();return 0;}
  state_=State::creating;
  // From here even null return/fault is uncertain: native may have inserted a
  // model or added a partial Gob. Never free source demand underneath that work.
  gob_=api_.add(view,asset.alias);if(!gob_){fault();return 0;}
  const auto after=api_.counters();
  if(!api_.admit()||after.loads!=before.loads+1||after.cache!=before.cache+1||api_.count(view)!=index_+1||api_.get(view,index_)!=gob_){fault();return 0;}
  model_=api_.cached(asset.alias);
  if(!model_||!api_.model(gob_,model_,asset,mdx_)||!api_.source(mdl_)||!api_.source(mdx_)||!api_.hash(mdl_,asset.mdl_hash)||!api_.hash(mdx_,asset.mdx_hash)){fault();return 0;}
  state_=State::ready;return gob_;
 }
 bool healthy(){
  if(state_!=State::ready)return false;
  // Validate live owner/list before dereferencing Gob/model/reader. No model+48.
  if(!api_.admit()||api_.count(view_)<=index_||api_.get(view_,index_)!=gob_||api_.cached(asset_->alias)!=model_||!api_.source(mdl_)||!api_.source(mdx_)||!api_.model(gob_,model_,*asset_,mdx_))return fault();return true;
 }
 bool owner_destroyed(){
  if(state_!=State::ready)return state_==State::empty;
  // Exact native owner has already destroyed its Gob. Do not inspect its old
  // model/reader: the last model reference may have freed them and an MDX demand.
  view_=gob_=model_=0;state_=State::held;return close_known();
 }
 void quarantine(){fault();}State state()const{return state_;}uintptr_t gob()const{return state_==State::ready?gob_:0;}
 const Demand&mdl()const{return mdl_;}const Demand&mdx()const{return mdx_;}
};
}
