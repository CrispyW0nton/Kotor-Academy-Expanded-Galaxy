// Kotor Academy holsters, frame part: each frame decides per hand, keeps one hanging copy per weapon, and hides K2's hand copy.
static_assert(kja_holster01::c_saber==KJA_W_SABER&&kja_holster01::c_staff==KJA_W_STAFF&&kja_holster01::c_short==KJA_W_SHORT
    &&kja_holster01::c_melee==KJA_W_MELEE&&kja_holster01::c_melee_staff==KJA_W_MELEE_STAFF&&kja_holster01::c_pistol==KJA_W_PISTOL
    &&kja_holster01::c_rifle==KJA_W_RIFLE&&kja_holster01::c_repeater==KJA_W_REPEATER&&kja_holster01::c_sniper==KJA_W_SNIPER
    &&kja_holster01::c_heavy==KJA_W_HEAVY&&kja_holster01::c_grenade==KJA_W_GRENADE&&kja_holster01::c_unknown==KJA_W_UNKNOWN
    &&kja_holster01::c_baton_pending==KJA_W_BATON_PENDING,"HOLSTER01 weapon classes follow kja_weapon_class");
kja_holster01_native::IO holster01_io;
kja_holster01::Registry<kja_holster01_native::IO> holster01_reg(holster01_io);
kja_holster01::Config holster01_cfg;
kja_holster01::HandState holster01_state[2];
struct Holster01Hidden {kja_fpv01::Root r;uintptr_t parent=0;uint8_t hand=0;};
Holster01Hidden holster01_hidden[24];unsigned holster01_hidden_count=0;uintptr_t holster01_hidden_body=0;
kja_holster01::TRS holster01_trs[2];
struct Holster01Refusal {uintptr_t body=0;uint32_t revision=0;kja_holster01::Stow stow=kja_holster01::Stow::none;char model[33]{};};
Holster01Refusal holster01_refused[2];
char holster01_logged_stow[2][200]{},holster01_logged_place[2][96]{};
uint8_t holster01_vis[2]={1,1};          // our root Part's visible byte at create (restored by the duplicate guard)
bool holster01_dup_hidden[2]={false,false},holster01_receipt_done[2]={false,false},holster01_ident_logged=false;
bool holster01_fault_logged=false,holster01_guard_logged=false;
wchar_t holster01_label[64]=L"Draw or holster weapon";
unsigned holster01_dism_releases=0;
bool holster01_owned(uintptr_t gob){return mdjet13s1::owned(gob)||holster13s1::owned(gob)||(holster01_reg.owned(gob)&&holster01_io.ours(gob));} // registry + creation identity (v002)

