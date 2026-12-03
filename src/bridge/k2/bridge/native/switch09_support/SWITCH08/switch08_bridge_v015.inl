// Included globally after SWITCH07's existing native UI bindings. No new detour site.
#include "switch08_transport_v005.h"
#include "switch08_journal_v005.h"
#include "switch08_swap_v001.h"
#include "../SWITCH06/switch06_audio_v001.h"
#include <intrin.h>
#include <mmsystem.h>
#include <atomic>
#include "switch08_ui_safety_v001.h"

namespace switch08_host {
using namespace switch08;
using switch06::win::Handle;
enum class State {ordinary,active,parking,parked,activating,closing,disabled};
inline State state=State::ordinary;
inline DWORD ui_thread=0;inline Identity self{},peer_id{},issuer_id{};
inline Side side=Side::none;inline std::uint64_t session=0,generation=1,prepared=0,called=0,consumed=0,activate_frame=0;
inline Action prepared_action=Action::none;inline std::uint64_t action_frame=0,action_ready_logged=0;
inline bool configured=false,attempted=false,enrolled=false,released=false,workers_stopping=false,
    workers_joined=false,clock_frozen=false,was_raw=false,was_cache=false,owner_lost=false;
inline std::atomic<bool> submission_hold{false};
inline Handle issuer,peer,external_ja,journal_handle;inline Journal* journal=nullptr;
inline native::Server server;inline switch06::Digest helper_pin{},ja_pin{};
inline switch06::swap::Placement placement{};inline HGLRC context=nullptr;inline HDC dc=nullptr;
inline switch06::Clock qclock,mclock;inline SRWLOCK clock_lock=SRWLOCK_INIT;
inline switch06::swap::Audio audio;
inline OfferLedger offers;inline bool semantic_quit_armed=false;
inline bool survivor_logged=false,close_deferred_logged=false;inline std::uint64_t owner_lost_at=0;
inline std::uint64_t next_offer=1,offer_seq=0;inline Side offer_side=Side::none;inline Action offer_action=Action::none;
using Early=BOOL(__stdcall*)(DWORD,void(__stdcall*)());
inline Early early=nullptr;
inline void __stdcall early_pump();
inline decltype(&PeekMessageA) real_peek=nullptr;
inline decltype(&PostQuitMessage) real_quit=nullptr;
using AudioStart=void(__stdcall*)(void*);
inline AudioStart real_sample=nullptr,real_stream=nullptr;
inline void line(const char* event){
    ::switch10_bridge_logger("S08 %s session=%llu pid=%lu birth=%llu side=%u generation=%llu seq=%llu",event,
        static_cast<unsigned long long>(session),self.pid,static_cast<unsigned long long>(self.birth),unsigned(side),
        static_cast<unsigned long long>(generation),static_cast<unsigned long long>(prepared));
}
inline HWND window(){return *reinterpret_cast<HWND*>(0xa1b484);}
inline bool own_window(){return switch06::swap::owned(window())&&GetWindowThreadProcessId(window(),nullptr)==GetCurrentThreadId();}
inline bool active(){return state==State::active||state==State::ordinary||state==State::disabled;}
inline bool suppressed(){return enrolled&&!active();}
inline bool input_blocked(){return enrolled&&(suppressed()||submission_hold.load()||!journal||native::read32(journal->committed)!=int(side));}
inline bool mixer_silent(){
    switch06::audio::Com<IMMDeviceEnumerator> devices;
    if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,__uuidof(IMMDeviceEnumerator),reinterpret_cast<void**>(devices.out()))))return false;
    switch06::audio::Com<IMMDeviceCollection> endpoints;
    if(FAILED(devices.p->EnumAudioEndpoints(eRender,DEVICE_STATE_ACTIVE,endpoints.out())))return false;
    UINT n=0;if(FAILED(endpoints.p->GetCount(&n)))return false;
    for(UINT i=0;i<n;++i){switch06::audio::Com<IMMDevice> device;switch06::audio::Com<IAudioSessionManager2> manager;switch06::audio::Com<IAudioSessionEnumerator> sessions;
        if(FAILED(endpoints.p->Item(i,device.out()))||FAILED(device.p->Activate(__uuidof(IAudioSessionManager2),CLSCTX_ALL,nullptr,reinterpret_cast<void**>(manager.out())))||FAILED(manager.p->GetSessionEnumerator(sessions.out())))return false;
        int count=0;if(FAILED(sessions.p->GetCount(&count)))return false;
        for(int k=0;k<count;++k){switch06::audio::Com<IAudioSessionControl> control;switch06::audio::Com<IAudioSessionControl2> id;switch06::audio::Com<ISimpleAudioVolume> volume;
            if(FAILED(sessions.p->GetSession(k,control.out()))||FAILED(control.p->QueryInterface(__uuidof(IAudioSessionControl2),reinterpret_cast<void**>(id.out()))))return false;
            DWORD pid=0;if(FAILED(id.p->GetProcessId(&pid)))return false;if(pid!=GetCurrentProcessId())continue;BOOL mute=FALSE;
            if(FAILED(control.p->QueryInterface(__uuidof(ISimpleAudioVolume),reinterpret_cast<void**>(volume.out())))||FAILED(volume.p->GetMute(&mute))||!mute)return false;
        }
    }return true;
}
inline bool freeze(){
    if(early)return early(2,nullptr)!=0;
    AcquireSRWLockExclusive(&clock_lock);LARGE_INTEGER q{};QueryPerformanceCounter(&q);
    const bool ok=clock_frozen||(qclock.pause(q.QuadPart)&&mclock.pause(GetTickCount64()));if(ok)clock_frozen=true;
    ReleaseSRWLockExclusive(&clock_lock);return ok;
}
inline bool thaw(){
    if(early)return early(3,nullptr)!=0;
    AcquireSRWLockExclusive(&clock_lock);LARGE_INTEGER q{};QueryPerformanceCounter(&q);
    const bool ok=!clock_frozen||(qclock.resume(q.QuadPart)&&mclock.resume(GetTickCount64()));if(ok)clock_frozen=false;
    ReleaseSRWLockExclusive(&clock_lock);return ok;
}
inline BOOL WINAPI clock_qpc(LARGE_INTEGER* out){if(!out)return FALSE;LARGE_INTEGER q{};if(!QueryPerformanceCounter(&q))return FALSE;
    AcquireSRWLockShared(&clock_lock);out->QuadPart=LONGLONG(qclock.value(q.QuadPart));ReleaseSRWLockShared(&clock_lock);return TRUE;}
