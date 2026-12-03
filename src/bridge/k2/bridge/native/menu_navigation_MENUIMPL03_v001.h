#pragma once
// Original Concept A presentation adapter over the unchanged MENUIMPL01
// campaign controller. Resolve the pinned include path in the merge build.
#include "menu_state_MENUIMPL01_v002.h"
#include "menu_layers_MENUIMPL03_v001.h"
#include "menu_profile_EGPROFILE01_v001.h"
#ifdef _WIN32
extern "C" __declspec(dllexport) DWORD __cdecl KJA_REPORTUPD01_OpenBugReport(unsigned campaign);
#endif
#include <array>
#include <thread>

namespace kja_menuimpl03 {
namespace policy=kja_menuimpl01;
enum class Item {k1,k2,new_game,load,options,movies,bug_report,quit};
struct NativeActions {
    virtual ~NativeActions()=default;
    virtual bool open_options()=0; // Existing KJA Options ownership retained.
    virtual bool open_movies()=0;
    virtual bool open_bug_report() {
#ifdef _WIN32
        return KJA_REPORTUPD01_OpenBugReport(0)==ERROR_SUCCESS;
#else
        return false; // portable fixture has no reporter process
#endif
    }
    virtual bool request_quit()=0; // Retain native confirmation.
};
class Navigation {
    policy::Controller& campaign_;NativeActions& native_;
    std::thread::id ui_=std::this_thread::get_id();
    Item focus_=Item::new_game;bool in_native_=false,dispatching_=false;
    bool thread_ok() const{return ui_==std::this_thread::get_id();}
public:
    Navigation(policy::Controller& campaign,NativeActions& native):campaign_(campaign),native_(native){}
    Item focus() const {return focus_;}
    bool enabled(Item item) const {
        if(!thread_ok()||in_native_||dispatching_||campaign_.phase()!=policy::Phase::menu)return false;
        if(item==Item::k1)return campaign_.enabled(policy::Campaign::k1);
        if(item==Item::k2)return campaign_.enabled(policy::Campaign::k2);
        switch(item){case Item::new_game:case Item::load:case Item::options:case Item::movies:
            case Item::bug_report:case Item::quit:return campaign_.enabled(campaign_.selected());
            default:return false;}
    }
    bool point(Item i) {if(!enabled(i))return false;focus_=i;return true;}
    bool vertical(int direction) {
        if(!enabled(focus_)||direction==0)return false;
        const Item story=campaign_.selected()==policy::Campaign::k1?Item::k1:Item::k2;
        const std::array<Item,7> rows={story,Item::new_game,Item::load,Item::options,Item::movies,Item::bug_report,Item::quit};
        std::size_t index=0;
        for(std::size_t i=0;i<rows.size();++i)if(rows[i]==focus_){index=i;break;}
        if(direction<0&&index>0)--index;
        if(direction>0&&index+1<rows.size())++index;
        focus_=rows[index];return true;
    }
    bool horizontal(int direction) {
        if((focus_!=Item::k1&&focus_!=Item::k2)||direction==0||!enabled(focus_))return false;
        Item next=direction<0?Item::k1:Item::k2;
        if(!enabled(next))return false;
        auto result=campaign_.select(next==Item::k1?policy::Campaign::k1:policy::Campaign::k2);
        if(result!=policy::Result::ready)return false;
        focus_=next;return true;
    }
    policy::Result activate() {
        if(!thread_ok())return policy::Result::wrong_thread;
        if(!enabled(focus_))return policy::Result::unavailable;
        // Guard before callbacks to prevent recursive/duplicate native opening.
        dispatching_=true;
        struct Reset{bool& flag;~Reset(){flag=false;}} reset{dispatching_};
        if(focus_==Item::k1||focus_==Item::k2)
            return campaign_.select(focus_==Item::k1?policy::Campaign::k1:policy::Campaign::k2);
        if(focus_==Item::new_game)return campaign_.activate(policy::Action::new_game);
        if(focus_==Item::load)return campaign_.activate(policy::Action::load);
        in_native_=true;bool ok=false;
        switch(focus_){
            case Item::options:ok=native_.open_options();break;
            case Item::movies:ok=native_.open_movies();break;
            case Item::bug_report:ok=native_.open_bug_report();break;
            case Item::quit:ok=native_.request_quit();break;
            default:break;
        }
        if(!ok)in_native_=false;
        return ok?policy::Result::ready:policy::Result::failed;
    }
    // Host acknowledges actual subpage/reporter close (or quit cancellation),
    // then restores this exact item and clears held input edges/repeat timers.
    bool reset_menu() {if(!thread_ok()||dispatching_||campaign_.phase()!=policy::Phase::menu)return false;in_native_=false;focus_=Item::new_game;return true;}
    bool native_closed() {if(!thread_ok()||!in_native_)return false;in_native_=false;return true;}
};

// BRIDGEGAPS01: source-level registrar. A qualified native lifecycle owner is
// STILL REQUIRED. No vtable, address, event layout or GL target is guessed here.
using MenuGeneration=std::uint64_t;
enum class MenuEvent { focus,activate,up,down,left,right };
struct MenuButton {
    Item item;unsigned id;const char* tag;const char* normal;const char* focused;
};
using MenuCallback=void(*)(void*,MenuGeneration,Item,MenuEvent,std::uint64_t);
struct MainMenuHost {
    virtual ~MainMenuHost()=default;
    // Implementations are UI-thread-only, noexcept, and re-resolve all controls
    // by generation/tag/id/kind6; no borrowed native pointer crosses an event.
    virtual Qualification qualification(MenuGeneration) const=0;
    virtual bool live(MenuGeneration,const MenuButton&) const=0;
    virtual bool visible(MenuGeneration) const=0;
    virtual bool k1_profile_verified(MenuGeneration) const=0;
    // Claim snapshots the approved original handlers, binds focus/deliberate
    // click/keyboard/controller events, and excludes locked/hidden hit targets.
    // Activation serials are nonzero/increasing across all duplicate routes.
    // Failure is atomic; release restores only handlers still owned by this pair.
    virtual bool claim(MenuGeneration,const MenuButton&,MenuCallback,void*)=0;
    virtual void release(MenuGeneration,const MenuButton&,MenuCallback,void*)=0;
    virtual void visual(MenuGeneration,const MenuButton&,const char*,bool,bool)=0;
    virtual void story_visual(MenuGeneration,bool,bool)=0; // underline + coming-soon
    virtual void focus(MenuGeneration,const MenuButton&)=0;
    virtual void clear_input(MenuGeneration)=0;
    // Only at the approved backdrop -> galaxy -> transparent model boundary.
    // Adapter implements MENUNATIVE01 UV shader/screen blend and full GL restore.
    virtual bool galaxy(MenuGeneration,const GalaxyDraw&,double)=0;
};
inline bool menu_buttons(const std::string& resource,std::array<MenuButton,8>& out) {
    bool small=false,standard=false;
    if(resource=="mainmenu8x6_p.gui")small=true;
    else if(resource=="mainmenu_p.gui")standard=true;
    else if(resource!="mainmenu10x7_p.gui"&&resource!="mainmenu12x9_p.gui"&&resource!="mainmenu16x12_p.gui")return false;
    out={{{Item::k1,small?16u:15u,"BTN_EG_K1","e3_k1","e3_k1"},
          {Item::k2,small?17u:16u,"BTN_EG_K2","e3_k2","e3_k2"},
          {Item::new_game,small?6u:7u,"BTN_NEWGAME","e3_new","e3_newf"},
          {Item::load,small?5u:6u,"BTN_LOADGAME","e3_load","e3_loadf"},
          {Item::options,standard||small?9u:10u,"BTN_OPTIONS","e3_options","e3_optionsf"},
          {Item::movies,small?7u:8u,"BTN_MOVIES","e3_movies","e3_moviesf"},
          {Item::bug_report,small?15u:14u,"BTN_EG_REPORT","e3_report","e3_reportf"},
          {Item::quit,standard||small?12u:13u,"BTN_EXIT","e3_quit","e3_quitf"}}};return true;
}
class MainMenuRegistrar {
    policy::Controller& campaign_;MainMenuHost& host_;Navigation nav_;
    std::thread::id ui_=std::this_thread::get_id();
    std::array<MenuButton,8> buttons_{};MenuGeneration generation_=0;
    std::uint64_t last_serial_=0;MenuGeneration last_generation_=0;unsigned claimed_=0;
    bool armed_=false,dispatching_=false,attaching_=false;
    GalaxyClock galaxy_clock_;
    bool on_ui() const{return ui_==std::this_thread::get_id();}
    bool qualified() const {
        return on_ui()&&generation_&&kja_menuimpl03::admitted(host_.qualification(generation_));
    }
    bool enabled(Item item) const {
        if(!nav_.enabled(item))return false;
        // Revalidate K1 for New/Load/subpages too if it was removed after selection.
        const bool needs_k1=item==Item::k1||
            (item!=Item::k2&&campaign_.selected()==policy::Campaign::k1);
        return !needs_k1||host_.k1_profile_verified(generation_);
    }
    const MenuButton* button(Item item) const {
        for(const auto& b:buttons_)if(b.item==item)return &b;return nullptr;
    }
    static void callback(void* owner,MenuGeneration generation,Item item,MenuEvent event,std::uint64_t serial) {
        if(owner)static_cast<MainMenuRegistrar*>(owner)->event(generation,item,event,serial);
    }
    void paint(bool restore_focus) {
        if(!armed_||!qualified()||!host_.visible(generation_))return;
        // Preflight all eight before changing any visual/input state.
        for(const auto& b:buttons_)if(!host_.live(generation_,b))return;
        for(const auto& b:buttons_) {
            const bool e=enabled(b.item),f=nav_.focus()==b.item;
            const char* texture=b.item==Item::k1&&!e?"e3_k1off":f?b.focused:b.normal;
            host_.visual(generation_,b,texture,e,f);
        }
        host_.story_visual(generation_,campaign_.selected()==policy::Campaign::k1,
            !enabled(Item::k1));
        const auto* b=button(nav_.focus());
        if(restore_focus&&b&&enabled(b->item))host_.focus(generation_,*b);
    }
    void event(MenuGeneration generation,Item item,MenuEvent kind,std::uint64_t serial) {
        if(!armed_||dispatching_||generation!=generation_||!qualified()||!host_.visible(generation_))return;
        const auto* b=button(item);if(!b||!host_.live(generation_,*b)||!enabled(item))return;
        if(kind!=MenuEvent::focus&&(!serial||serial<=last_serial_))return;
        dispatching_=true;
        struct Reset {bool& b;~Reset(){b=false;}} reset{dispatching_};
        if(kind!=MenuEvent::focus)last_serial_=serial;
        if(!nav_.point(item))return;
        switch(kind) {
            case MenuEvent::focus:break;
            case MenuEvent::activate:nav_.activate();break;
            case MenuEvent::up:nav_.vertical(-1);break;
            case MenuEvent::down:nav_.vertical(1);break;
            case MenuEvent::left:
                if(enabled(Item::k1))nav_.horizontal(-1);break;
            case MenuEvent::right:
                if(enabled(Item::k2))nav_.horizontal(1);break;
        }
        host_.clear_input(generation_);paint(kind!=MenuEvent::focus);
    }
public:
    // Keep host/actions/controller/registrar at static or generation-owned
    // lifetime; owner MUST detach before destroying any of them or the panel.
    MainMenuRegistrar(policy::Controller& campaign,NativeActions& actions,MainMenuHost& host)
        :campaign_(campaign),host_(host),nav_(campaign,actions){}
    MainMenuRegistrar(const MainMenuRegistrar&)=delete;
    MainMenuRegistrar& operator=(const MainMenuRegistrar&)=delete;
    bool attach(MenuGeneration generation,const std::string& resource) {
        if(!on_ui()||armed_||claimed_||attaching_||!generation||generation<=last_generation_||
           campaign_.phase()!=policy::Phase::menu||!nav_.reset_menu())return false;
        attaching_=true;
        struct Reset {bool& b;~Reset(){b=false;}} reset{attaching_};
        generation_=generation;last_generation_=generation;
        if(!qualified()||!kja_menuimpl03::menu_buttons(resource,buttons_)){generation_=0;return false;}
        for(const auto& b:buttons_)if(!host_.live(generation_,b)){generation_=0;return false;}
        for(const auto& b:buttons_) {
            if(!host_.claim(generation_,b,&callback,this)) {
                while(claimed_)host_.release(generation_,buttons_[--claimed_],&callback,this);
                generation_=0;return false;
            }
            ++claimed_;
        }
        last_serial_=0;galaxy_clock_=GalaxyClock{};armed_=true;paint(true);return true;
    }
    bool detach(MenuGeneration generation) {
        if(!on_ui()||!armed_||dispatching_||generation!=generation_)return false;
        armed_=false;
        while(claimed_)host_.release(generation_,buttons_[--claimed_],&callback,this);
        generation_=0;return true;
    }
    bool native_returned(MenuGeneration generation) {
        if(!armed_||dispatching_||generation!=generation_||!qualified()||!host_.visible(generation_)||!nav_.native_closed())return false;
        host_.clear_input(generation_);paint(true);return true;
    }
    bool frame(double monotonic_seconds,double width,double height,const Settings& settings) {
        if(!armed_||dispatching_||!on_ui())return false;
        const bool active=qualified()&&host_.visible(generation_)&&enabled(nav_.focus());
        const double angle=galaxy_clock_.update(monotonic_seconds,settings,active);
        if(!active)return false;
        for(const auto& b:buttons_)if(!host_.live(generation_,b))return false;
        const auto draw=kja_menuimpl03::galaxy_draw(width,height,angle,settings);
        return !draw.visible||host_.galaxy(generation_,draw,angle);
    }
};

} // namespace kja_menuimpl03