// ---------------------------------------------------------------------------------------------------------- hidden hands
// A hidden root is touched again only while it is still attached under its recorded parent, that parent is the live body or
// attached directly under it, and its root identity (Gob, model, Part, Node) is unchanged: never follow a saved pointer.
bool holster01_still_attached(uintptr_t body,const Holster01Hidden& e){
    if(!body||body!=holster01_hidden_body||!e.parent)return false;
    if(e.parent!=body&&!holster01_io.listed(body,e.parent))return false; // v002: the parent is checked under the live body first
    if(!holster01_io.listed(e.parent,e.r.gob))return false;
    const auto now=kja_holster01_native::root(e.r.gob);return now.part&&now.same(e.r);
}
bool holster01_show_raw(const Holster01Hidden& e){
    __try{auto& byte=*reinterpret_cast<uint8_t*>(e.r.part+0x2c);if(byte==0){byte=e.r.visible?e.r.visible:1;return true;}}
    __except(EXCEPTION_EXECUTE_HANDLER){}
    return false;
}
bool holster01_hide_raw(uintptr_t part){__try{*reinterpret_cast<uint8_t*>(part+0x2c)=0;return true;}__except(EXCEPTION_EXECUTE_HANDLER){return false;}}
void holster01_unhide(uintptr_t body,const char* why){
    if(!holster01_hidden_count)return;const unsigned n=holster01_hidden_count;unsigned restored=0;
    for(unsigned i=0;i<n;++i)if(holster01_still_attached(body,holster01_hidden[i])&&holster01_show_raw(holster01_hidden[i]))++restored;
    holster01_hidden_count=0;holster01_hidden_body=0;
    log("HOLSTER01 hand_restore gobs=%u restored=%u reason=%s",n,restored,why);
}
// Bring the hidden set to exactly the hand subtrees (hand Gob + its direct children, e.g. the blade at ref_hilt or the
// bullethook effect) of the hands that want it. Restores first, then hides.
void holster01_hide_sync(uintptr_t body,const kja_holster01_native::Graph& g,const int hand_index[2],const bool want[2]){
    if(holster01_hidden_count&&holster01_hidden_body!=body){holster01_hidden_count=0;holster01_hidden_body=0;} // replaced body: drop, no writes
    unsigned kept=0;bool changed=false;
    for(unsigned i=0;i<holster01_hidden_count;++i){
        const auto& e=holster01_hidden[i];const int at=g.find(e.r.gob);
        const bool still=at>=0&&want[e.hand]&&hand_index[e.hand]>0&&g.in_subtree(unsigned(at),unsigned(hand_index[e.hand]))
            &&holster01_still_attached(body,e);
        if(still){holster01_hidden[kept++]=e;continue;}
        changed=true;if(holster01_still_attached(body,e))holster01_show_raw(e);
    }
    holster01_hidden_count=kept;if(!kept)holster01_hidden_body=0;
    for(unsigned hand=0;hand<2;++hand){if(!want[hand]||hand_index[hand]<=0)continue;
        const unsigned root=unsigned(hand_index[hand]);
        for(unsigned i=1;i<g.count;++i){
            const bool member=i==root||g.parent[i]==int(root); // the hand Gob and its direct children
            if(!member||holster01_reg.owned(g.gob[i]))continue;
            bool have=false;for(unsigned k=0;k<holster01_hidden_count;++k)if(holster01_hidden[k].r.gob==g.gob[i])have=true;if(have)continue;
            const auto r=kja_holster01_native::root(g.gob[i]);if(!r.part||holster01_hidden_count==24)continue;
            Holster01Hidden e{};e.r=r;e.parent=g.gob[g.parent[i]];e.hand=uint8_t(hand);if(!e.r.visible)e.r.visible=1;
            if(holster01_hide_raw(r.part)){holster01_hidden[holster01_hidden_count++]=e;holster01_hidden_body=body;changed=true;}
        }}
    if(changed)log("HOLSTER01 hand_hidden gobs=%u right=%d left=%d",holster01_hidden_count,int(want[0]),int(want[1]));
}

// ---------------------------------------------------------------------------------------------------------- release paths
// The controlled creature's own posed body Gob only (gob_from on the client creature), never cam_player_body()'s pause /
// continuity fallbacks: a fallback Gob must never make a record look replaced.
uintptr_t holster01_body_now(){
    __try{const uintptr_t app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);const uintptr_t client=app?*reinterpret_cast<uintptr_t*>(app+4):0;
        const uintptr_t cc=client?reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x73f450)(client):0;return cc?gob_from(cc):0;}
    __except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
void holster01_forget_all(const char* why){
    const unsigned n=holster01_reg.size()+holster01_hidden_count;holster01_reg.forget_all();holster01_hidden_count=0;holster01_hidden_body=0;
    for(auto& s:holster01_state)s=kja_holster01::HandState{};
    if(n)log("HOLSTER01 release reason=%s gobs=%u native_calls=0",why,n);
    holster01_logged_stow[0][0]=holster01_logged_stow[1][0]=holster01_logged_place[0][0]=holster01_logged_place[1][0]=0;
}
void holster01_release_all(const char* why){
    const uintptr_t body=holster01_body_now();const unsigned calls=holster01_reg.native_calls,n=holster01_reg.size();
    for(unsigned h=0;h<2;++h)holster01_reg.release(h,body); // a record on another (possibly freed) body is forgotten, never followed
    holster01_unhide(body,why); // only roots still under the current body are touched
    if(n)log("HOLSTER01 release reason=%s gobs=%u native_calls=%u faulted=%d",why,n,holster01_reg.native_calls-calls,int(holster01_reg.faulted));
    holster01_logged_stow[0][0]=holster01_logged_stow[1][0]=0;
}

