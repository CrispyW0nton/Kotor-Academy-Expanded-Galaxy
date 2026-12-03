#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <limits>

namespace switch06 {
constexpr std::uint32_t magic=0x3653574b, abi=1;
using Digest=std::array<unsigned char,32>;
struct Identity {
    std::uint32_t pid=0;std::uint64_t birth=0;
    bool valid()const{return pid&&birth;}
    bool operator==(const Identity& b)const{return pid==b.pid&&birth==b.birth;}
};
inline bool equal(const Digest&a,const Digest&b){unsigned n=0;for(unsigned i=0;i<32;++i)n|=a[i]^b[i];return n==0;}
inline bool nonzero(const Digest& a){unsigned n=0;for(auto v:a)n|=v;return n!=0;}
// Every SWITCHIDLE01 term is distinct. No foreground term is erased.
enum Safety:std::uint32_t {
    enabled=1u,exact=2u,ui=4u,attached=8u,main_menu=16u,sole_panel=32u,
    top_focus=64u,foreground=128u,module_absent=256u,transition_idle=512u,
    save_idle=1024u,not_retiring=2048u,not_quit=4096u
};
constexpr std::uint32_t structural=enabled|exact|ui|attached|main_menu|sole_panel|
    top_focus|module_absent|transition_idle|save_idle|not_retiring|not_quit;
inline bool active_idle(std::uint32_t s){return (s&(structural|foreground))==(structural|foreground);}
inline bool hidden_idle(std::uint32_t s){return (s&structural)==structural&&!(s&foreground);}
enum class Mode:std::uint32_t{ordinary,warming,parked,activating,active,closing,fault};
enum class Op:std::uint32_t{status=1,close=2,park=3,activate=4,prepare=5,commit=6,cancel=7};
enum class Action:std::uint32_t{none,new_game,load_game};
struct Grant {
    Identity issuer{},child{};std::uint64_t issued=0,expires=0;
    Digest secret{},exe{},manifest{},challenge{};
};
class OneShot {
    bool spent_=false;
public:
    bool take(const Grant& g,const Grant& expected,Identity server,Identity self,std::uint64_t now){
        if(spent_||!server.valid()||!self.valid()||server==self||
           !(g.issuer==server)||!(g.child==self)||!(g.issuer==expected.issuer)||!(g.child==expected.child)||
           g.issued!=expected.issued||g.expires!=expected.expires||g.expires<=g.issued||
           g.expires-g.issued>30000||now<g.issued||now>=g.expires||!nonzero(g.secret)||
           !nonzero(g.exe)||!nonzero(g.manifest)||!nonzero(g.challenge)||
           !equal(g.secret,expected.secret)||!equal(g.exe,expected.exe)||
           !equal(g.manifest,expected.manifest)||!equal(g.challenge,expected.challenge))return false;
        spent_=true;return true;
    }
    bool spent()const{return spent_;}
};
struct HiddenProof {
    std::uint32_t safety=0;bool own_window=false,invisible=false,silent=false,peer_absent=false,frame_gated=false;
    bool good()const{return hidden_idle(safety)&&own_window&&invisible&&silent&&peer_absent&&frame_gated;}
};
class Clock {
    std::uint64_t start_=0,removed_=0;bool paused_=false;
public:
    bool pause(std::uint64_t now){if(paused_)return false;start_=now;paused_=true;return true;}
    bool resume(std::uint64_t now){
        if(!paused_||now<start_||removed_>std::numeric_limits<std::uint64_t>::max()-(now-start_))return false;
        removed_+=now-start_;paused_=false;return true;
    }
    std::uint64_t value(std::uint64_t now)const{
        const auto v=paused_?start_:now;return v>=removed_?v-removed_:0;
    }
    bool paused()const{return paused_;}
};
class Once {
    std::uint64_t pending_=0,high_=0;Action action_=Action::none;
public:
    bool prepare(std::uint64_t seq,Action a){
        if(!seq||seq<=high_||pending_||a==Action::none)return false;
        pending_=seq;action_=a;return true;
    }
    bool cancel(std::uint64_t seq){
        if(!seq||seq!=pending_)return false;high_=seq;pending_=0;action_=Action::none;return true;
    }
    template<class Call>bool commit(std::uint64_t seq,Action a,bool authenticated,
                                   std::uint32_t safety,bool own_tab,Call call){
        if(!authenticated||!active_idle(safety)||!own_tab||seq!=pending_||seq<=high_||a!=action_)return false;
        high_=seq;pending_=0;action_=Action::none;call(a);return true;
    }
    std::uint64_t consumed()const{return high_;}
};
// No transfer while a peer still holds the previous generation.
class Lease {
    Identity holder_{};std::uint64_t generation_=0;
public:
    bool acquire(Identity who,std::uint64_t next,bool old_peer_exited,bool old_ipc_released){
        if(holder_.valid()||!who.valid()||!next||next<=generation_||!old_peer_exited||!old_ipc_released)return false;
        holder_=who;generation_=next;return true;
    }
    bool release(Identity who,std::uint64_t g,bool peer_exited,bool ipc_released){
        if(!(who==holder_)||g!=generation_||!peer_exited||!ipc_released)return false;
        holder_={};return true;
    }
    bool owns(Identity who,std::uint64_t g)const{return who.valid()&&who==holder_&&g==generation_;}
};
// Fixed shared ABI: no native pointer is transmitted over the process pipe.
#pragma pack(push,1)
struct IdWire{std::uint32_t pid;std::uint64_t birth;};
struct Hello{std::uint32_t magic_value,version,bytes;IdWire child;Digest secret,challenge;};
struct GrantWire{std::uint32_t magic_value,version,bytes;IdWire issuer,child;
    std::uint64_t issued,expires;Digest secret,exe,manifest,challenge;};
struct Command {
    std::uint32_t magic_value=magic,version=abi,bytes=sizeof(Command);
    Op op=Op::status;std::uint64_t seq=0,expires=0;Action action=Action::none;
    std::int32_t left=0,top=0,right=0,bottom=0;std::uint32_t dpi=0;
    std::uint16_t monitor[32]{};std::uint64_t lease_generation=0;
};
struct Status {
    std::uint32_t magic_value=magic,version=abi,bytes=sizeof(Status),code=0;
    Mode mode=Mode::ordinary;IdWire self{};std::uint32_t safety=0;
    std::uint32_t invisible=0,silent=0,peer_absent=0,gated=0;
    std::uint64_t seq=0,frames=0,blocked_audio=0,blocked_movies=0,blocked_input=0;
};
struct BootContext {
    std::uint32_t magic_value=magic,version=abi,bytes=sizeof(BootContext),campaign=0;
    std::uint32_t issuer_handle=0,log_handle=0;unsigned char entry_jump[5]{};IdWire issuer{},child{};
    std::uint64_t issued=0,expires=0;Digest secret{},exe{},manifest{},bridge{};
    Digest patcher{};
    std::uint16_t pipe[256]{},root[1024]{},manifest_path[1024]{},patcher_path[1024]{};
};
struct StartSpec {
    std::uint32_t magic_value=magic,version=abi,bytes=sizeof(StartSpec),evidence=0;
    std::uint32_t campaign=0,parent_handle=0,visible_handle=0;
    IdWire parent{},visible{};
    Digest exe{},early{},patcher{},manifest{},bridge{};
    std::uint16_t root[1024]{},early_path[1024]{},patcher_path[1024]{},manifest_path[1024]{},bridge_path[1024]{};
};
#pragma pack(pop)
constexpr unsigned required_e1_evidence=0xff; // see launcher Admission, never synthesized by the bridge.
inline Identity identity(IdWire i){return {i.pid,i.birth};}
inline IdWire wire(Identity i){return {i.pid,i.birth};}
inline bool valid_command(const Command& c,std::uint64_t now){
    return c.magic_value==magic&&c.version==abi&&c.bytes==sizeof(c)&&
        c.op>=Op::status&&c.op<=Op::cancel&&c.expires>now&&c.expires-now<=5000&&
        (c.op==Op::status||c.op==Op::close||c.seq!=0);
}
inline Grant grant(const GrantWire& g){
    return {identity(g.issuer),identity(g.child),g.issued,g.expires,g.secret,g.exe,g.manifest,g.challenge};
}
} // namespace switch06