inline DWORD WINAPI clock_tick(){AcquireSRWLockShared(&clock_lock);auto t=mclock.value(GetTickCount64());ReleaseSRWLockShared(&clock_lock);return DWORD(t);}
inline void __stdcall sample_start(void* p){if(!submission_hold&&real_sample)real_sample(p);}
inline void __stdcall stream_start(void* p){if(!submission_hold&&real_stream)real_stream(p);}
inline void WINAPI native_quit(int code){
    // Exact gated native quit leaf: import call 00785369, return 0078536f.
    // This executes after the engine's confirmation paths, never on the Quit button offer.
    if(enrolled&&journal&&GetCurrentThreadId()==ui_thread&&reinterpret_cast<uintptr_t>(_ReturnAddress())==0x78536f&&
       native::read32(journal->committed)==int(side)&&native::read64(journal->generation)==std::int64_t(generation)){
        void* trace[12]{};const auto depth=CaptureStackBackTrace(0,12,trace,nullptr);bool stock_confirmed=semantic_quit_armed;
        for(USHORT i=0;i<depth;++i){const auto pc=reinterpret_cast<uintptr_t>(trace[i]);
            if((pc>=0x883cf0&&pc<=0x883d12)||(pc>=0x883d20&&pc<=0x883d6f)||(pc>=0x796da0&&pc<=0x796dfe))stock_confirmed=true;}
        if(stock_confirmed){
        native::put32(journal->quit,1);line("QUIT_INTENT native_leaf=00785360 confirmed=1 original_stock_callback=1");
        }
    }
    if(real_quit)real_quit(code);
}
inline bool action_ui_ready(Action action){
    if(!called||called!=consumed||::frame<=action_frame||!own_window()||!IsWindowVisible(window())||GetForegroundWindow()!=window())return false;
    __try{
        const unsigned char load_ctor[]={0xc7,0x01,0xbc,0x3f,0x9a,0x00},new_ctor[]={0xc7,0x01,0x6c,0x9b,0x9a,0x00};
        if(std::memcmp(reinterpret_cast<void*>(0x8507ba),load_ctor,6)||std::memcmp(reinterpret_cast<void*>(0x8f92ff),new_ctor,6))return false;
        const uintptr_t expected=action==Action::new_game?0x9a9b6c:action==Action::load_game?0x9a3fbc:0;if(!expected)return false;
        const auto app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);const auto client=app?kja_gui03::field<uintptr_t>(app,4):0;
        const auto ci=client?kja_gui03::field<uintptr_t>(client,4):0;const auto manager=ci?kja_gui03::field<uintptr_t>(ci,0x274):0;if(!manager)return false;
        for(unsigned stack:{0x88u,0x94u}){const auto list=kja_gui03::field<uintptr_t>(manager,stack);const int n=kja_gui03::field<int>(manager,stack+4);
            if(n<0||n>16||(!list&&n))return false;
            for(int i=0;i<n;++i){const auto panel=kja_gui03::field<uintptr_t>(list,unsigned(i)*4);if(!panel)continue;
                const auto flags=kja_gui03::field<unsigned>(panel,0x48);
                if(kja_gui03::field<uintptr_t>(panel,0)==expected&&kja_gui03::field<uintptr_t>(panel,0x1c)==manager&&(flags&0x40)&&!(flags&0x300))return true;
            }
        }return false;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline bool action_ui_save_idle(){
    __try{
        ActionUiSafety p;p.exact=kja_menuhost02::exact&&kja_menuhost02::menu_installed;
        p.ui=GetCurrentThreadId()==ui_thread&&kja_menuhost02::on_ui();p.own_action_panel=action_ui_ready(prepared_action);
        if(!p.exact||!p.ui||!p.own_action_panel)return false;
        const auto app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);const auto client=app?kja_gui03::field<uintptr_t>(app,4):0;
        const auto ci=client?kja_gui03::field<uintptr_t>(client,4):0;if(!ci)return false;
        const auto module=kja_gui03::field<uintptr_t>(ci,0x18);p.module_area=module?kja_gui03::field<std::uint32_t>(module,0x48):0;
        p.world_state=kja_gui03::field<unsigned>(ci,0x288);p.transition=kja_gui03::field<unsigned>(ci,0x3d8);
        const auto wrapper=kja_gui03::field<uintptr_t>(ci,0x130);const auto movie=wrapper?kja_gui03::field<uintptr_t>(wrapper,0):0;
        p.movie_state=movie?kja_gui03::field<unsigned>(movie,0x30):0;
        const auto ig=kja_gui03::field<uintptr_t>(ci,0x40);if(ig){p.load_cc=kja_gui03::field<unsigned>(ig,0xcc);p.load_c8=kja_gui03::field<unsigned>(ig,0xc8);p.load_f0=kja_gui03::field<unsigned>(ig,0xf0);}
        return p.no_world_idle();
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline bool request_quit_native(){
    if(!enrolled||input_blocked()||!switch06::active_idle(switch06_observe_idle()))return false;
    __try{
        auto slot=switch07_ui::current();if(!slot)return false;
        const auto p=slot->panel;const auto list=kja_gui03::field<uintptr_t>(p,0x24);const int n=kja_gui03::field<int>(p,0x28);
        if(!list||n<1||n>128)return false;uintptr_t control=0;kja_menuhost02::Handler saved{};
        for(int i=0;i<n;++i){const auto c=kja_gui03::field<uintptr_t>(list,unsigned(i)*4);if(!kja_gui03::member(p,c))continue;
            const auto h=kja_menuhost02::handler(c,0x27);
            if(h.owner==p&&(h.callback==0x883d20||h.callback==0x883cf0)){
                if(control)return false;control=c;saved=h;
            }
        }
        if(!control||!(kja_gui03::field<unsigned>(control,0x48)&2u)||!kja_gui03::field<int>(control,0x50))return false;
        semantic_quit_armed=true;line("QUIT_OFFER original_handler_readback=1 desktop_input=0");
        reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t)>(saved.callback)(saved.owner,control);
        semantic_quit_armed=false;return journal&&native::read32(journal->quit)==1;
    }__except(EXCEPTION_EXECUTE_HANDLER){semantic_quit_armed=false;return false;}
}
inline void close_self(){
    if(state==State::closing)return;
    // No force termination or save-file operation. Do not interrupt a save write.
    const auto bits=switch06_observe_idle();
    const bool completed_ui=journal&&called&&called==consumed&&native::read32(journal->committed)==int(side)&&
        std::uint64_t(native::read64(journal->consumed))==called&&action_ui_save_idle();
    if(!(bits&switch06::save_idle)&&!completed_ui){if(!close_deferred_logged){close_deferred_logged=true;line("CLOSE_DEFERRED save_state_unknown switches_disabled=1");}return;}
    state=State::closing;submission_hold=true;if(own_window())ShowWindow(window(),SW_HIDE);
    line("CLEAN_EXIT_REQUEST saves_untouched=1");PostQuitMessage(0);
}
inline bool job_empty(){
    if(!peer05_worker.job)return true;JOBOBJECT_BASIC_ACCOUNTING_INFORMATION info{};
    return QueryInformationJobObject(peer05_worker.job,JobObjectBasicAccountingInformation,&info,sizeof(info),nullptr)&&info.ActiveProcesses==0;
}
inline bool stop_workers(){
    if(!workers_stopping){
        const auto ext=kja_peer05::pidfile_process(peer05_worker.paths);
        if(ext.unknown||(ext.alive&&(!external_ja||!(switch06::win::identity(external_ja.h)==Identity{ext.pid,ext.created})))){
            line("PARK_REFUSED external_JA_retained_owner_missing=1");return false;
        }
        if(external_ja&&switch06::win::alive(external_ja.h)&&!TerminateProcess(external_ja.h,0x53573038))return false;
        was_raw=raw_thread!=nullptr;was_cache=su02_worker!=nullptr;peer05_worker.quit=true;
        if(raw_thread&&!PostThreadMessageW(GetThreadId(raw_thread),WM_QUIT,0,0))return false;
        if(su02_worker){InterlockedExchange(&su02_stop,1);if(su02_event)SetEvent(su02_event);}
        workers_stopping=true;
    }
    if(peer05_worker.thread&&WaitForSingleObject(peer05_worker.thread,0)!=WAIT_OBJECT_0)return false;
    if(raw_thread&&WaitForSingleObject(raw_thread,0)!=WAIT_OBJECT_0)return false;
    if(su02_worker&&WaitForSingleObject(su02_worker,0)!=WAIT_OBJECT_0)return false;
    if(external_ja&&WaitForSingleObject(external_ja.h,0)!=WAIT_OBJECT_0)return false;
    if(!job_empty())return false;
    if(peer05_worker.thread){CloseHandle(peer05_worker.thread);peer05_worker.thread=nullptr;}
    if(raw_thread){CloseHandle(raw_thread);raw_thread=nullptr;}
    if(su02_worker){CloseHandle(su02_worker);su02_worker=nullptr;}
    if(su02_event){CloseHandle(su02_event);su02_event=nullptr;}
    peer05_worker.main=nullptr;peer05_worker.side=nullptr;external_ja=Handle();workers_joined=true;
    line("WRITERS_JOINED raw=signalled cache=signalled peer_monitor=signalled JA_job_empty=1");return true;
}
inline bool park_native(){
    if(state==State::parked)return true;
    if(state!=State::active&&state!=State::parking)return false;
    if(state==State::active){
        if(kja_reportupd01::owned_process||InterlockedCompareExchange(&kja_reportupd01::opening,0,0))return false;
        if(!switch06::active_idle(switch06_observe_idle())||!own_window()||!switch06::swap::capture(window(),placement))return false;
        context=wglGetCurrentContext();dc=wglGetCurrentDC();if(!context||!dc)return false;
        if(!peer_id.valid()||!AllowSetForegroundWindow(peer_id.pid))return false;
        submission_hold=true;state=State::parking;
    }
    if(!stop_workers())return false;
    clear_input();AcquireSRWLockExclusive(&input_lock);dx=dy=wheel=0;ReleaseSRWLockExclusive(&input_lock);
    std::memset(input01_physical,0,sizeof(input01_physical));std::memset(input01_effective,0,sizeof(input01_effective));
    release_visuals();release_camera();peer05_reset();
    if(!early&&!audio.held()&&!audio.mute(true))return false;
    if(!freeze()||!mixer_silent())return false;
    glFinish();if(!wglMakeCurrent(nullptr,nullptr))return false;
    ShowWindow(window(),SW_HIDE);
    if(IsWindowVisible(window())||GetForegroundWindow()==window())return false;
    state=State::parked;line("SOURCE_PARKED frame_gate=1 silent=1 hidden=1 renderer_unbound=1");return true;
}
inline bool release_native(){
    if(released)return true;if(state!=State::parked||!workers_joined||!job_empty())return false;
    if(!ipc::release_all(true,true))return false;
    if(owner){if(!ReleaseMutex(owner))return false;if(!CloseHandle(owner))return false;owner=nullptr;}
    released=true;if(journal)native::put32(journal->fenced[index(side)],1);
    line("IPC_RELEASED all_registered_views=0 all_registered_handles=0 writer_mutex=0");return true;
}
inline bool acquire_native(std::uint64_t next){
    if(!next||next<generation||!ipc::select_namespace(session,next,released||!initialized))return false;
    generation=next;
    if(!initialized){initialize();if(failed)return false;}
    else{
        owner=CreateMutexW(nullptr,TRUE,L"Local\\EGTEST01_v002.KJA.K2.Writer.v1");
        if(!owner)return false;
        if(GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(owner);owner=nullptr;return false;}
        if(!ipc::reopen(true)||!mapping||!shared||!handoff.open())return false;
        handoff.invalidate();peer05_worker.quit=false;peer05_worker.command=0;
        peer05_worker.main=shared;peer05_worker.side=handoff.shared;
        if(!peer05_worker.start())return false;
        if(was_raw){raw_thread=CreateThread(nullptr,0,input_thread,nullptr,0,nullptr);if(!raw_thread)return false;}
        if(was_cache){InterlockedExchange(&su02_stop,0);su02_start();if(!su02_worker)return false;}
        ipc::reopen(false); // Optional readers may reconnect when the new JA publishes them.
    }
    released=false;workers_joined=false;workers_stopping=false;
    if(journal)native::put32(journal->fenced[index(side)],0);
    line("GENERATION_ACQUIRED mappings=own_namespace peer_pointers=rebound");return true;
}
inline bool activate_native(const Frame& f,bool rollback=false){
    if(state==State::active&&prepared==f.sequence){
        switch06::swap::Placement actual;
        return ::frame>activate_frame&&switch06::active_idle(switch06_observe_idle())&&
            switch06::swap::capture(window(),actual)&&EqualRect(&actual.rect,&placement.rect)&&actual.dpi==placement.dpi&&
            !wcscmp(actual.monitor,placement.monitor)&&wglGetCurrentContext()==context&&wglGetCurrentDC()==dc;
    }
    if(state!=State::parked||!switch06::hidden_idle(switch06_observe_idle())||!switch07_own_tab())return false;
    if(!journal)return false;
    const bool peer_fenced=native::read32(journal->fenced[index(other(side))])==1||WaitForSingleObject(peer.h,0)==WAIT_OBJECT_0;
    if(!peer_fenced||(rollback&&native::read32(journal->committed)!=int(side)))return false;
    if(!context){context=wglGetCurrentContext();dc=wglGetCurrentDC();}
    switch06::swap::Placement wanted{};
    wanted.rect={f.rect[0],f.rect[1],f.rect[2],f.rect[3]};wanted.dpi=f.dpi;
    wanted.awareness=reinterpret_cast<DPI_AWARENESS_CONTEXT>(intptr_t(f.awareness));
    for(unsigned i=0;i<32;++i)wanted.monitor[i]=wchar_t(f.monitor[i]);
    if(!wanted.monitor[0]||wanted.monitor[31]||!context||!dc||!switch06::swap::place_hidden(window(),wanted))return false;
    if(!acquire_native(f.generation)||!wglMakeCurrent(dc,context)||wglGetCurrentContext()!=context||!thaw())return false;
    state=State::active;activate_frame=::frame;
    if(!switch06::swap::show_owned(window(),wanted,context,dc)){state=State::parking;return false;}
    placement=wanted;line("TARGET_SHOWN foreground=own renderer_context=own awaiting_real_menu_frame=1");return false;
}
inline Frame snapshot(Frame response){
    response.sender=switch06::wire(issuer_id);response.recipient=switch06::wire(self);response.session=session;
    response.generation=generation;response.safety=switch06_observe_idle();response.frame=::frame;response.flags=0;
    if(own_window()&&!IsWindowVisible(window()))response.flags|=Flag::hidden;
    if(suppressed()&&mixer_silent())response.flags|=Flag::silent;
    if(state==State::parked||state==State::parking||state==State::activating)response.flags|=Flag::gated;
    if(!peer05_worker.thread&&job_empty()&&!external_ja)response.flags|=Flag::peer_exited;
    if(released||!initialized)response.flags|=Flag::ipc_released;
    if(context&&dc&&wglGetCurrentContext()==context&&wglGetCurrentDC()==dc)response.flags|=Flag::renderer;
    if(switch07_own_tab())response.flags|=Flag::own_tab;
    if(action_ui_ready(prepared_action))response.flags|=Flag::action_ui|Flag::own_tab;
    if(own_window()&&GetForegroundWindow()==window()&&IsWindowVisible(window()))response.flags|=Flag::foreground;
    if(enrolled&&journal)response.flags|=Flag::recovery_armed;
    if(journal&&native::read32(journal->quit)==1)response.flags|=Flag::quit;
    switch06::swap::Placement p;if(own_window()&&switch06::swap::capture(window(),p)){
        response.rect[0]=p.rect.left;response.rect[1]=p.rect.top;response.rect[2]=p.rect.right;response.rect[3]=p.rect.bottom;
        response.dpi=p.dpi;response.awareness=std::int64_t(reinterpret_cast<intptr_t>(p.awareness));
        for(unsigned i=0;i<32;++i)response.monitor[i]=std::uint16_t(p.monitor[i]);
    }
    if(!offer_seq)offers.take(offer_seq,offer_side,offer_action);
    response.offer_sequence=offer_seq;response.offer_target=offer_side;response.offer_action=offer_action;return response;
}
inline bool enroll_native(const Frame& f){
    if(kja_menuswitch02::pending03.action!=kja_menuswitch02::Action::none||ipc::overflow()||kja_reportupd01::owned_process||InterlockedCompareExchange(&kja_reportupd01::opening,0,0)||enrolled||f.op!=Op::enroll||f.side!=side||!f.session||!f.issuer_handle||!f.peer_handle||!f.journal_handle)return false;
    Handle claimed_issuer(reinterpret_cast<HANDLE>(uintptr_t(f.issuer_handle))),claimed_peer(reinterpret_cast<HANDLE>(uintptr_t(f.peer_handle))),
        claimed_journal(reinterpret_cast<HANDLE>(uintptr_t(f.journal_handle)));
    const auto who=switch06::win::identity(claimed_issuer.h),other_id=switch06::win::identity(claimed_peer.h);
    if(who.pid!=server.client_pid()||who==self||other_id==self||who==other_id||!switch06::win::alive(claimed_issuer.h)||!switch06::win::alive(claimed_peer.h))return false;
    if(!(switch06::identity(f.sender)==who)||!(switch06::identity(f.recipient)==self)||!frame_valid(f,GetTickCount64(),who,self,f.session))return false;
    switch06::win::Pinned helper(switch06::win::image(claimed_issuer.h)),peer_image(switch06::win::image(claimed_peer.h));
    if(!switch06::equal(switch06::win::hash_handle(helper.file.h),helper_pin)||!switch06::win::known_exe(switch06::win::hash_handle(peer_image.file.h)))return false;
    auto j=static_cast<Journal*>(MapViewOfFile(claimed_journal.h,FILE_MAP_ALL_ACCESS,0,0,sizeof(Journal)));
    if(!j||!native::valid(*j,f.session,self,other_id)){if(j)UnmapViewOfFile(j);return false;}
    if(side==Side::k2&&!switch06::active_idle(switch06_observe_idle())){UnmapViewOfFile(j);return false;}
    if(side==Side::k1&&(!switch06::hidden_idle(switch06_observe_idle())||IsWindowVisible(window()))){UnmapViewOfFile(j);return false;}
    Handle ja;
    if(f.ja_handle){ja=Handle(reinterpret_cast<HANDLE>(uintptr_t(f.ja_handle)));
        switch06::win::Pinned ja_image(switch06::win::image(ja.h));
        if(!(switch06::win::identity(ja.h)==switch06::identity(f.ja_identity))||
            !switch06::equal(switch06::win::hash_handle(ja_image.file.h),ja_pin)||
            !switch06::win::same_path(switch06::win::image(ja.h),peer05_worker.paths.exe)){UnmapViewOfFile(j);return false;}}
    issuer=std::move(claimed_issuer);peer=std::move(claimed_peer);journal_handle=std::move(claimed_journal);external_ja=std::move(ja);
    issuer_id=who;peer_id=other_id;session=f.session;journal=j;generation=std::uint64_t(native::read64(j->generation));
    context=wglGetCurrentContext();dc=wglGetCurrentDC();enrolled=true;released=!initialized;
    state=side==Side::k2?State::active:State::parked;submission_hold=side==Side::k1;
    native::put32(journal->armed[index(side)],1);if(early&&!early(7,&early_pump))return false;line("ENROLLED kernel_peer=exact retained_handles=1 recovery_armed=1");return true;
}
inline void command(Frame f){
    Frame response=f;response.code=Code::refused;
    try{
        if(!enrolled){if(enroll_native(f))response.code=Code::ok;server.reply(snapshot(response));return;}
        if(!frame_valid(f,GetTickCount64(),issuer_id,self,session)||!(switch06::win::identity(issuer.h)==issuer_id)){response.code=Code::identity;server.reply(snapshot(response));return;}
        if(f.side!=side){response.code=Code::identity;server.reply(snapshot(response));return;}
        const bool control=f.op!=Op::status&&f.op!=Op::observe&&f.op!=Op::close;
        const bool advancing=f.op==Op::transfer||f.op==Op::resume;
        if(control&&((advancing?(f.generation<generation||(f.generation==generation&&state!=State::active)):f.generation!=generation)||f.sequence<called)){response.code=Code::generation;server.reply(snapshot(response));return;}
        if(f.op==Op::status||f.op==Op::observe)response.code=Code::ok;
        else if(f.op==Op::prepare){
            if(state==State::parked&&f.sequence>called&&(!prepared||prepared==f.sequence)&&switch06::hidden_idle(switch06_observe_idle())&&switch07_own_tab()){
                prepared=f.sequence;prepared_action=f.action;response.code=Code::ok;line("PREPARED own_tab=1 action_not_called=1");}
        }else if(f.op==Op::park){prepared=f.sequence;response.code=park_native()?Code::ok:Code::busy;}
        else if(f.op==Op::release)response.code=release_native()?Code::ok:Code::busy;
        else if(f.op==Op::transfer){if(state==State::parked&&journal&&f.generation>generation&&native::read32(journal->fenced[index(other(side))])==1){generation=f.generation;response.code=Code::ok;}}
        else if(f.op==Op::activate||f.op==Op::resume){if(f.sequence==prepared||f.op==Op::resume){prepared=f.sequence;response.code=activate_native(f,f.op==Op::resume)?Code::ok:Code::busy;}}
        else if(f.op==Op::commit){
            if(state==State::active&&journal&&native::read32(journal->committed)==int(side)&&std::uint64_t(native::read64(journal->generation))==generation&&switch06::active_idle(switch06_observe_idle())){
                const bool restored=!submission_hold||(early?early(4,nullptr)!=0:audio.resume(window(),true));
                if(restored){submission_hold=false;response.code=Code::ok;line("COMMITTED audio_restored=1 action_not_replayed=1");}}
        }else if(f.op==Op::consume){
            if(f.sequence==prepared&&f.action==prepared_action&&journal&&native::read32(journal->committed)==int(side)&&f.sequence>called){
                const auto old=native::read64(journal->consumed);
                if(old<std::int64_t(f.sequence)&&InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(&journal->consumed),std::int64_t(f.sequence),old)==old){consumed=f.sequence;response.code=Code::ok;line("ACTION_CONSUMED consumed_before_call=1");}
                else if(consumed==f.sequence)response.code=Code::ok;
            }
        }else if(f.op==Op::action){
            if(called==f.sequence&&f.action==prepared_action){response.code=action_ui_ready(f.action)?Code::ok:Code::busy;
                if(response.code==Code::ok&&action_ready_logged!=called){action_ready_logged=called;line("ACTION_UI_READY own_native_panel=1 actual_frame=1");}}
            else if(!submission_hold&&f.sequence==consumed&&f.action==prepared_action&&switch06::active_idle(switch06_observe_idle())&&switch07_own_tab()){
                called=f.sequence;action_frame=::frame;response.code=switch07_native_action(f.action)?Code::busy:Code::unsafe;line("ACTION_INVOKED original_native_callback=1 consumed_before_call=1 at_most_once=1");}
        }else if(f.op==Op::cancel){if(f.sequence==prepared){prepared=0;offer_seq=0;response.code=Code::ok;}}
        else if(f.op==Op::fence){
            if(state==State::parked&&release_native())response.code=Code::ok;
            else if((state==State::active||state==State::parking)&&park_native()&&release_native())response.code=Code::ok;
        }else if(f.op==Op::quit){response.code=request_quit_native()?Code::ok:Code::unsafe;
        }else if(f.op==Op::close){close_self();response.code=state==State::closing?Code::ok:Code::unsafe;}
    }catch(...){response.code=Code::recovery;line("COMMAND_FAILED preserved_native_owners=1");}
    server.reply(snapshot(response));
}
inline void recover(){
    if(!enrolled||!journal||state==State::closing)return;
    if(native::read32(journal->quit)){if(state!=State::closing)close_self();return;}
    if(!owner_lost&&switch06::win::alive(issuer.h)&&!server.fault())return;
    if(!owner_lost){owner_lost=true;owner_lost_at=GetTickCount64();line("OWNER_LOST switches_disabled=1");}
    Record r;if(!native::read_record(*journal,r)){close_self();return;}
    if(r.committed==side&&active()&&(!activate_frame||::frame>activate_frame)){
        const bool restored=!submission_hold||(early?early(4,nullptr)!=0:audio.resume(window(),true));
        if(restored){submission_hold=false;Frame observed;observed.code=Code::ok;
            if(proof(snapshot(observed)).working(self,generation)){
                state=State::disabled;if(!survivor_logged){survivor_logged=true;line("COMMITTED_SURVIVOR active=1 audio_restored=1 no_action_replay=1");}return;
            }
        }
    }
    // Supervisor loss during an uncommitted/partially parked switch chooses the
    // permitted clean-exit outcome. Neither peer may guess a generation or replay
    // an action. The private journal abort flag asks BOTH exact peers to exit via
    // their own save-idle native loop, without a game-process termination call.
    native::put32(journal->quit,2);line("OWNER_LOSS_CLEAN_ABORT no_action_replay=1 saves_untouched=1");close_self();
}
inline void tick(){Frame f;if(configured&&server.read(f))command(f);
    if(enrolled&&journal&&active()&&submission_hold&&native::read32(journal->committed)==int(side)&&
       std::uint64_t(native::read64(journal->generation))==generation&&switch06::active_idle(switch06_observe_idle())){
        const bool restored=early?early(4,nullptr)!=0:audio.resume(window(),true);
        if(restored){submission_hold=false;line("COMMIT_FINALIZED journal_authoritative=1 audio_restored=1");}
    }recover();}