// ---------------------------------------------------------------------------------------------------------- DISM interplay
// A cut on the player's body (party kills, a corpse query) is evaluated only after every holster Gob of the player is gone,
// so DISM04's attachment_safe() sees exactly K2's own attachments. Enemies never carry: their cuts are untouched.
decltype(combat_stream.visual_cut) holster01_prev_visual_cut=nullptr;
decltype(combat_stream.visual_cut_weapon) holster01_prev_visual_cut_weapon=nullptr;
decltype(combat_stream.resolve_cut_query) holster01_prev_resolve_cut_query=nullptr;
decltype(combat_stream.propose_saber_kill) holster01_prev_propose_saber_kill=nullptr;
void holster01_before_cut(uint32_t target,const char* path){
    holster13s1::cut(target); // release companion holsters before DISM attachment queries too
    mdjet13s1::cut(target);
    if(!holster01_reg.size()&&!holster01_hidden_count)return;
    if(!kja_holster01::release_before_cut(target,holster01_reg.rec[0].owner,holster01_reg.rec[1].owner,polled_equipment.player_id))return;
    ++holster01_dism_releases;log("HOLSTER01 dism release target=%08x path=%s",target,path);holster01_release_all("dism");
}
void holster01_visual_cut(uint32_t s,const kja_cb_k2& k,const kja_cut_event& e){holster01_before_cut(e.target,"visual_cut");if(holster01_prev_visual_cut)holster01_prev_visual_cut(s,k,e);}
void holster01_visual_cut_weapon(uint32_t s,const kja_cb_k2& k,const kja_cut_event& e,uint32_t w){holster01_before_cut(e.target,"visual_cut_weapon");if(holster01_prev_visual_cut_weapon)holster01_prev_visual_cut_weapon(s,k,e,w);}
bool holster01_resolve_cut_query(uint32_t s,const kja_cb_k2& k,const kja_cut_query::Query& q,kja_cut_event& e){holster01_before_cut(q.target,"cut_query");return holster01_prev_resolve_cut_query&&holster01_prev_resolve_cut_query(s,k,q,e);}
bool holster01_propose_saber_kill(uint32_t s,const kja_cb_k2& k,const kja_cb_event& h,kja_cut_event& e){holster01_before_cut(h.target,"saber_kill");return holster01_prev_propose_saber_kill&&holster01_prev_propose_saber_kill(s,k,h,e);}
// Wrap only installed entry points (a null stays null: no capability is advertised that DISM did not install).
unsigned holster01_wrap_cuts(){
    unsigned n=0;
    if(combat_stream.visual_cut&&combat_stream.visual_cut!=&holster01_visual_cut){holster01_prev_visual_cut=combat_stream.visual_cut;combat_stream.visual_cut=&holster01_visual_cut;++n;}
    if(combat_stream.visual_cut_weapon&&combat_stream.visual_cut_weapon!=&holster01_visual_cut_weapon){holster01_prev_visual_cut_weapon=combat_stream.visual_cut_weapon;combat_stream.visual_cut_weapon=&holster01_visual_cut_weapon;++n;}
    if(combat_stream.resolve_cut_query&&combat_stream.resolve_cut_query!=&holster01_resolve_cut_query){holster01_prev_resolve_cut_query=combat_stream.resolve_cut_query;combat_stream.resolve_cut_query=&holster01_resolve_cut_query;++n;}
    if(combat_stream.propose_saber_kill&&combat_stream.propose_saber_kill!=&holster01_propose_saber_kill){holster01_prev_propose_saber_kill=combat_stream.propose_saber_kill;combat_stream.propose_saber_kill=&holster01_propose_saber_kill;++n;}
    return n;
}

