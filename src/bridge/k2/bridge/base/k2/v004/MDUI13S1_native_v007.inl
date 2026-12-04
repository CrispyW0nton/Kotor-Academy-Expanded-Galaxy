// Included once inside the bridge namespace, immediately after INPUT02b glue.
// No new detours, keyboard hooks, mode-switch implementation, holster path or damage calls.
bool foreground();
const char* md13s1_native_guide();
bool md13s1_guide=false,md13s1_volume=false,md13s1_hud=false,md13s1_emotes=false,md13s1_gamepad=false;
// GRENPAD53 (Dec 3 2026, director: "there is no real keybinding for throwing grenades or selecting/scrolling through grenades"):
// LT + RB = the grenade key, LT + D-pad left / right = previous / next grenade. grenpad53_dik_now is written by the grenade
// frame (0 = the grenade key is off); grenpad53_step is taken there.
bool grenpad53_on=true,grenpad53_held=false;int grenpad53_dik_now=0;volatile LONG grenpad53_step=0;
// MEDPAD53 (Dec 3 2026, director: "on the controller pad there is no quick button for medpacs or stims (the 3 slot)"):
// LT + D-pad up = quick slot key 3 (medical items), LT + D-pad down = key 4 (stims, shields). The press is handed to the
// quick-slot frame (medpad53_want, one bit per slot), which gives the slot the same click as the mouse. [kja] medpad53.
bool medpad53_on=true,medpad53_layer=false;volatile LONG medpad53_want=0;
int md13s1_master=100,md13s1_pad_index=0,md13s1_look_rate=1800;
uint64_t md13s1_pad_used=0;
uint64_t md13s1_pad_ms=0;uint32_t md13s1_pad_dx=0,md13s1_pad_dy=0,md13s1_pad_wheel=0;
float md13s1_frac_x=0,md13s1_frac_y=0;
kja_mdui13s1::Pad md13s1_pad;
kja_mdui13s1::PadResult md13s1_pad_result;
kja_mdui13s1::PadChannel md13s1_pad_channel;
HMODULE md13s1_xinput=nullptr;
using MDUI13S1_GetState=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
MDUI13S1_GetState md13s1_get_state=nullptr;
// PAD53 v003: a keypad attached to the controller whose driver reports its keys through XInput. Own struct: the SDK one is
// only declared for Windows 8+ targets. Keypads that Windows sees as a keyboard need none of this.
struct Pad53Keystroke{WORD VirtualKey;WCHAR Unicode;WORD Flags;BYTE UserIndex;BYTE HidCode;};
using MDUI13S1_GetKeystroke=DWORD(WINAPI*)(DWORD,DWORD,Pad53Keystroke*);
MDUI13S1_GetKeystroke md13s1_get_keystroke=nullptr;
bool md13s1_keypad=true,md13s1_keypad_down[256]{};
bool md13s1_menu=true;int md13s1_cursor_rate=1100; // PAD53 v005 (the layer itself sits in front of md13s1_pad_poll)
int md13s1_menu_mode=0;bool md13s1_hide_pad=true; // PAD53 v006: 0 = our cursor, 1 = KOTOR selection
bool md13s1_classic_pad=true,md13s1_world_any=false; // PAD53 v009: classic play by the pad; in the world (pause included), set by md13s1_pad_poll
wchar_t md13s1_pad_file[MAX_PATH]{}; // patches\kja_pad53.ini: the player's own controller choices, written by the game
void md13s1_keypad_poll(){
    if(!md13s1_keypad||!md13s1_get_keystroke)return;
    Pad53Keystroke k{};
    for(int n=0;n<16&&md13s1_get_keystroke(DWORD(md13s1_pad_index),0,&k)==ERROR_SUCCESS;++n){
        const unsigned vk=k.VirtualKey;
        if(vk==0||vk>=0x100)continue; // 0x5800.. = the pad's own buttons (VK_PAD_*), read through XInputGetState
        const bool up=(k.Flags&0x0002)!=0; // XINPUT_KEYSTROKE_KEYUP
        if(!foreground()){md13s1_keypad_down[vk]=false;continue;}
        // Down already and not by us = the keypad is a keyboard too and Windows delivered the key: never type it twice.
        if(!up&&!md13s1_keypad_down[vk]&&(GetAsyncKeyState(int(vk))&0x8000))continue;
        if(up&&!md13s1_keypad_down[vk])continue;
        const UINT scan=MapVirtualKeyW(vk,MAPVK_VK_TO_VSC);if(!scan)continue;
        INPUT in{};in.type=INPUT_KEYBOARD;in.ki.wScan=WORD(scan);in.ki.dwFlags=KEYEVENTF_SCANCODE|(up?KEYEVENTF_KEYUP:0);
        if(SendInput(1,&in,sizeof(in))!=1)continue;
        static bool once=false;if(!once){once=true;log("PAD53 keypad key seen vk=%u route=xinput",vk);}
        md13s1_keypad_down[vk]=!up;
    }
}
void md13s1_configure(const wchar_t* ini){
    md13s1_guide=GetPrivateProfileIntW(L"kja",L"md13s1_combat_guide",0,ini)!=0;
    md13s1_volume=GetPrivateProfileIntW(L"kja",L"md13s1_volume",0,ini)!=0;
    md13s1_hud=GetPrivateProfileIntW(L"kja",L"md13s1_hud",0,ini)!=0;
    md13s1_emotes=GetPrivateProfileIntW(L"kja",L"md13s1_emotes",0,ini)!=0;
    // PAD53 v004: own key. Every shipped kja_bridge.ini has md13s1_gamepad=0 written out (the old default), so that line cannot
    // mean "the player turned it off"; with it the pad stayed off after the update. pad53_gamepad=0 turns the pad off.
    md13s1_gamepad=GetPrivateProfileIntW(L"kja",L"pad53_gamepad",1,ini)!=0;
    fppad53_actions=GetPrivateProfileIntW(L"kja",L"fppad53_actions",1,ini)!=0; // FPPAD53
    grenpad53_on=GetPrivateProfileIntW(L"kja",L"grenpad53",1,ini)!=0; // GRENPAD53
    medpad53_on=GetPrivateProfileIntW(L"kja",L"medpad53",1,ini)!=0; // MEDPAD53
    md13s1_master=kja_mdui13s1::percent(int(GetPrivateProfileIntW(L"kja",L"md13s1_master_pct",100,ini)));
    md13s1_pad_index=(std::min)(3,int(GetPrivateProfileIntW(L"kja",L"md13s1_pad_index",0,ini)));
    md13s1_look_rate=(std::max)(100,(std::min)(6000,int(GetPrivateProfileIntW(L"kja",L"md13s1_look_counts_per_s",1800,ini))));
    if(md13s1_gamepad){
        // Absolute System32 path, no DLL search in the game directory and no additional import library.
        wchar_t dll[MAX_PATH]{};const UINT n=GetSystemDirectoryW(dll,MAX_PATH);
        if(n&&n<MAX_PATH-16){wcscat_s(dll,L"\\xinput1_4.dll");md13s1_xinput=LoadLibraryW(dll);}
        if(md13s1_xinput)md13s1_get_state=reinterpret_cast<MDUI13S1_GetState>(GetProcAddress(md13s1_xinput,"XInputGetState"));
        if(!md13s1_get_state){md13s1_gamepad=false;log("MDUI13S1 gamepad refused why=xinput1_4_unavailable native_K2_unchanged=1");}
        md13s1_keypad=GetPrivateProfileIntW(L"kja",L"md13s1_keypad",1,ini)!=0; // PAD53 v003
        if(md13s1_xinput)md13s1_get_keystroke=reinterpret_cast<MDUI13S1_GetKeystroke>(GetProcAddress(md13s1_xinput,"XInputGetKeystroke"));
        log("PAD53 keypad=v003 xinput_route=%d",int(md13s1_gamepad&&md13s1_keypad&&md13s1_get_keystroke!=nullptr));
        md13s1_menu=GetPrivateProfileIntW(L"kja",L"pad53_menu",1,ini)!=0; // PAD53 v005
        md13s1_cursor_rate=(std::max)(200,(std::min)(4000,int(GetPrivateProfileIntW(L"kja",L"pad53_cursor_px_per_s",1100,ini))));
        log("PAD53 menu=v005 enabled=%d cursor_px_per_s=%d",int(md13s1_gamepad&&md13s1_menu),md13s1_cursor_rate);
        md13s1_hide_pad=GetPrivateProfileIntW(L"kja",L"pad53_hide_from_game",1,ini)!=0; // PAD53 v006
        md13s1_menu_mode=GetPrivateProfileIntW(L"kja",L"pad53_menu_mode",0,ini)!=0?1:0;
        md13s1_classic_pad=GetPrivateProfileIntW(L"kja",L"pad53_classic_play",1,ini)!=0; // PAD53 v009
        {wcscpy_s(md13s1_pad_file,ini);wchar_t* slash=wcsrchr(md13s1_pad_file,L'\\');
         if(slash&&size_t(slash-md13s1_pad_file)<MAX_PATH-16)wcscpy_s(slash+1,16,L"kja_pad53.ini");else md13s1_pad_file[0]=0;}
        if(md13s1_pad_file[0])md13s1_menu_mode=GetPrivateProfileIntW(L"pad",L"menu_mode",md13s1_menu_mode,md13s1_pad_file)!=0?1:0;
        log("PAD53 v006 menu_mode=%s hide_from_game=%d switch=right_stick_click map=part1 firemode=dpad_up swap=hold_view pause=menu_tap",md13s1_menu_mode?"kotor_selection":"cursor",int(md13s1_hide_pad));
    }
    kja_optmenu13p::guide_text=md13s1_guide?&md13s1_native_guide:nullptr;
    kja_optmenu13p::option_count=kja_optmenu13p::all_options-(md13s1_guide?0:1);
    log("MDUI13S1 config guide=%d volume=%d hud=%d emotes=%d gamepad=%d master_pct=%d PAD53=v004 gamepad_key=pad53_gamepad old_key=%d",
        int(md13s1_guide),int(md13s1_volume),int(md13s1_hud),int(md13s1_emotes),int(md13s1_gamepad),md13s1_master,
        int(GetPrivateProfileIntW(L"kja",L"md13s1_gamepad",-1,ini)));
}
// DRAWMOVE53 (Dec 3 2026): a flourish no longer switches the pad off, so looking stays alive and the sticks need no re-centring
// afterwards. What a full-body flourish holds back is held back where the keyboard's is: the key state sent to JA, and the
// stick's movement in md13s1_pad_publish.
bool md13s1_pad_live(){return md13s1_gamepad&&control.active&&control.requested&&host.player_valid&&host.foreground&&
    !host.gui&&!host.paused&&!host.scripted_reason&&!control.lease_now()&&!classic_cursor&&output.player_owner==KJA_OWNER_JA&&
    control.combat_mode==KJA_COMBAT_ACTION&&!kja_rageanim::withhold()&&!kja_throw::yielding()&&!kja_item_runtime::animation.live();}