inline void __stdcall early_pump(){tick();}
inline void pump_messages(){
    MSG message{};for(unsigned i=0;i<64&&PeekMessageA(&message,nullptr,0,0,PM_REMOVE);++i){
        if(message.message==WM_QUIT){state=State::closing;PostQuitMessage(int(message.wParam));return;}
        if((message.message>=WM_KEYFIRST&&message.message<=WM_KEYLAST)||(message.message>=WM_MOUSEFIRST&&message.message<=WM_MOUSELAST)||message.message==WM_INPUT||message.message==WM_SETFOCUS||message.message==WM_MOUSEACTIVATE)continue;
        if(message.message==WM_PAINT){PAINTSTRUCT paint{};BeginPaint(message.hwnd,&paint);EndPaint(message.hwnd,&paint);continue;}
        TranslateMessage(&message);DispatchMessageA(&message);
    }
}
inline BOOL WINAPI outer_peek(LPMSG msg,HWND h,UINT low,UINT high,UINT flags){
    if(reinterpret_cast<uintptr_t>(_ReturnAddress())!=0x407e6b)return real_peek(msg,h,low,high,flags);
    tick();while(state==State::parked||state==State::parking){
        tick();pump_messages();auto steam=reinterpret_cast<void(__cdecl*)()>(*reinterpret_cast<uintptr_t*>(0x986590));steam();
        MsgWaitForMultipleObjectsEx(0,nullptr,25,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    }return real_peek(msg,h,low,high,flags);
}
inline void iat(std::vector<switch06::win::Write>& writes,const char* library,const char* symbol,void* replacement,void** original){
    auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));auto dos=reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    switch06::win::require(dos->e_magic==IMAGE_DOS_SIGNATURE&&dos->e_lfanew>0&&dos->e_lfanew<4096,"SW08 DOS gate");
    auto nt=reinterpret_cast<IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);
    switch06::win::require(nt->Signature==IMAGE_NT_SIGNATURE&&nt->OptionalHeader.Magic==IMAGE_NT_OPTIONAL_HDR32_MAGIC,"SW08 PE32 gate");
    auto desc=reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base+nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);unsigned found=0;
    for(;desc->Name;++desc){if(_stricmp(reinterpret_cast<const char*>(base+desc->Name),library))continue;
        switch06::win::require(desc->OriginalFirstThunk!=0,"SW08 import names");auto names=reinterpret_cast<IMAGE_THUNK_DATA32*>(base+desc->OriginalFirstThunk);auto values=reinterpret_cast<IMAGE_THUNK_DATA32*>(base+desc->FirstThunk);
        for(;names->u1.AddressOfData;++names,++values){if(IMAGE_SNAP_BY_ORDINAL32(names->u1.Ordinal))continue;
            auto name=reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base+names->u1.AddressOfData);if(std::strcmp(reinterpret_cast<const char*>(name->Name),symbol))continue;
            auto expected=GetProcAddress(GetModuleHandleA(library),symbol);
            switch06::win::require(expected&&values->u1.Function==reinterpret_cast<uintptr_t>(expected),"SW08 import already owned");
            *original=reinterpret_cast<void*>(values->u1.Function);switch06::win::Write w;w.at=reinterpret_cast<unsigned char*>(&values->u1.Function);w.before.assign(w.at,w.at+4);
            const auto p=reinterpret_cast<std::uint32_t>(replacement);w.after.resize(4);std::memcpy(w.after.data(),&p,4);writes.push_back(w);++found;
        }
    }switch06::win::require(found==1,"SW08 unique import");
}
inline void configure(){
    if(attempted)return;
    // The first UI frame can precede campaign-session admission.
    if(kja_menuswitch02::source==kja_menuswitch02::Campaign::invalid)return;
    attempted=true;ui_thread=GetCurrentThreadId();self=switch06::win::identity(GetCurrentProcess());
    side=Side(unsigned(kja_menuswitch02::source));wchar_t ini[MAX_PATH],text[128];path(ini,L"kja_bridge.ini");
    if(GetPrivateProfileIntW(L"kja",L"switch08_enable",0,ini)!=1)return;
    GetPrivateProfileStringW(L"kja",L"switch08_helper_sha256",L"",text,128,ini);if(!native::hex_digest(text,helper_pin))return;
    GetPrivateProfileStringW(L"kja",L"switch08_ja_sha256",L"",text,128,ini);if(!native::hex_digest(text,ja_pin))return;
    try{
        const auto com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        if(FAILED(com)&&com!=RPC_E_CHANGED_MODE)return;
        auto module=GetModuleHandleW(L"switch06_boot_v001.dll");early=module?reinterpret_cast<Early>(GetProcAddress(module,"Switch08EarlyControl")):nullptr;
        if(module&&!early)return;
        std::vector<switch06::win::Write> writes;void* unused=nullptr;
        iat(writes,"USER32.dll","PostQuitMessage",reinterpret_cast<void*>(&native_quit),reinterpret_cast<void**>(&real_quit));
        if(!early){
            iat(writes,"USER32.dll","PeekMessageA",reinterpret_cast<void*>(&outer_peek),reinterpret_cast<void**>(&real_peek));
            iat(writes,"KERNEL32.dll","QueryPerformanceCounter",reinterpret_cast<void*>(&clock_qpc),&unused);
            iat(writes,"KERNEL32.dll","GetTickCount",reinterpret_cast<void*>(&clock_tick),&unused);
            iat(writes,"WINMM.dll","timeGetTime",reinterpret_cast<void*>(&clock_tick),&unused);
            iat(writes,"MSS32.dll","_AIL_resume_sample@4",reinterpret_cast<void*>(&sample_start),reinterpret_cast<void**>(&real_sample));
            iat(writes,"MSS32.dll","_AIL_start_stream@4",reinterpret_cast<void*>(&stream_start),reinterpret_cast<void**>(&real_stream));
        }
        switch06::win::require(switch06::win::transact(writes),"SW08 complete import transaction");
        switch06::win::require(server.start(self),"SW08 endpoint");configured=true;kja_reportupd01::track_exit=true;line("ENDPOINT_READY version=3 default_off=1");
    }catch(...){line("CONFIG_REFUSED original_game_preserved=1");}
}
inline bool peer_absent(){return !initialized||(!peer05_worker.thread&&job_empty()&&!external_ja&&ipc::count()==0);}
inline BOOL __stdcall quiesce_port(){return GetCurrentThreadId()==ui_thread&&stop_workers();}
inline BOOL __stdcall resume_port(std::uint64_t g){return GetCurrentThreadId()==ui_thread&&acquire_native(g);}
inline bool quarantined(){
    if(enrolled)return suppressed();auto m=GetModuleHandleW(L"switch06_boot_v001.dll");if(!m)return false;
    auto enabled=reinterpret_cast<switch06::BridgeEnabled>(GetProcAddress(m,"Switch06BridgeEnabled"));return !enabled||!enabled();
}
inline bool frame(){
    auto m=GetModuleHandleW(L"switch06_boot_v001.dll");
    if(m){auto bind=reinterpret_cast<switch06::RegisterBridge>(GetProcAddress(m,"Switch06RegisterBridge"));
        static const switch06::BridgePorts ports{sizeof(switch06::BridgePorts),switch06::abi,1,&switch06_observe_idle,&switch06_observe_peer_absent,&quiesce_port,&resume_port,&switch07_select_own_tab,&switch07_own_tab,&switch07_native_action,&switch07_restart};
        if(bind)bind(&ports);}
    if(own_window())configure();tick();
    if(configured&&early)early(1,&early_pump);
    if(enrolled&&early&&journal&&native::read32(journal->armed[index(side)])==1)early(7,&early_pump);
    return quarantined();
}
inline bool offer(unsigned source,unsigned target,switch06::Action action,std::uint32_t safety){
    if(!enrolled||owner_lost||source!=unsigned(side)||target!=unsigned(other(side)))return false;
    if(offer_seq)return true;
    const bool accepted=offers.offer(next_offer,Side(target),action,true,switch06::active_idle(safety));
    if(accepted){++next_offer;line("OFFER_ACCEPTED original_callback_suppressed=1");}return accepted;
}
}