// ---------------------------------------------------------------------------------------------------------- configure
bool holster01_place_key(const wchar_t* ini,const wchar_t* key,kja_holster01::Place6& p){
    wchar_t text[128]{};GetPrivateProfileStringW(L"kja",key,L"",text,128,ini);if(!text[0])return true;
    double v[6]{};if(swscanf_s(text,L"%lf,%lf,%lf,%lf,%lf,%lf",&v[0],&v[1],&v[2],&v[3],&v[4],&v[5])!=6)return false;
    for(double x:v)if(!std::isfinite(x)||std::fabs(x)>720)return false;
    if(std::fabs(v[0])>1||std::fabs(v[1])>1||std::fabs(v[2])>1)return false; // metres under a body node
    p={v[0],v[1],v[2],v[3],v[4],v[5]};return true;
}
void holster01_configure(const wchar_t* ini){
    auto& c=holster01_cfg;c=kja_holster01::Config{};
    c.enabled=GetPrivateProfileIntW(L"kja",L"holster01",1,ini)!=0;
    const bool party_requested=GetPrivateProfileIntW(L"kja",L"holster01_party",0,ini)!=0;c.party=false; // v2: companions carry
    c.rows=GetPrivateProfileIntW(L"kja",L"holster01_sockets",1,ini)!=0;
    c.gui_release=GetPrivateProfileIntW(L"kja",L"holster01_gui_release",1,ini)!=0;
    c.dism_release=GetPrivateProfileIntW(L"kja",L"holster01_dism_release",1,ini)!=0;
    c.pair=GetPrivateProfileIntW(L"kja",L"holster01_pair",1,ini)!=0; // v002: two hands carried together or not at all
    c.saber_away_ms=(std::min)(2000u,UINT(GetPrivateProfileIntW(L"kja",L"holster01_saber_away_ms",400,ini)));
    c.gun_away_ms=(std::min)(2000u,UINT(GetPrivateProfileIntW(L"kja",L"holster01_gun_away_ms",200,ini)));
    c.melee_away_ms=(std::min)(2000u,UINT(GetPrivateProfileIntW(L"kja",L"holster01_melee_away_ms",0,ini)));
    const wchar_t* keys[6]={nullptr,L"holster01_hip",L"holster01_thigh",L"holster01_back",L"holster01_staff",L"holster01_back_gun"};unsigned bad=0;
    for(int s=1;s<6;++s)if(!holster01_place_key(ini,keys[s],c.places[s])){++bad;c.places[s]=kja_holster01::default_place(kja_holster01::Stow(s));}
    {wchar_t text[128]{};GetPrivateProfileStringW(L"kja",L"holster01_none_bases",L"109",text,128,ini);
     c.classify.none_count=0;const wchar_t* at=text;
     while(*at&&c.classify.none_count<16){wchar_t* end=nullptr;const unsigned long v=wcstoul(at,&end,10);if(end==at)break;
        c.classify.none_bases[c.classify.none_count++]=uint32_t(v);at=end;while(*at==L','||*at==L' ')++at;}}
    GetPrivateProfileStringW(L"kja",L"holster01_key_label",L"Draw or holster weapon",holster01_label,64,ini);
    kja_holster01_native::context.configure(game_thread,measured_exe_sha,c.enabled);
    const unsigned wrapped=c.enabled&&c.dism_release?holster01_wrap_cuts():0;
    char bases[96]{};for(unsigned i=0,o=0;i<c.classify.none_count&&o<80;++i)o+=unsigned(sprintf_s(bases+o,sizeof(bases)-o,i?",%u":"%u",c.classify.none_bases[i]));
    log("HOLSTER01 config v002 enabled=%d pair=%d party=0%s sockets=%d rows=%u bodies=%u away_ms=saber:%u,gun:%u,melee:%u none_bases=%s gui_release=%d pause=hold dism_release=%d dism_wrapped=%u bad_place_keys=%u image=%s key=1 label=\"%ls\"",
        int(c.enabled),int(c.pair),party_requested?" (holster01_party=1 is v2; companions do not carry in v1)":"",int(c.rows),kja_holster01_sockets::row_count,kja_holster01_sockets::body_count,
        c.saber_away_ms,c.gun_away_ms,c.melee_away_ms,bases,int(c.gui_release),int(c.dism_release),wrapped,bad,
        kja_holster01_native::context.exact?"exact":"refused",holster01_label);
}

