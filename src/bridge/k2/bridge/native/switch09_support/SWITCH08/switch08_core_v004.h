#pragma once
#include "../SWITCH06/switch06_core_v001.h"
#include <array>
#include <cstdint>
#include <limits>

// The exact same transaction is used by the native pair supervisor and fixtures.
// This file owns ordering, never native windows, processes, save files or hooks.
namespace switch08 {
using switch06::Identity;using switch06::Action;
enum class Side:std::uint32_t {none=0,k1=1,k2=2};
inline Side other(Side s){return s==Side::k1?Side::k2:s==Side::k2?Side::k1:Side::none;}
inline unsigned index(Side s){return s==Side::k1?0u:1u;}
enum class Boundary:std::uint32_t {
    admitted,enrolled,promotion,prepared,source_parked,writers_released,
    generation_transferred,target_activated,target_observed,commit_intent,
    committed,action_consumed,action_returned,complete,count
};
inline const char* name(Boundary b){
    static const char* const names[]={"ADMITTED","ENROLLED","PROMOTION","PREPARED","SOURCE_PARKED",
        "WRITERS_RELEASED","GENERATION_TRANSFERRED","TARGET_ACTIVATED","TARGET_OBSERVED","COMMIT_INTENT",
        "COMMITTED","ACTION_CONSUMED","ACTION_RETURNED","COMPLETE"};
    return unsigned(b)<unsigned(Boundary::count)?names[unsigned(b)]:"INVALID";
}
struct Admission {
    Identity session{},source{},target{};
    bool keeper=false,k1_record=false,manifests=false,cloud=false,renderer=false,
        windowed=false,pending_clear=false,memory=false,source_pinned=false,target_pinned=false;
    bool good()const{
        return session.valid()&&source.valid()&&target.valid()&&session.pid!=source.pid&&session.pid!=target.pid&&source.pid!=target.pid&&!(session==source)&&!(session==target)&&!(source==target)&&
            keeper&&k1_record&&manifests&&cloud&&renderer&&windowed&&pending_clear&&memory&&source_pinned&&target_pinned;
    }
};
struct Proof {
    Identity id{};std::uint64_t generation=0,seq=0;std::uint32_t safety=0;
    bool hidden=false,silent=false,gated=false,peer_exited=false,ipc_released=false,
        renderer=false,own_tab=false,foreground=false,alive=false,action_ui=false;
    bool active(Identity expected,std::uint64_t g)const{
        return alive&&id==expected&&generation==g&&switch06::active_idle(safety)&&
            !hidden&&!gated&&foreground&&renderer&&own_tab;
    }
    bool working(Identity expected,std::uint64_t g)const{
        return active(expected,g)||(alive&&id==expected&&generation==g&&!hidden&&!gated&&foreground&&renderer&&own_tab&&action_ui);
    }
    bool parked(Identity expected,std::uint64_t g)const{
        return alive&&id==expected&&generation==g&&switch06::hidden_idle(safety)&&hidden&&silent&&gated&&
            peer_exited&&ipc_released&&!foreground;
    }
};
struct Record {
    std::uint64_t session=0,sequence=0,generation=1,consumed=0;
    Side committed=Side::k2,source=Side::none,target=Side::none;
    Boundary boundary=Boundary::admitted;Action action=Action::none;
    bool quit=false,action_uncertain=false;
};
enum class Result {ok,refused,source_restored,target_committed,clean_exit,recovery_required};

// Implementations must return their actual observations. Missing ports are a refusal.
struct Ports {
    virtual ~Ports()=default;
    virtual std::uint64_t now()=0;
    virtual bool checkpoint(Boundary,const Record&)=0;
    virtual bool enroll(const Admission&)=0;
    virtual bool promote_lifetime()=0;
    virtual Proof status(Side)=0;
    virtual bool prepare(Side,std::uint64_t,Action,std::uint64_t)=0;
    virtual bool park(Side,std::uint64_t,std::uint64_t)=0;
    virtual bool release(Side,std::uint64_t,std::uint64_t)=0;
    virtual bool transfer(Side,std::uint64_t,std::uint64_t)=0;
    virtual bool activate(Side,std::uint64_t,std::uint64_t,std::uint64_t)=0;
    virtual bool commit_record(const Record&)=0;
    virtual bool read_record(Record&)=0;
    virtual bool consume(Side,std::uint64_t,Action)=0;
    virtual bool action(Side,std::uint64_t,Action,std::uint64_t)=0;
    virtual bool cancel(Side,std::uint64_t)=0;
    // Fence means observed hidden+silent+all writers released, or exact handle signalled.
    virtual bool fence(Side,std::uint64_t)=0;
    virtual bool alive(Side)=0;
    virtual bool resume(Side,std::uint64_t,std::uint64_t)=0;
    virtual bool clean_exit(Side,std::uint64_t)=0;
    virtual void log(const char*,const Record&)=0;
};
class Transaction {
    Admission admission_;Ports& p_;Record record_;bool enrolled_=false,busy_=false;
    Identity id(Side s)const{return s==Side::k2?admission_.source:admission_.target;}
    bool step(Boundary b){record_.boundary=b;p_.log(name(b),record_);return p_.checkpoint(b,record_);}
    bool in_time(std::uint64_t end){return p_.now()<end;}
    std::uint64_t deadline(std::uint64_t delta){
        const auto t=p_.now();return t>std::numeric_limits<std::uint64_t>::max()-delta?0:t+delta;
    }
    Result exit_both(){
        const auto end=deadline(15000);
        const bool a=!p_.alive(Side::k1)||p_.clean_exit(Side::k1,end);
        const bool b=!p_.alive(Side::k2)||p_.clean_exit(Side::k2,end);
        p_.log(a&&b?"CLEAN_EXIT_SAVES_UNTOUCHED":"RECOVERY_REQUIRED",record_);
        return a&&b?Result::clean_exit:Result::recovery_required;
    }
    Result recover(){
        // Re-read shared truth even if a write returned false or its ACK was lost.
        if(unsigned(record_.boundary)>=unsigned(Boundary::commit_intent)){
            Record observed;if(!p_.read_record(observed)||observed.session!=record_.session||
                observed.sequence!=record_.sequence)return exit_both();
            if(observed.committed==record_.target){record_.committed=observed.committed;record_.generation=observed.generation;}
        }
        // A durable commit may precede a lost ACK. Never replay, and never resume its old source.
        if(record_.committed==record_.target){
            p_.log("COMMIT_ACK_UNCERTAIN_NO_REPLAY",record_);
            const auto proof=p_.status(record_.target);
            if(proof.working(id(record_.target),record_.generation))return Result::target_committed;
            return exit_both();
        }
        const auto end=deadline(750);
        if(!p_.fence(record_.target,end)||!in_time(end)){
            p_.log("TARGET_FENCE_FAILED_NO_SOURCE_RESUME",record_);return exit_both();
        }
        p_.cancel(record_.target,record_.sequence);
        if(!p_.alive(record_.source))return exit_both();
        // An original foreground source may not have changed at all.
        auto q=p_.status(record_.source);
        if(q.active(id(record_.source),record_.generation)){
            p_.log("ORIGIN_UNCHANGED",record_);return Result::source_restored;
        }
        if(record_.generation==std::numeric_limits<std::uint64_t>::max())return exit_both();
        ++record_.generation;
        const auto resume_end=deadline(1000);
        if(!p_.resume(record_.source,record_.generation,resume_end)||!in_time(resume_end)||
           !p_.status(record_.source).active(id(record_.source),record_.generation))return exit_both();
        record_.committed=record_.source;
        if(!p_.commit_record(record_))return exit_both();
        p_.log("ORIGIN_RESTORED_AFTER_TARGET_FENCE",record_);return Result::source_restored;
    }
public:
    Transaction(Admission admission,Ports& ports,std::uint64_t session):admission_(admission),p_(ports){record_.session=session;}
    const Record& record()const{return record_;}
    Result bind(){
        if(enrolled_||!record_.session||!admission_.good())return Result::refused;
        if(!step(Boundary::admitted)||!p_.enroll(admission_)||!step(Boundary::enrolled))return Result::refused;
        // Promotion is last: the exact native peers must already own crash recovery.
        if(!p_.promote_lifetime()||!step(Boundary::promotion))return Result::refused;
        enrolled_=true;return Result::ok;
    }
    Result switch_to(Side target,Action action,std::uint64_t sequence){
        if(!enrolled_||busy_||record_.quit||target==Side::none||target==record_.committed||
           !sequence||sequence<=record_.sequence||unsigned(action)>unsigned(Action::load_game)||
           record_.generation==std::numeric_limits<std::uint64_t>::max())return Result::refused;
        record_.source=record_.committed;record_.target=target;record_.sequence=sequence;record_.action=action;
        if(!p_.status(record_.source).active(id(record_.source),record_.generation))return Result::refused;
        const auto hidden=p_.status(target);
        if(!(hidden.id==id(target))||!hidden.alive||!hidden.hidden||!hidden.silent||!hidden.gated||!hidden.own_tab||
           !switch06::hidden_idle(hidden.safety)||!hidden.peer_exited||!hidden.ipc_released)return Result::refused;
        busy_=true;
        auto failed=[&](){auto r=recover();busy_=false;return r;};
        auto end=deadline(1500);
        if(!p_.prepare(target,sequence,action,end)||!in_time(end)||!step(Boundary::prepared))return failed();
        end=deadline(750);
        if(!p_.park(record_.source,sequence,end)||!in_time(end)||!step(Boundary::source_parked))return failed();
        if(!p_.release(record_.source,record_.generation,end)||!in_time(end)||
           !p_.status(record_.source).parked(id(record_.source),record_.generation)||!step(Boundary::writers_released))return failed();
        ++record_.generation;
        if(!p_.transfer(target,record_.generation,end)||!in_time(end)||!step(Boundary::generation_transferred))return failed();
        end=deadline(2000);
        if(!p_.activate(target,sequence,record_.generation,end)||!in_time(end)||!step(Boundary::target_activated)||
           !p_.status(target).active(id(target),record_.generation)||!step(Boundary::target_observed))return failed();
        end=deadline(750);
        if(!step(Boundary::commit_intent))return failed();
        Record committed=record_;committed.committed=target;committed.boundary=Boundary::committed;
        if(!p_.commit_record(committed))return failed();
        // Observe a successful write before testing the ACK deadline.
        record_=committed;
        if(!in_time(end))return failed();
        if(!step(Boundary::committed))return failed();
        if(action!=Action::none){
            if(!p_.consume(target,sequence,action))return failed();
            record_.consumed=sequence;record_.action_uncertain=true;
            if(!step(Boundary::action_consumed))return failed();
            const auto action_end=deadline(30000);
            if(!p_.action(target,sequence,action,action_end)||!in_time(action_end))return failed();
            record_.action_uncertain=false;
            if(!step(Boundary::action_returned))return failed();
        }
        if(!step(Boundary::complete))return failed();
        busy_=false;return Result::ok;
    }
    Result quit(Side origin,Identity who,std::uint64_t generation,bool confirmed_native){
        if(!enrolled_||record_.quit||!confirmed_native||origin!=record_.committed||!(who==id(origin))||generation!=record_.generation)
            return Result::refused;
        record_.quit=true;p_.log("QUIT_INTENT_AUTHENTICATED",record_);
        if(!p_.commit_record(record_))return exit_both();
        return exit_both();
    }
};

// Duplicate native activation events are swallowed after acceptance, even during recovery.
class OfferLedger {
    std::uint64_t high_=0,pending_=0;Side target_=Side::none;Action action_=Action::none;
public:
    bool offer(std::uint64_t seq,Side target,Action action,bool bound,bool safe){
        if(!bound)return false;
        if(pending_||seq<=high_)return true;
        if(!safe||!seq||target==Side::none||unsigned(action)>unsigned(Action::load_game))return false;
        pending_=seq;target_=target;action_=action;return true;
    }
    bool take(std::uint64_t& seq,Side& target,Action& action){
        if(!pending_)return false;seq=pending_;target=target_;action=action_;high_=pending_;pending_=0;return true;
    }
};
}