// PAD53 v005 (Dec 3 2026): the pad as a mouse wherever it does not drive the JA player (main menu, character creation, menus,
// dialogue, pause, classic mode). Left stick = cursor, right stick = slow cursor, A = left click, X = right click, B = Escape,
// D-pad up / down = wheel; Start = Escape everywhere. Real cursor + clicks through SendInput, only while the game is in front.
// PAD53 v006 (Dec 3 2026): KOTOR II has its own controller interface. It lists the game controllers once at start through
// DirectInput and then, every frame, turns each change of the pad's state into its own events (decomp: 0x730750, 0x731390). With a
// pad plugged in it acted on every button next to our layer (selection stepping, D-pad quick menu, dialogue). So its read of the pad
// returns "at rest" unless the player picked "KOTOR selection" for the menus. Hook = slot 9 (GetDeviceState) of the system dinput8
// device table; only reads of game-controller devices are touched, and only once an XInput pad has been seen.
extern const char* (*modcov_wait_note)();
uint64_t md13s1_note_until=0;char md13s1_note_text[96]{};
const char* (*md13s1_note_prev)()=nullptr;
const char* md13s1_note(){
    if(GetTickCount64()<md13s1_note_until)return md13s1_note_text;
    return md13s1_note_prev&&md13s1_note_prev!=md13s1_note?md13s1_note_prev():nullptr;
}
namespace pad53_di {
using GetState=HRESULT(__stdcall*)(void*,DWORD,void*);
struct Dev{void* self;bool pad;bool rest_ok;DWORD rest_size;unsigned calls;uint8_t rest[512];};
Dev devs[8]{};int dev_count=0;GetState real_state[4]{};void** table[4]{};int tables=0;
volatile LONG hide=0;bool xinput_rest=false;unsigned pad_reads=0,pad_size=0,hidden_reads=0;
bool is_pad(void* self){
    DWORD caps[11]{};caps[0]=sizeof(caps); // DIDEVCAPS
    using Caps=HRESULT(__stdcall*)(void*,void*);
    const HRESULT hr=reinterpret_cast<Caps>((*reinterpret_cast<void***>(self))[3])(self,caps);
    const DWORD type=caps[2]&0xff;return hr==0&&type>=0x14&&type<=0x18; // joystick, gamepad, driving, flight, first person
}
Dev* lookup(void* self){
    for(int i=0;i<dev_count;++i)if(devs[i].self==self){Dev& d=devs[i];
        if((++d.calls&0xff)==0){const bool pad=is_pad(self);if(pad!=d.pad){d.pad=pad;d.rest_ok=false;}} // the address may be another device now
        return &d;}
    if(dev_count>=8)return nullptr;
    Dev& d=devs[dev_count];d.self=self;d.rest_ok=false;d.rest_size=0;d.calls=0;d.pad=is_pad(self);++dev_count;return &d;
}
void after_state(void* self,DWORD cb,void* data){
    __try{
        if(!data||(cb!=272&&cb!=80))return; // DIJOYSTATE2 / DIJOYSTATE only: a mouse (16 / 20) or keyboard (256) read is never touched
        Dev* d=lookup(self);if(!d||!d->pad)return;
        ++pad_reads;pad_size=cb;
        if(xinput_rest&&(!d->rest_ok||d->rest_size!=cb)){memcpy(d->rest,data,cb);d->rest_size=cb;d->rest_ok=true;} // taken once: a constant picture
        if(!hide)return;
        ++hidden_reads;
        if(d->rest_ok&&d->rest_size==cb)memcpy(data,d->rest,cb);
        else{uint8_t* p=static_cast<uint8_t*>(data);memset(p+32,0xff,16);memset(p+48,0,cb==272?128:32);} // no picture yet: D-pad centred, no buttons
    }__except(EXCEPTION_EXECUTE_HANDLER){}
}
HRESULT __stdcall state0(void* s,DWORD cb,void* p){const HRESULT hr=real_state[0](s,cb,p);if(hr==0)after_state(s,cb,p);return hr;}
HRESULT __stdcall state1(void* s,DWORD cb,void* p){const HRESULT hr=real_state[1](s,cb,p);if(hr==0)after_state(s,cb,p);return hr;}
HRESULT __stdcall state2(void* s,DWORD cb,void* p){const HRESULT hr=real_state[2](s,cb,p);if(hr==0)after_state(s,cb,p);return hr;}
HRESULT __stdcall state3(void* s,DWORD cb,void* p){const HRESULT hr=real_state[3](s,cb,p);if(hr==0)after_state(s,cb,p);return hr;}
bool patch(void* dev){
    void** v=*reinterpret_cast<void***>(dev);
    static void* const hooks[4]={reinterpret_cast<void*>(&state0),reinterpret_cast<void*>(&state1),reinterpret_cast<void*>(&state2),reinterpret_cast<void*>(&state3)};
    for(int i=0;i<tables;++i)if(table[i]==v)return true;
    for(int i=0;i<4;++i)if(v[9]==hooks[i])return true;
    if(tables>=4)return false;
    DWORD old=0;if(!VirtualProtect(v+9,sizeof(void*),PAGE_READWRITE,&old))return false;
    const int n=tables;real_state[n]=reinterpret_cast<GetState>(v[9]);table[n]=v;++tables;
    v[9]=hooks[n];VirtualProtect(v+9,sizeof(void*),old,&old);return true;
}
BOOL __stdcall first_pad(const void* instance,void* out){memcpy(out,static_cast<const uint8_t*>(instance)+4,sizeof(GUID));return FALSE;} // guidInstance; stop
bool install(){
    if(tables)return true;
    static bool tried=false;if(tried)return false;tried=true;
    __try{
        // The system library by its full path: a dinput8.dll beside the game (a proxy) hands its own calls on to this one.
        wchar_t dll[MAX_PATH]{};const UINT n=GetSystemDirectoryW(dll,MAX_PATH);if(!n||n>=MAX_PATH-16)return false;
        wcscat_s(dll,L"\\dinput8.dll");HMODULE m=LoadLibraryW(dll);if(!m)return false;
        using Create=HRESULT(WINAPI*)(HINSTANCE,DWORD,const GUID*,void**,void*);
        const auto create=reinterpret_cast<Create>(GetProcAddress(m,"DirectInput8Create"));if(!create)return false;
        static const GUID iid[2]={{0xBF798030,0x483A,0x4DA2,{0xAA,0x99,0x5D,0x64,0xED,0x36,0x97,0x00}},{0xBF798031,0x483A,0x4DA2,{0xAA,0x99,0x5D,0x64,0xED,0x36,0x97,0x00}}};
        static const GUID mouse={0x6F1D2B60,0xD5A0,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};
        using CreateDevice=HRESULT(__stdcall*)(void*,const GUID*,void**,void*);using Release=ULONG(__stdcall*)(void*);
        using Enum=HRESULT(__stdcall*)(void*,DWORD,BOOL(__stdcall*)(const void*,void*),void*,DWORD);
        for(int k=0;k<2;++k){ // the ANSI and the wide interface; the system mouse and the first attached game controller
            void* di=nullptr;if(create(GetModuleHandleW(nullptr),0x0800,&iid[k],&di,nullptr)!=0||!di)continue;
            void** dv=*reinterpret_cast<void***>(di);GUID pad{};const GUID none{};
            reinterpret_cast<Enum>(dv[4])(di,4,first_pad,&pad,1); // DI8DEVCLASS_GAMECTRL, DIEDFL_ATTACHEDONLY
            const GUID* want[2]={&mouse,memcmp(&pad,&none,sizeof(GUID))?&pad:nullptr};
            for(int j=0;j<2;++j){void* dev=nullptr;
                if(want[j]&&reinterpret_cast<CreateDevice>(dv[3])(di,want[j],&dev,nullptr)==0&&dev){
                    patch(dev);reinterpret_cast<Release>((*reinterpret_cast<void***>(dev))[2])(dev);}}
            reinterpret_cast<Release>(dv[2])(di);}
    }__except(EXCEPTION_EXECUTE_HANDLER){}
    return tables>0;
}
}
// PAD53 v006, the approved map part 1: a tap, double click or hold becomes a short press of the key the player bound to another
// action. A real key press (not only our key table), so the game, the bridge and JA all see what the keyboard key gives them.
enum{Pad53Camera,Pad53Dash,Pad53Prev,Pad53Next,Pad53Swap,Pad53Saber,Pad53Grenade,Pad53Keys};
struct Pad53Key{const char* action;bool down;int dik;};
Pad53Key md13s1_keys[Pad53Keys]={{"camera",false,0},{"mddash",false,0},{"targetprev",false,0},{"targetnext",false,0},{"action265",false,0},{"saber",false,0},{"grenade",false,0}};
uint64_t md13s1_pulse[Pad53Keys]{};
// PAD53 v008 (Dec 3 2026, director: "there doesn't seem to be a button for switch weapons"): hold View = the game's own
// "switch weapons" key (H unless the player moved it), pressed as a real key like the other gestures.
int md13s1_swap_dik(){
    for(int k=1;k<0x100;++k)if(input01.action[kja_input::Action][k].rfind("action265:",0)==0)return k;
    return -1;
}
void md13s1_key_send(int dik,bool up){
    INPUT in{};in.type=INPUT_KEYBOARD;in.ki.wScan=WORD(dik&0x7f);
    in.ki.dwFlags=KEYEVENTF_SCANCODE|((dik&0x80)?KEYEVENTF_EXTENDEDKEY:0)|(up?KEYEVENTF_KEYUP:0);SendInput(1,&in,sizeof(in));
}
void md13s1_key_want(int i,bool want){
    Pad53Key& k=md13s1_keys[i];if(want==k.down)return;
    if(want){const int dik=i==Pad53Swap?md13s1_swap_dik():i==Pad53Grenade?grenpad53_dik_now:input01.special(k.action);if(dik<=0||dik>=0x100||!foreground())return; // a mouse button binding: our key table only
        md13s1_key_send(dik,false);k.dik=dik;k.down=true;}
    else{md13s1_key_send(k.dik,true);k.down=false;}
}
// MEDPAD53: in the world, in JKA play and in KOTOR play alike. What is held when the world starts waits for its release.
void medpad53_poll(const XINPUT_STATE* xs,bool world){
    using namespace kja_mdui13s1;
    static unsigned prior=0,told=0;static bool was=false;
    const bool on=xs&&world&&medpad53_on&&foreground();
    const unsigned b=on?unsigned(xs->Gamepad.wButtons):0u;
    const bool lt=on&&xs->Gamepad.bLeftTrigger>30;
    const unsigned down=was?(b&~prior):0u;
    medpad53_layer=lt;
    if(lt&&(down&(PadUp|PadDown))){
        const LONG bit=(down&PadUp)?2:4; // slot index 1 = medical items (key 3), 2 = stims and shields (key 4)
        InterlockedOr(&medpad53_want,bit);
        if(told<8){++told;log("MEDPAD53 pad press key=%d",bit==2?3:4);}
    }
    prior=b;was=on;
}
bool fppad53_pad_y_direct=false,fppad53_pad_y_edge=false;
void md13s1_gestures(const XINPUT_STATE* xs,bool play){
    using namespace kja_mdui13s1;
    static unsigned prior=0;static bool was_play=false,view_clean=false,r3_fired=false,saber=false,told=false;
    static uint64_t view_at=0,l3_at=0,r3_at=0;
    static bool view_held=false; // PAD53 v008
    const uint64_t now=GetTickCount64();
    const unsigned b=xs&&play?unsigned(xs->Gamepad.wButtons):0u;
    if(!was_play){view_clean=false;r3_at=0;l3_at=0;} // what is held when play starts waits for its release
    const unsigned down=was_play?(b&~prior):0u,up=prior&~b;
    if(down&PadBack){view_at=now;view_clean=true;view_held=false;}
    if(b&PadStart)view_clean=false; // View + Menu stays the combat mode switch
    if((b&PadBack)&&view_clean&&!view_held&&now-view_at>=400){view_held=true;md13s1_pulse[Pad53Swap]=now+120; // PAD53 v008: hold View
        log("PAD53 v008 weapon switch by the pad key=%d",md13s1_swap_dik());}
    if((up&PadBack)&&play&&view_clean&&now-view_at<400)md13s1_pulse[Pad53Camera]=now+120;
    if(down&PadL3){if(l3_at&&now-l3_at<350){md13s1_pulse[Pad53Dash]=now+120;l3_at=0;}else l3_at=now;}
    if(down&PadR3){r3_at=now;r3_fired=false;}
    if((b&PadR3)&&r3_at&&!r3_fired&&now-r3_at>=350){r3_fired=true;md13s1_pulse[Pad53Prev]=now+120;}
    if((up&PadR3)&&play&&r3_at&&!r3_fired)md13s1_pulse[Pad53Next]=now+120;
    if(!(b&PadR3))r3_at=0;
    if(down&PadY){
        saber=true;
        fppad53_pad_y_direct=fppad53_actions&&holster13s1::enabled;
        fppad53_pad_y_edge=fppad53_pad_y_direct&&(md13s1_pad_result.held&PadY);
    }
    if(!(b&PadY)){saber=false;fppad53_pad_y_direct=false;}
    {static bool gren53=false;static unsigned gren53_told=0; // GRENPAD53
     const bool lt=xs&&play&&grenpad53_on&&xs->Gamepad.bLeftTrigger>30;
     if(lt&&(down&PadRB)){gren53=true;if(gren53_told<8){++gren53_told;log("GRENPAD53 throw key by the pad dik=%d",grenpad53_dik_now);}}
     if(!(b&PadRB))gren53=false;
     if(lt&&(down&(PadLeft|PadRight)))InterlockedExchange(&grenpad53_step,(down&PadRight)?1:-1);
     grenpad53_held=gren53;}
    for(int i=0;i<Pad53Saber;++i){const bool on=play&&now<md13s1_pulse[i];
        if(on&&!md13s1_keys[i].down&&!told){told=true;log("PAD53 v006 gesture key action=%s",md13s1_keys[i].action);}
        md13s1_key_want(i,on);}
    md13s1_key_want(Pad53Saber,saber&&!fppad53_pad_y_direct);
    md13s1_key_want(Pad53Grenade,grenpad53_held); // GRENPAD53
    prior=b;was_play=play;
}
void md13s1_menu_mouse(DWORD flags,LONG x,LONG y,DWORD data){INPUT in{};in.type=INPUT_MOUSE;in.mi.dwFlags=flags;in.mi.dx=x;in.mi.dy=y;in.mi.mouseData=data;SendInput(1,&in,sizeof(in));}
void md13s1_menu_escape(bool up){INPUT in{};in.type=INPUT_KEYBOARD;in.ki.wScan=1;in.ki.dwFlags=KEYEVENTF_SCANCODE|(up?KEYEVENTF_KEYUP:0);SendInput(1,&in,sizeof(in));}
// JA action play (the pad drives the player there) also covers its short withholds (flourish, rage, throw, item use, lease), so a
// button pressed in a fight can never turn into a mouse click.
bool md13s1_menu_wanted(){
    const bool action_play=control.requested&&control.combat_mode==KJA_COMBAT_ACTION&&host.player_valid&&!host.gui&&!host.paused&&
        !host.scripted_reason&&!classic_cursor;
    return !action_play;
}
void md13s1_menu_layer(const XINPUT_STATE* xs){
    using namespace kja_mdui13s1;
    static bool lmb=false,rmb=false,esc=false,seen=false,was=false,moved=false,clicked=false;static unsigned blocked=0;
    static float fx=0,fy=0;static uint64_t last=0,wheel_next=0;
    if(bool(xs!=nullptr)!=seen){seen=xs!=nullptr;log(seen?"PAD53 pad connected slot=%d":"PAD53 pad lost slot=%d",md13s1_pad_index);
        if(seen&&md13s1_hide_pad){const bool ok=pad53_di::install();log("PAD53 v006 game_device_hook=%d tables=%d",int(ok),pad53_di::tables);}}
    const uint64_t now=GetTickCount64();
    const bool front=xs&&foreground();
    const bool menu_state=md13s1_menu_wanted();
    // PAD53 v010 (Dec 3 2026, director: "I can't use the controller on the main menu right now"): in KOTOR selection mode the
    // pad was left to the game's own controller interface even when the game is not reading a controller at all (a pad
    // switched on after the game started: the game only looks for controllers at start). There our cursor takes over by
    // itself; the chosen mode is kept and applies again as soon as the game reads the pad.
    static unsigned reads_seen=0;static uint64_t reads_at=0;static int cursor_why=-1;
    if(pad53_di::pad_reads!=reads_seen){reads_seen=pad53_di::pad_reads;reads_at=now;}
    // 18:27 "Set up our custom main menu to be compatible with kotor selection": no world is NOT a reason for the cursor;
    // KOTOR selection stays on the main menu whenever the game reads the pad there.
    const bool game_listens=reads_at&&now-reads_at<1500;
    const bool cursor_mode=md13s1_menu_mode==0||!game_listens;
    {const int why=(md13s1_menu_mode==0?0:!game_listens?2:3)+(host.player_valid?0:4);static unsigned why_told=0;
        if(xs&&why!=cursor_why){cursor_why=why;
            if(why_told<16){++why_told;log("PAD53 v010 menus=%s why=%s reads=%u world=%d",cursor_mode?"cursor":"kotor_selection",
                (why&3)==0?"chosen":(why&3)==2?"game_not_reading":"chosen_selection",pad53_di::pad_reads,int(host.player_valid));}}}
    // PAD53 v009: classic play = JKA mode off, in the world; there the pad presses the game's own keys (end of this function)
    // v009b: with JKA mode on, the game driving the player in the world (classic combat mode, or the JKA layer away for more
    // than half a second) is classic play too; pause, menus, dialogue and the cursor request keep the chosen menu mode
    static uint64_t k2_side_since=0;
    const bool k2_side=control.requested&&!host.paused&&!classic_cursor&&md13s1_world_any&&
        (control.combat_mode!=KJA_COMBAT_ACTION||output.player_owner!=KJA_OWNER_JA||!control.active);
    if(!k2_side)k2_side_since=0;else if(!k2_side_since)k2_side_since=now;
    const bool classic_base=xs&&md13s1_classic_pad&&md13s1_world_any&&(!control.requested||(k2_side&&now-k2_side_since>=500));
    const bool classic_world=classic_base&&!host.paused;
    static bool classic_pause_req=false,st_classic=false;
    { // PAD53 v006: the game's own controller interface gets the pad only outside JKA play and only in "KOTOR selection" mode
        static int rest_frames=0;static bool told=false,told_hidden=false;
        const XINPUT_GAMEPAD g=xs?xs->Gamepad:XINPUT_GAMEPAD{};
        const bool rest=xs&&!g.wButtons&&g.bLeftTrigger<30&&g.bRightTrigger<30&&g.sThumbLX>-7849&&g.sThumbLX<7849&&g.sThumbLY>-7849&&
            g.sThumbLY<7849&&g.sThumbRX>-7849&&g.sThumbRX<7849&&g.sThumbRY>-7849&&g.sThumbRY<7849;
        rest_frames=rest?(std::min)(rest_frames+1,1000):0;
        pad53_di::xinput_rest=rest_frames>=3;
        const LONG want=xs&&md13s1_hide_pad&&(cursor_mode||!menu_state||classic_base)?1:0;
        const LONG was_hidden=pad53_di::hide;
        if(!xs||(want&&!was_hidden))pad53_di::hide=want; // hiding starts at once: the game sees everything let go
        else if(!want&&was_hidden&&rest_frames>=3)pad53_di::hide=0; // showing waits for a pad at rest: the press that opened a menu stays ours
        if(xs&&pad53_di::hide!=was_hidden)log("PAD53 v006 game_sees_pad=%d menu_mode=%s menu_state=%d",int(!pad53_di::hide),
            md13s1_menu_mode?"kotor_selection":"cursor",int(menu_state));
        if(modcov_wait_note!=md13s1_note){md13s1_note_prev=modcov_wait_note;modcov_wait_note=md13s1_note;}
        if(!told&&pad53_di::pad_reads){told=true;log("PAD53 v006 the game reads its own controller device size=%u",pad53_di::pad_size);}
        if(!told_hidden&&pad53_di::hidden_reads){told_hidden=true;log("PAD53 v006 the game's own controller read now returns the pad at rest");}
    }
    if(!md13s1_menu)return;
    { // PAD53 v006: a click on the right stick in any menu switches between our cursor and KOTOR's own selection
        static bool was_r3=false;
        const bool r3=front&&(xs->Gamepad.wButtons&PadR3)!=0;
        if(r3&&!was_r3&&menu_state){
            md13s1_menu_mode^=1;md13s1_note_until=now+3500;
            strcpy_s(md13s1_note_text,md13s1_menu_mode?(game_listens?"Controller menus: KOTOR selection (click the right stick to switch)":
                "Controller menus: cursor (the game is not reading this controller)"):
                "Controller menus: cursor (click the right stick to switch)");
            if(md13s1_pad_file[0])WritePrivateProfileStringW(L"pad",L"menu_mode",md13s1_menu_mode?L"1":L"0",md13s1_pad_file);
            log("PAD53 v006 menu_mode=%s by the pad",md13s1_menu_mode?"kotor_selection":"cursor");}
        was_r3=r3;
    }
    const bool live=front&&menu_state&&cursor_mode&&!classic_world;
    const unsigned raw=front?unsigned(xs->Gamepad.wButtons):0u;
    unsigned b=live?raw:0u;
    if(live&&!was)blocked=b; // what is down when the layer takes over waits for its release
    blocked&=b;b&=~blocked;was=live;
    float dx=0,dy=0;
    if(live){
        const float ax[4]={float(xs->Gamepad.sThumbLX)/32767.f,float(xs->Gamepad.sThumbLY)/32767.f,float(xs->Gamepad.sThumbRX)/32767.f,float(xs->Gamepad.sThumbRY)/32767.f};
        for(int i=0;i<2;++i){const float x=ax[2*i],y=ax[2*i+1],m=sqrtf(x*x+y*y);if(m<.24f)continue;
            const float t=(std::min)(1.f,(m-.24f)/.76f),k=(.15f*t+.85f*t*t)*(i?.35f:1.f)/m;dx+=x*k;dy-=y*k;}
    }
    const float dt=last&&now>=last?float((std::min)(now-last,100ull))*.001f:0.f;last=now;
    if(live){fx+=dx*float(md13s1_cursor_rate)*dt;fy+=dy*float(md13s1_cursor_rate)*dt;}else fx=fy=0;
    const int mx=int(fx),my=int(fy);fx-=float(mx);fy-=float(my);
    if(mx||my){md13s1_menu_mouse(MOUSEEVENTF_MOVE,mx,my,0);if(!moved){moved=true;log("PAD53 menu cursor moved by the pad");}}
    const bool want_l=(b&PadA)!=0,want_r=(b&PadX)!=0;
    if(want_l!=lmb){md13s1_menu_mouse(want_l?MOUSEEVENTF_LEFTDOWN:MOUSEEVENTF_LEFTUP,0,0,0);lmb=want_l;
        if(want_l&&!clicked){clicked=true;log("PAD53 menu click by the pad");}}
    if(want_r!=rmb){md13s1_menu_mouse(want_r?MOUSEEVENTF_RIGHTDOWN:MOUSEEVENTF_RIGHTUP,0,0,0);rmb=want_r;}
    // v006: in KOTOR selection mode the game owns Menu (Start) outside JKA play
    // PAD53 v008 (Dec 3 2026, director: "There is also no button to pause the game"): in the world (playing or paused, no menu
    // or dialogue open, and the pad not handed to the game's own selection mode) a tap on Menu is the pause key's own request;
    // holding Menu 0.4 s opens the game menu. In a menu Menu stays Back / close at once. View + Menu stays the mode switch.
    static bool st_was=false,st_world=false,st_long=false,st_chord=false;static uint64_t st_at=0;
    const bool st=(raw&PadStart)!=0;
    if(st&&!st_was){st_at=now;st_long=st_chord=false;
        st_classic=classic_base&&!control.requested;
        st_world=st_classic||((cursor_mode||!menu_state)&&control.requested&&host.player_valid&&!host.gui&&!host.scripted_reason);}
    if(st&&(raw&PadBack))st_chord=true;
    if(st&&st_world&&!st_chord&&now-st_at>=400)st_long=true;
    if(!st&&st_was&&st_world&&!st_chord&&!st_long&&front){
        if(st_classic)classic_pause_req=true; // PAD53 v009: with JKA mode off the game's own pause key
        else{InterlockedExchange(&pause_pending,1);log("PAD53 v008 pause by the pad");}}
    st_was=st;
    const bool want_esc=(b&PadB)!=0||(st&&!st_chord&&(st_world?st_long:(cursor_mode||!menu_state)));
    if(want_esc!=esc){md13s1_menu_escape(!want_esc);esc=want_esc;}
    const int w=((b&PadUp)?1:0)-((b&PadDown)?1:0);
    if(!w)wheel_next=0;
    else if(now>=wheel_next){md13s1_menu_mouse(MOUSEEVENTF_WHEEL,0,0,DWORD(w*120));wheel_next=now+(wheel_next?110:300);}
    // PAD53 v009 (Dec 3 2026, director: "the controller input did not work at all while in kotor classic mode"): with JKA mode
    // off the pad was a mouse (cursor mode) or was left to the game's own controller interface (KOTOR selection), and neither
    // moved the player. In classic play in the world the pad presses the game's own keys, read from swkotor2.ini [Keymapping]:
    // left stick = move and strafe, right stick = turn, A = default action, LB / RB or D-pad left / right = previous / next
    // target, Y = switch weapons, tap Menu = pause, hold Menu = game menu. Menus, dialogue and pause keep the chosen menu mode.
    {
        struct ClassicKey{const wchar_t* id;int code;int dik;bool down;};
        static ClassicKey ck[11]={{L"Action280A",73,0,false},{L"Action280B",69,0,false},{L"Action281A",76,0,false},{L"Action281B",53,0,false},
            {L"Action284A",51,0,false},{L"Action284B",54,0,false},{L"Action239",68,0,false},{L"Action243",67,0,false},{L"Action244",55,0,false},
            {L"Action265",58,0,false},{L"Action241",87,0,false}};
        static bool cw_was=false,cb_was=false,pause_down=false;static unsigned cw_blocked=0,told=0;static uint64_t pause_up=0;
        const bool cw=classic_world&&front;
        if((cw&&!cw_was)||(classic_base&&!cb_was)){
            for(auto& k:ck){if(k.down)continue;const int code=GetPrivateProfileIntW(L"Keymapping",k.id,k.code,game_ini);
                k.dik=code>=0&&code<110?int(kja_input::native_dik[code]):0;}
            if(cw&&!cw_was){cw_blocked=raw;
                if(told<8){++told;log("PAD53 v009 classic play by the pad move=%d/%d/%d/%d turn=%d/%d action=%d target=%d/%d swap=%d pause=%d req=%d cm=%d owner=%d active=%d",
                    ck[0].dik,ck[1].dik,ck[2].dik,ck[3].dik,ck[4].dik,ck[5].dik,ck[6].dik,ck[7].dik,ck[8].dik,ck[9].dik,ck[10].dik,
                    int(control.requested),int(control.combat_mode),int(output.player_owner),int(control.active));}}
        }
        cw_blocked&=raw;const unsigned cb=cw?(raw&~cw_blocked):0u;
        const float lx=cw?float(xs->Gamepad.sThumbLX)/32767.f:0.f,ly=cw?float(xs->Gamepad.sThumbLY)/32767.f:0.f,
            rx=cw?float(xs->Gamepad.sThumbRX)/32767.f:0.f;
        const auto past=[](float v,bool down){return v>(down?.30f:.45f);};
        const bool want[10]={past(ly,ck[0].down),past(-ly,ck[1].down),past(-lx,ck[2].down),past(lx,ck[3].down),past(-rx,ck[4].down),
            past(rx,ck[5].down),(cb&PadA)!=0,(cb&(PadLB|PadLeft))!=0,(cb&(PadRB|PadRight))!=0,(cb&PadY)!=0};
        for(int i=0;i<10;++i){ClassicKey& k=ck[i];if(want[i]==k.down)continue;
            if(want[i]){if(k.dik<=0||k.dik>=0x100)continue;md13s1_key_send(k.dik,false);k.down=true;}
            else{md13s1_key_send(k.dik,true);k.down=false;}}
        if(classic_pause_req){classic_pause_req=false;
            if(front&&!pause_down&&ck[10].dik>0&&ck[10].dik<0x100){md13s1_key_send(ck[10].dik,false);pause_down=true;pause_up=now+70;
                log("PAD53 v009 classic pause by the pad key=%d",ck[10].dik);}}
        if(pause_down&&now>=pause_up){md13s1_key_send(ck[10].dik,true);pause_down=false;}
        cw_was=cw;cb_was=classic_base;
    }
}
void md13s1_pad_poll(){
    fppad53_pad_y_edge=false;
    if(!md13s1_gamepad||!md13s1_get_state)return;
    const auto script=kja_script::read();
    const bool world=foreground()&&host.player_valid&&!devcon_capture()&&!script.fault&&!script.loading&&!script.no_world&&
        kja_script::reason(script,host.player_valid)==KJA_SCRIPT_NONE&&!host.paused&&!host.gui&&!host.scripted_reason&&!control.lease_now();
    // PAD53 v011 (Dec 3 2026, director: "I could not move around in kotor classic mode with the controller while jka mode was
    // initializing"): after a load the script reason stays LOADING until the JKA layer takes the player, with the world already
    // on screen and the game driving the character. That window counts as "in the world" once the loading screen is gone.
    const bool entry_wait=host.scripted_reason==KJA_SCRIPT_LOADING&&control.requested&&!control.active&&!host.gui&&!script.fault&&!script.no_world;
    {static bool entry_was=false;static unsigned entry_told=0;
        if(entry_wait&&!entry_was&&entry_told<8){++entry_told;log("PAD53 v011 classic play while JKA mode starts gui=%d req=%d active=%d",
            int(host.gui),int(control.requested),int(control.active));}
        entry_was=entry_wait;}
    md13s1_world_any=foreground()&&host.player_valid&&!devcon_capture()&&!script.fault&&!script.no_world&&!host.gui&&!control.lease_now()&&
        ((!script.loading&&!host.scripted_reason)||entry_wait); // PAD53 v009, v011
    XINPUT_STATE xs{};kja_mdui13s1::PadSample s{};
    // PAD53: an empty XInput slot is slow to ask, so while no pad answers ask again only every 2 s; take the pad from any slot.
    static uint64_t pad53_retry=0;const uint64_t pad53_now=GetTickCount64();
    if(pad53_now>=pad53_retry){
        s.connected=md13s1_get_state(DWORD(md13s1_pad_index),&xs)==ERROR_SUCCESS;
        for(int i=0;!s.connected&&i<4;++i)if(i!=md13s1_pad_index&&md13s1_get_state(DWORD(i),&xs)==ERROR_SUCCESS){
            s.connected=true;md13s1_pad_index=i;log("PAD53 pad found slot=%d",i);}
        if(!s.connected)pad53_retry=pad53_now+2000;
    }
    if(s.connected)md13s1_keypad_poll(); // PAD53 v003
    md13s1_menu_layer(s.connected?&xs:nullptr); // PAD53 v005: no pad this frame = everything it held is released
    if(s.connected){const auto& p=xs.Gamepad;s.buttons=p.wButtons;s.rt=p.bRightTrigger;s.lt=p.bLeftTrigger;s.lx=p.sThumbLX;s.ly=p.sThumbLY;s.rx=p.sThumbRX;s.ry=p.sThumbRY;}
    md13s1_pad_result=md13s1_pad.step(s,world&&md13s1_pad_live(),world,polled_equipment.player_id,polled_equipment.revision,module_rt.epoch);
    if(grenpad53_on&&s.lt>30)md13s1_pad_result.wheel=0; // GRENPAD53: with LT held, D-pad left / right picks the grenade, not the Force power
    // This is a request to the existing toggle owner. Its validation/implementation are unchanged.
    if(md13s1_pad_result.toggle)InterlockedExchange(&toggle_pending,1);
    md13s1_gestures(s.connected?&xs:nullptr,world&&md13s1_pad_live()); // PAD53 v006
    medpad53_poll(s.connected?&xs:nullptr,world); // MEDPAD53
    {static bool pad53_fought=false; // PAD53 v006: proof line for "the pad drives the JKA player"
     if(!pad53_fought&&world&&md13s1_pad_live()&&(md13s1_pad_result.held||md13s1_pad_result.attack||md13s1_pad_result.x!=0||md13s1_pad_result.y!=0)){
        pad53_fought=true;log("PAD53 v006 the pad drives the JKA player");}}
    const uint64_t ms=GetTickCount64();
    if(md13s1_pad_result.held||md13s1_pad_result.attack||md13s1_pad_result.cast||md13s1_pad_result.wheel||md13s1_pad_result.x!=0||md13s1_pad_result.y!=0||md13s1_pad_result.lookx!=0||md13s1_pad_result.looky!=0)md13s1_pad_used=ms;
    const float dt=md13s1_pad_ms&&ms>=md13s1_pad_ms?float((std::min)(ms-md13s1_pad_ms,100ull))*.001f:0.f;
    md13s1_pad_ms=ms;
    if(world&&md13s1_pad_live()){
        md13s1_frac_x+=md13s1_pad_result.lookx*float(md13s1_look_rate)*dt;
        md13s1_frac_y-=md13s1_pad_result.looky*float(md13s1_look_rate)*dt;
        const int x=int(md13s1_frac_x),y=int(md13s1_frac_y);md13s1_frac_x-=x;md13s1_frac_y-=y;
        md13s1_pad_dx+=uint32_t(x);md13s1_pad_dy+=uint32_t(y);
        md13s1_pad_wheel+=uint32_t(md13s1_pad_result.wheel*120);
    }else md13s1_frac_x=md13s1_frac_y=0;
}
bool md13s1_pad_action(const char* action){
    if(!md13s1_pad_live())return false;
    if((!strcmp(action,"mdguard")&&md13s1_pad_result.guard)||(!strcmp(action,"attack")&&md13s1_pad_result.attack)||(!strcmp(action,"cast")&&md13s1_pad_result.cast))return true;
    // PAD53: held buttons act as the key the player bound to that action (INPUT01 bindings), so rebinding a key moves nothing here.
    {const uint64_t t=GetTickCount64(); // PAD53 v006 gestures (R3 is a tap / hold now, so it leaves the held-button list below)
     if(!strcmp(action,"camera"))return t<md13s1_pulse[Pad53Camera];
     if(!strcmp(action,"mddash"))return t<md13s1_pulse[Pad53Dash];
     if(!strcmp(action,"targetprev"))return t<md13s1_pulse[Pad53Prev];
     if(!strcmp(action,"targetnext"))return t<md13s1_pulse[Pad53Next];}
    using namespace kja_mdui13s1;
    static const struct{const char* id;unsigned mask;} pad53_map[]={{"jump",PadA},{"crouch",PadB},{"interact",PadX},{"saber",PadY},
        {"altattack",PadRB},{"mdsprint",PadL3},{"targetnext",PadR3},{"style",PadUp},{"flourish",PadDown},{"firemode",PadUp}}; // PAD53 v007: D-pad up = saber style, and fire mode with a blaster drawn
    for(const auto& m:pad53_map)if(!strcmp(action,m.id))return (md13s1_pad_result.held&m.mask)!=0&&!(grenpad53_held&&m.mask==PadRB)&& // GRENPAD53: LT + RB is the grenade key
        !(medpad53_layer&&(m.mask==PadUp||m.mask==PadDown)); // MEDPAD53: LT + D-pad up / down are the quick slots
    return false;
}
void md13s1_pad_merge(bool* physical){
    if(!md13s1_pad_live())return;
    for(const char* a:{"attack","cast","jump","crouch","interact","saber","altattack","mdsprint","targetnext","style","flourish","targetprev","camera","mddash","firemode"}){
        if(fppad53_pad_y_direct&&!strcmp(a,"saber"))continue;
        const int key=input01.special(a);
        if(key>0&&key<kja_input::key_count&&input01.owners[kja_input::Action][key]!=kja_input::K2&&
            input01.owners[kja_input::Action][key]!=kja_input::Blocked)physical[key]=physical[key]||md13s1_pad_action(a);}
}
void md13s1_pad_publish(){
    if(!md13s1_gamepad)return;
    kja_mdui13s1::PadPacket p{};p.qpc=kja::now();p.frame=output.frame;
    p.actor=polled_equipment.player_id;p.revision=polled_equipment.revision;p.epoch=kja_get_script(&output).epoch;
    p.enabled=md13s1_pad_live()?1:0;
    if(p.enabled&&!flourish.withhold()){int forward=0,right=0;kja_mdui13s1::command_axes(md13s1_pad_result.x,md13s1_pad_result.y,forward,right);p.forward=forward;p.right=right;}
    if(md13s1_pad_channel.open(true,GetTickCount64()))md13s1_pad_channel.write(p);
}
// Retail x86 read only. GetClientOptions and 4D/4E/4F are established by 0072FB00/007DA7B0.
bool md13s1_read_volumes(int& effects,int& voice,int& music){
    __try{const uintptr_t app=*reinterpret_cast<const uintptr_t*>(0xa1b4a4);
        const uintptr_t cl=app?*reinterpret_cast<const uintptr_t*>(app+4):0;if(!cl)return false;
        using Get=uintptr_t(__thiscall*)(uintptr_t);const uintptr_t opt=reinterpret_cast<Get>(0x72fb00)(cl);if(!opt)return false;
        music=*reinterpret_cast<const uint8_t*>(opt+0x4d);voice=*reinterpret_cast<const uint8_t*>(opt+0x4e);effects=*reinterpret_cast<const uint8_t*>(opt+0x4f);
        return music<=100&&voice<=100&&effects<=100;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
void md13s1_audio_tick(bool linked){
    if(!md13s1_volume||!linked||!shared)return;
    int effects=0,voice=0,music=0;const bool valid=md13s1_read_volumes(effects,voice,music);
    const bool active=valid&&control.active&&!classic_cursor&&host.foreground&&!host.gui&&!host.paused&&!host.scripted_reason;
    const auto gain=kja_mdui13s1::gains(md13s1_master,effects,voice,music,active);
    char command[128]{};sprintf_s(command,"s_volume %.3f;s_volumeVoice %.3f;s_musicvolume %.3f",double(gain.effects),double(gain.voice),double(gain.music));
    static char sent[128]{};static uint64_t sent_at=0;static uint32_t peer_frame=0;
    kja_ja_block peer{};const auto now=kja::now(),hz=kja::frequency();
    if(!kja::read(shared->ja,peer)||kja::age_ms(peer.qpc,now,hz)>KJA_STALE_MS)return;
    const bool restarted=peer.frame<peer_frame;peer_frame=peer.frame;
    // Heartbeat handles JA cvar reset/restart even when the K2 slider itself did not move.
    if(!strcmp(sent,command)&&!restarted&&now>=sent_at&&now-sent_at<hz)return;
    if(control.pending(output,&peer,now,hz)||control.motion.waiting)return;
    output.command=KJA_CMD_EXEC;strcpy_s(output.command_text,command);control.stamp_command(output,now);control.external_pending=true;
    strcpy_s(sent,command);sent_at=now;
    log("MDUI13S1 volume live=%d read=%d master=%d effects=%d voice=%d music=%d ja=%.3f/%.3f/%.3f",
        int(active),int(valid),md13s1_master,effects,voice,music,double(gain.effects),double(gain.voice),double(gain.music));
}
struct MDUI13S1_EmoteLease {bool active=false;uint32_t actor=0,revision=0,epoch=0;uintptr_t gob=0,model=0,run=0;uint64_t until=0;unsigned row=0,repairs=0;float cursor=.001f,length=0;char name[33]{};};
MDUI13S1_EmoteLease md13s1_emote;
int md13s1_emote_request=-1;uint64_t md13s1_emote_requested=0;
void md13s1_emote_stop(const char* reason){
    if(md13s1_emote.active){
        // Compare current actor incarnation/body/model and exact run pointer before removal.
        __try{uintptr_t anim=0,gob=0;const auto cc=kja_item_present::client_creature(md13s1_emote.actor);
            if(md13s1_emote.epoch==module_rt.epoch&&md13s1_emote.revision==polled_equipment.revision&&
                md13s1_emote.actor==polled_equipment.player_id&&cc&&kja_item_present::body(cc,anim,gob)&&
                gob==md13s1_emote.gob&&kja_item_present::rd<uintptr_t>(gob+0x84)==md13s1_emote.model&&
                kja_item_present::find_run(gob,md13s1_emote.name,false)==md13s1_emote.run)
                kja_item_present::remove(gob,md13s1_emote.name);
        }__except(EXCEPTION_EXECUTE_HANDLER){}
        log("MDUI13S1 emote stop actor=%08x reason=%s",md13s1_emote.actor,reason);
    }
    md13s1_emote={};
}
bool md13s1_emote_start(int index){
    __try{using namespace kja_item_present;
        uintptr_t anim=0,gob=0;const auto cc=client_creature(polled_equipment.player_id);
        if(!cc||!body(cc,anim,gob))return false;
        using Map=uint16_t(__thiscall*)(uintptr_t,uint32_t);using Length=float(__thiscall*)(uintptr_t,uint32_t);
        const unsigned row=reinterpret_cast<Map>(0x863650)(anim,kja_mdui13s1::emotes[index].state);
        if(!row||row>=10000)return false;
        const float duration=reinterpret_cast<Length>(0x860610)(anim,row);
        if(!std::isfinite(duration)||duration<100||duration>8000)return false;
        if(find_run(gob,nullptr,true))return false; // do not claim another presentation owner's fresh run
        submit(anim,row,.001f);const uintptr_t run=find_run(gob,nullptr,true);if(!run)return false;
        const uintptr_t clip=rd<uintptr_t>(run);if(!clip)return false;
        md13s1_emote={};md13s1_emote.active=true;md13s1_emote.actor=polled_equipment.player_id;
        md13s1_emote.revision=polled_equipment.revision;md13s1_emote.epoch=module_rt.epoch;
        md13s1_emote.gob=gob;md13s1_emote.model=rd<uintptr_t>(gob+0x84);md13s1_emote.run=run;
        memcpy(md13s1_emote.name,reinterpret_cast<const void*>(clip+8),32);md13s1_emote.name[32]=0;
        md13s1_emote.row=row;md13s1_emote.length=duration*.001f;
        md13s1_emote.until=GetTickCount64()+uint64_t(duration)+150;
        third_person_actions.stop();
        log("MDUI13S1 emote start actor=%08x id=%s row=%u name=%s ms=%.0f",md13s1_emote.actor,kja_mdui13s1::emotes[index].id,row,md13s1_emote.name,double(duration));return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){md13s1_emote={};return false;}
}
bool md13s1_emote_maintain();
void md13s1_emote_tick(const kja_ja_block* peer,bool stun){
    const auto now=kja::now(),hz=kja::frequency();
    const bool fresh=peer&&kja::age_ms(peer->qpc,now,hz)<=KJA_STALE_MS;
    const auto& state=combat_stream.state;
    bool threat=host.in_combat||!state.host_epoch||state.player_id!=polled_equipment.player_id||
        !(state.flags&KJA_CB_ENABLED)||!kja_cb::fresh(state.qpc,now,hz)||state.entity_count>KJA_CB_ENTITIES;
    for(uint32_t i=0;!threat&&i<state.entity_count;++i)if((state.entities[i].flags&KJA_CB_ALIVE)&&
        !(state.entities[i].flags&kja_companion::Party)&&state.entities[i].hp>0)threat=true;
    bool intentional=md13s1_pad_result.attack||md13s1_pad_result.cast||md13s1_pad_result.x!=0||md13s1_pad_result.y!=0||
        md13s1_pad_result.lookx!=0||md13s1_pad_result.looky!=0||md13s1_pad_result.wheel!=0;
    static uint32_t last_dx=0,last_dy=0;
    AcquireSRWLockShared(&input_lock);
    intentional=intentional||buttons!=0||dx!=last_dx||dy!=last_dy;last_dx=dx;last_dy=dy;
    for(const char* a:{"forward","back","left","right","jump","crouch","attack","altattack","cast","flourish","saber","targetprev","targetnext"})intentional=intentional||input02_down(a);
    ReleaseSRWLockShared(&input_lock);
    const bool ground=fresh&&(peer->flags&KJA_JA_ON_GROUND)&&!(peer->flags&(KJA_JA_IN_AIR|KJA_JA_FORCE_JUMP|KJA_JA_WALL_MOVE|KJA_JA_ACROBATIC));
    const double speed2=fresh?double(peer->velocity_k2.x)*peer->velocity_k2.x+double(peer->velocity_k2.y)*peer->velocity_k2.y+double(peer->velocity_k2.z)*peer->velocity_k2.z:100.;
    kja_mdui13s1::EmoteGuard guard{false,fresh&&(peer->flags&KJA_JA_THIRD_PERSON)!=0,threat,
        stun||flourish.withhold()||kja_rageanim::withhold()||kja_force02::yielding()||kja_throw::yielding()||
        kja_item_runtime::animation.live()||third_person_actions.holding_ready(),intentional,ground&&speed2<.01,state.player_hp>0};
    // Emotes do not require a connected/enabled gamepad.
    guard.live=md13s1_emotes&&control.active&&control.requested&&host.player_valid&&host.foreground&&!host.gui&&!host.paused&&
        !host.scripted_reason&&!control.lease_now()&&!classic_cursor&&output.player_owner==KJA_OWNER_JA&&control.combat_mode==KJA_COMBAT_ACTION;
    const bool allowed=kja_mdui13s1::emote_allowed(guard);
    if(md13s1_emote.active&&(!allowed||md13s1_emote.actor!=polled_equipment.player_id||md13s1_emote.revision!=polled_equipment.revision||
        md13s1_emote.epoch!=module_rt.epoch||!md13s1_emote_maintain()||GetTickCount64()>=md13s1_emote.until))md13s1_emote_stop(!allowed?"combat_input_or_barrier":"end_or_identity");
    if(md13s1_emote_request>=0){
        if(threat||GetTickCount64()-md13s1_emote_requested>10000){md13s1_emote_request=-1;log("MDUI13S1 emote request cancelled reason=combat_or_timeout");}
        else if(allowed){const int which=md13s1_emote_request;md13s1_emote_request=-1;md13s1_emote_stop("replace");
            if(!md13s1_emote_start(which))log("MDUI13S1 emote refused reason=body_or_clip");}
    }
}
bool md13s1_emote_maintain(){
    if(!md13s1_emote.active)return false;
    __try{using namespace kja_item_present;uintptr_t anim=0,gob=0;const auto cc=client_creature(md13s1_emote.actor);
        if(!cc||!body(cc,anim,gob)||gob!=md13s1_emote.gob||rd<uintptr_t>(gob+0x84)!=md13s1_emote.model)return false;
        const auto run=find_run(gob,md13s1_emote.name,false);
        if(run){if(run!=md13s1_emote.run)return false;const float c=rd<float>(run+0x10);
            if(!std::isfinite(c)||c<0)return false;md13s1_emote.cursor=c;return c<md13s1_emote.length-.025f;}
        // K2 may replace its looping base run during Update. Repair only our known row/cursor, bounded like ITEMANIM02.
        if(md13s1_emote.repairs>=6||md13s1_emote.cursor>=md13s1_emote.length-.05f||find_run(gob,nullptr,true))return false;
        submit(anim,md13s1_emote.row,(std::max)(.001f,md13s1_emote.cursor));
        const auto repaired=find_run(gob,md13s1_emote.name,false);if(!repaired)return false;
        md13s1_emote.run=repaired;++md13s1_emote.repairs;return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
float md13s1_emote_weight(){return md13s1_emote.active?0.f:1.f;}