// ---------------------------------------------------------------------------------------------------------- frame
bool holster01_dead_raw(uint32_t id){
    __try{const auto srv=kja_cb_native::server();const auto c=srv?kja_cb_native::creature(srv,id):0;return c&&kja_cb_native::hp(c)<=0;}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
// gui = scripted.gui||scripted.party (a K2 GUI panel or the party screen); a player pause is NOT a GUI (v002).
void holster01_tick(const kja_ja_block* j,bool item_hiding,bool loading,bool no_world,bool gui){
    if(holster13s1::enabled){holster13s1::tick(j,loading,no_world);return;} // 0 is the unchanged 13s body
    namespace hc=kja_holster01;namespace hn=kja_holster01_native;
    if(GetCurrentThreadId()!=game_thread)return;
    auto& cfg=holster01_cfg;
    if(!cfg.enabled){if(holster01_reg.size()||holster01_hidden_count)holster01_release_all("off");return;}
    if(holster01_reg.faulted||hn::context.faulted){
        if(!holster01_fault_logged){holster01_fault_logged=true;holster01_unhide(holster01_body_now(),"fault");holster01_reg.forget_all();
            log("HOLSTER01 fault: native call refused or faulted (io_faults=%u); holster feature off for this session, K2 hand weapons restored",holster01_io.faults);}
        return;
    }
    if(no_world){holster01_forget_all("torn");return;}          // the engine frees the scene and its Gobs: no native calls
    const uint32_t why=host.scripted_reason;
    if(loading||why==KJA_SCRIPT_LOADING)return;                  // hold: identities are re-validated when the area is back
    if(cfg.dism_release&&holster01_wrap_cuts())log("HOLSTER01 dism_guard rewrapped (a CB01 cut entry point was reassigned)");
    if(!holster01_guard_logged&&hn::context.thread){holster01_guard_logged=true;log("HOLSTER01 guard gob_bytes=%d (SABER01 code-byte guard, factory 0x462320)",int(hn::guard()));}
    const uintptr_t body=holster01_body_now();
    const uint32_t owner=polled_equipment.player_id;
    const bool guard_ok=hn::guard();
    const bool owner_ok=owner&&owner!=KJA_ITEM_NONE;
    // Party switch: the previous controlled body is still in the area; release on it (listed-checked), restore its hands.
    // v002: only for a valid new player id (a transient invalid id holds, it never releases and re-creates).
    if(owner_ok)for(unsigned h=0;h<2;++h)if(holster01_reg.rec[h].child&&holster01_reg.rec[h].owner!=owner){
        const uintptr_t old=holster01_reg.rec[h].body;const uint32_t old_owner=holster01_reg.rec[h].owner;holster01_reg.release(h,old);
        if(holster01_hidden_body==old)holster01_unhide(old,"party_switch");
        log("HOLSTER01 release reason=party_switch slot=%c old=%08x new=%08x",h?'l':'r',old_owner,owner);}
    if(!body||!owner_ok)return;                                  // no posed body this frame: hold, nothing forgotten or written
    hn::Graph g{};const bool graph_ok=hn::graph(body,g);
    holster01_reg.validate(body);                                // appearance change / replaced body: forgotten, no native call
    if(holster01_hidden_count&&holster01_hidden_body!=body){holster01_hidden_count=0;holster01_hidden_body=0;}
    hc::Frame f{};
    f.enabled=true;
    f.live=host.player_valid&&control.requested&&control.combat_mode==KJA_COMBAT_ACTION&&native_enabled&&party01_valid
        &&kja_valid_loadout(&polled_equipment)&&body&&graph_ok&&hn::body_ok(body);
    f.drawn=input02_drawn;
    f.first_person=fpv08_fp_on()||fpv01_render||(j&&control.active&&!(j->flags&KJA_JA_THIRD_PERSON));
    f.gui=gui||why==KJA_SCRIPT_GUI||why==KJA_SCRIPT_PARTY;      // v002: host.gui also counted a player pause and the F6 console
    f.paused=host.paused||why==KJA_SCRIPT_PAUSE;
    f.scripted=why==KJA_SCRIPT_SERVER_DIALOGUE||why==KJA_SCRIPT_CLIENT_DIALOGUE||why==KJA_SCRIPT_CUTSCENE||why==KJA_SCRIPT_STUNT
        ||why==KJA_SCRIPT_MOVIE||why==KJA_SCRIPT_RESUME||why==KJA_SCRIPT_READ_FAULT||(why==KJA_SCRIPT_CLASSIC&&!item_hiding);
    f.dead=(j&&(j->flags&KJA_JA_DEAD))||(host.player_valid&&holster01_dead_raw(owner));
    f.item_hiding=item_hiding;
    f.now_ms=GetTickCount64();
    char body_model[33]{};if(body)hn::model_name(body,body_model);
    const kja_equipped_weapon* held[2]={&polled_equipment.right,&polled_equipment.left};
    int hand_index[2]={-1,-1};bool want_hide[2]={false,false};
    // Pass 1 (per hand): weapon, stow, socket (per-hilt row kind), hilt, latched refusal. No native write.
    unsigned fitted_count=0;
    const auto* fitted=kja_holster01_sockets::for_body(body_model,fitted_count);
    hc::HandIn in[2]{};hc::Stow stow[2]{hc::Stow::none,hc::Stow::none};hc::Socket socket[2]{};const char* refusal[2]={"-","-"};
    char item_model[2][33]{};
    for(unsigned h=0;h<2;++h){
        hand_index[h]=graph_ok?g.body_child(h?"lhand":"rhand",holster01_reg.rec[0].child,holster01_reg.rec[1].child):-1;
        char hand_model[33]{};if(hand_index[h]>0)hn::model_name(g.gob[hand_index[h]],hand_model);
        in[h].weapon_class=held[h]->weapon_class;in[h].base_item=held[h]->base_item;
        in[h].hand_gob=hand_index[h]>0&&hc::resref_ok(hand_model);in[h].thrown=h==0&&kja_throw::yielding();
        stow[h]=hc::stow_of(in[h].weapon_class,in[h].base_item,cfg.classify);
        socket[h]=hc::resolve(cfg,stow[h],h,body_model,fitted,fitted_count,in[h].weapon_class);
        if(cfg.rows)kja_holster01_sockets::apply_variant(socket[h],body_model,hand_model,stow[h],h);
        in[h].socket_ok=socket[h].ok;refusal[h]=socket[h].ok?"-":"clearance_row";
        // Lightsabers: the hilt model K2 hangs at the weapon's ref_hilt (the weapon model itself is the blade), placed by the
        // socket composed with ref_hilt's transform. No hilt child = the blade model only: refused (never a bare blade on the hip).
        strcpy_s(item_model[h],hand_model);
        if(in[h].socket_ok&&hc::saber_class(in[h].weapon_class)&&in[h].hand_gob){
            const int hilt=g.child_at(hand_index[h],"ref_hilt");hc::TRS chain{};
            if(hilt>0&&hn::model_name(g.gob[hilt],item_model[h])&&hc::resref_ok(item_model[h])&&hn::ref_chain(g.gob[hand_index[h]],"ref_hilt",chain))
                socket[h].trs=hc::compose(socket[h].trs,chain);
            else{in[h].socket_ok=false;refusal[h]="no_hilt_gob";}
        }
        // A refusal (no hook, factory refused) is latched for this body / model / stow / revision: never retried per frame.
        const auto& ref=holster01_refused[h];
        if(in[h].socket_ok&&ref.body&&ref.body==body&&ref.revision==polled_equipment.revision&&ref.stow==stow[h]&&hc::ieq(ref.model,item_model[h])){in[h].socket_ok=false;refusal[h]="latched";}
    }
    // Pair rule (v002): a stowable weapon that cannot be carried keeps the other hand's weapon in hand too.
    hc::pair_rule(cfg,in,stow);
    const char* partner_why[2]={refusal[1],refusal[0]};
    // Pass 2 (per hand): decision, then keep / create / release our Gob.
    hc::Decision d[2]{};bool shown[2]={false,false},tried[2]={false,false};hc::Result res[2]{hc::Result::ok,hc::Result::ok};
    for(unsigned h=0;h<2;++h){
        d[h]=hc::decide(cfg,f,in[h],holster01_state[h]);
        if(d[h].show_holster){
            tried[h]=true;
            const hc::Result r=guard_ok?holster01_reg.ensure(h,owner,body,stow[h],item_model[h],socket[h],polled_equipment.revision):hc::Result::guard;
            res[h]=r;shown[h]=r==hc::Result::ok||r==hc::Result::kept;
            if(r==hc::Result::ok){
                holster01_vis[h]=1;{const auto rr=hn::root(holster01_reg.rec[h].child);if(rr.part&&rr.visible)holster01_vis[h]=rr.visible;}
                holster01_dup_hidden[h]=false;
                if(!holster01_ident_logged){holster01_ident_logged=true;
                    log("HOLSTER01 identity slot=%c root_part=%d name_tag=%d (Gob+0x64 \"kja_holster01\"; 0 = identity by root Part + model only)",
                        h?'l':'r',int(holster01_io.ours(holster01_reg.rec[h].child)),int(holster01_io.tagged!=0));}
            }
            if(shown[h]){holster01_trs[h]=socket[h].trs;if(!holster01_io.placed(holster01_reg.rec[h].child,socket[h].trs))holster01_io.place(holster01_reg.rec[h].child,socket[h].trs);}
            else if(r!=hc::Result::faulted){auto& x=holster01_refused[h];x.body=body;x.revision=polled_equipment.revision;x.stow=stow[h];strncpy_s(x.model,item_model[h],_TRUNCATE);}
            if(r!=hc::Result::kept){char line[200];
                sprintf_s(line,"body=%s slot=%c item=%s stow=%s row=%s node=%s rows=%s result=%s",body_model[0]?body_model:"?",h?'l':'r',item_model[h][0]?item_model[h]:"?",
                    hc::stow_name(stow[h]),hc::row_name(hc::row_stow(stow[h],in[h].weapon_class)),socket[h].hook?socket[h].hook:"-",
                    cfg.rows&&kja_holster01_sockets::has_body(body_model)?"body":"default",hc::result_name(r));
                if(strcmp(line,holster01_logged_stow[h])){strcpy_s(holster01_logged_stow[h],line);log("HOLSTER01 stow %s",line);}}
        }else if(holster01_reg.rec[h].child){
            const unsigned calls=holster01_reg.native_calls;holster01_reg.release(h,body);
            log("HOLSTER01 release slot=%c reason=%s native_calls=%u",h?'l':'r',d[h].reason,holster01_reg.native_calls-calls);holster01_logged_stow[h][0]=0;
        }
    }
    // Pair rule, same frame (v002): a holster Gob refused now takes the partner back to the hand before anything renders.
    if(cfg.pair)for(unsigned h=0;h<2;++h){const unsigned o=1-h;
        if(!tried[h]||shown[h]||res[h]==hc::Result::faulted||!shown[o])continue;
        const unsigned calls=holster01_reg.native_calls;holster01_reg.release(o,body);shown[o]=false;
        d[o].where=hc::Where::hand;d[o].reason="pair";d[o].show_holster=d[o].hide_hand=false;
        holster01_state[o].where=hc::Where::hand;holster01_state[o].reason="pair";partner_why[o]=hc::result_name(res[h]);
        log("HOLSTER01 release slot=%c reason=pair partner=%c:%s native_calls=%u",o?'l':'r',h?'l':'r',hc::result_name(res[h]),holster01_reg.native_calls-calls);
        holster01_logged_stow[o][0]=0;
    }
    for(unsigned h=0;h<2;++h){
        want_hide[h]=d[h].hide_hand&&shown[h];   // never hide K2's hand Gob unless our holster Gob really exists
        char place[96];sprintf_s(place,"slot=%c where=%s reason=%s fp=%d hide_hand=%d",h?'l':'r',hc::where_name(d[h].where),d[h].reason,int(f.first_person),int(want_hide[h]));
        if(strcmp(place,holster01_logged_place[h])){strcpy_s(holster01_logged_place[h],place);
            const bool pair=!strcmp(d[h].reason,"pair");char why[64];
            if(pair)sprintf_s(why,"pair partner=%c:%s",h?'r':'l',partner_why[h]);
            else strcpy_s(why,d[h].where==hc::Where::hand&&!in[h].socket_ok?refusal[h]:"-");
            log("HOLSTER01 place %s class=%u base=%u stow=%s row=%s refusal=%s",place,in[h].weapon_class,in[h].base_item,hc::stow_name(stow[h]),
                hc::row_name(hc::row_stow(stow[h],in[h].weapon_class)),why);}
    }
    if(graph_ok&&!fpv01_render)holster01_hide_sync(body,g,hand_index,want_hide);
    else if(holster01_hidden_count)holster01_unhide(body,f.first_person?"first_person":"graph"); // FPV01 owns the hand Gobs in first person
}
// Render time (KjaPoseBeforeSkin, after native Animate, before the Parts draw): re-assert the third-person hand hide and our
// root Part TRS. Never in first person (FPV01 owns visibility there), never on a Gob that left the live body or is not ours.
// v002 duplicate guard: in a third-person render our Gob of a slot shows only while that slot's K2 hand Gob is in the hidden
// set (first person decided in the tick but the frame rendered third person: the hand weapon shows, the holster does not).
// v002 receipt: once per slot, the measured world distance of our root Part from its hook Part vs the socket translation.
void holster01_receipt(unsigned h,uintptr_t gob,uintptr_t body){
    holster01_receipt_done[h]=true;
    const auto& rec=holster01_reg.rec[h];float pr[3]{},ph[3]{};uintptr_t hook=0;
    __try{hook=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,const char*)>(0x4587f0)(body,rec.hook);}__except(EXCEPTION_EXECUTE_HANDLER){hook=0;}
    const uintptr_t part=kja_holster01_native::root(gob).part;
    if(!hook||!part||!kja_holster01_native::world_pos(part,pr)||!kja_holster01_native::world_pos(hook,ph)){
        log("HOLSTER01 receipt slot=%c hook=%s root_trs=unmeasured (world pose refused)",h?'l':'r',rec.hook);return;}
    const auto& t=holster01_trs[h].p;const double want=std::sqrt(t.x*t.x+t.y*t.y+t.z*t.z);
    const double dx=pr[0]-ph[0],dy=pr[1]-ph[1],dz=pr[2]-ph[2],got=std::sqrt(dx*dx+dy*dy+dz*dz);
    const char* verdict=std::fabs(got-want)<=0.02?"honoured":(got<0.01&&want>0.03)?"ignored":"unclear";
    log("HOLSTER01 receipt slot=%c hook=%s root_dz_m=%.3f root_dist_m=%.3f socket_dist_m=%.3f root_trs=%s",h?'l':'r',rec.hook,dz,got,want,verdict);
}
void holster01_before_skin(uintptr_t gob){
    if(holster13s1::enabled){holster13s1::before_skin(gob);return;}
    if(!gob||GetCurrentThreadId()!=game_thread||!holster01_cfg.enabled||fpv01_render)return;
    if(holster01_reg.faulted||kja_holster01_native::context.faulted)return;
    const bool ours=holster01_reg.owned(gob);
    unsigned hidden=24;for(unsigned i=0;i<holster01_hidden_count;++i)if(holster01_hidden[i].r.gob==gob){hidden=i;break;}
    if(!ours&&hidden==24)return;
    const uintptr_t body=holster01_body_now();if(!body)return;
    if(ours){for(unsigned h=0;h<2;++h){const auto& rec=holster01_reg.rec[h];
        if(rec.child!=gob||rec.body!=body||!holster01_reg.mine(body,gob))continue;
        if(!holster01_io.placed(gob,holster01_trs[h]))holster01_io.place(gob,holster01_trs[h]);
        bool hand_hidden=false;if(holster01_hidden_body==body)for(unsigned i=0;i<holster01_hidden_count;++i)if(holster01_hidden[i].hand==h)hand_hidden=true;
        const auto r=kja_holster01_native::root(gob);if(!r.part)continue;
        __try{auto& byte=*reinterpret_cast<uint8_t*>(r.part+0x2c);const uint8_t want=hand_hidden?holster01_vis[h]:uint8_t(0);if(byte!=want)byte=want;}
        __except(EXCEPTION_EXECUTE_HANDLER){continue;}
        if(holster01_dup_hidden[h]!=!hand_hidden){holster01_dup_hidden[h]=!hand_hidden;
            log("HOLSTER01 duplicate_guard slot=%c holster_hidden=%d (third-person render, K2 hand weapon %s)",h?'l':'r',int(!hand_hidden),hand_hidden?"hidden":"shown");}
        if(hand_hidden&&!holster01_receipt_done[h])holster01_receipt(h,gob,body);
    }return;}
    auto& e=holster01_hidden[hidden];if(!holster01_still_attached(body,e))return;
    __try{auto& byte=*reinterpret_cast<uint8_t*>(e.r.part+0x2c);if(byte){e.r.visible=byte;byte=0;}}
    __except(EXCEPTION_EXECUTE_HANDLER){}
}
