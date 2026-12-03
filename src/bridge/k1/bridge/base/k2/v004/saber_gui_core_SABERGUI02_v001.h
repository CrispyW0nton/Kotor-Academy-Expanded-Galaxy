#pragma once
// SABERGUI02 v002 (review fixes, Claude 2026-10-07): drag button = the engine's left-button latch, cursor in panel space
// (panel_cursor), grant never in the 001EBO droid prologue (prologue_module). File name kept (v001 is integrated in k2/v004).
// SABERGUI02 v001 pure model (Claude, 2026-10-07, card SABERGUI02 = PROGRAM.md round 17 item 15): SABERGUI01 v002's model of
// the full lightsaber customization screen (chargen step 5 "Lightsaber", screen A of
// research/c010_content_v001/saber_claude/GUI_IMPL_SPEC_v001.md, and the workbench Customize mode) plus:
//  * mouse drag-to-rotate for the live 3D preview (Drag: yaw from horizontal motion, pitch from vertical motion, clamped),
//    with JKA's idle spin (ui_shared.cpp Item_Model_Paint: yaw = refdef.time/20 = 50 deg/s) resuming 2 s after release;
//  * square_fit: crystal / hilt icons keep a square shape under BindControl's non-uniform x/y scaling (1920x1040);
//  * the design -> save-globals mapping (KJA_SBR_* of cards/SABER01b_r17_v001.md + the TECH_PLAN_v003 numeric mirror +
//    the vanilla 003EBO_PC_Hilt / 003EBO_PC_Lightsaber that 262TEL/950COR a_createpcsaber read);
//  * the playtest grant decision (stock template per family/colour, or the SABERSHIP01 UTI kja_lsb_/kja_dsb_<MV>);
//  * ApplyOnce: the in-process design captured at chargen OK is applied once in the new game (globals at the first playable
//    frame, grant when the Exile is the controlled creature), dropped by any save load (PrepareSaveLoad), never repeated.
// No windows.h, no engine pointer: the native layer (saber_gui_native_SABERGUI02_v001.h) only binds tags, forwards events
// and copies these views onto native controls. Offline suite: tests_saber_gui_SABERGUI02_v001.cpp.
//
// S-MV: every ModelVariation comes from a TABLE (StockMv / the hilt rows below), never from arithmetic on a hilt or colour
// ordinal. The hilt rows are the v004 content workflow's install manifest
// research/c010_content_v001/v004_addon/saber_ship_v001/install_manifest_sbs_v001.json (sha256 c1781216...a4952): 8 hilts x
// all 10 native colours, models w_lghtsbr_NNN / w_dblsbr_NNN, icons iw_*_NNN, UTIs kja_lsb_NNN / kja_dsb_NNN. A row is offered
// only when Catalog::probe finds its model in the effective resources (content not installed = Standard only).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <string>
#include <vector>

namespace kja_sabergui {

enum class Type : uint8_t { lightsaber=0, short_lightsaber=1, double_bladed=2, two_lightsabers=3 };
enum class Family : uint8_t { single=0, short_blade=1, staff=2 };
constexpr int type_count=4, colour_count=10, row_count=7, hand_count=2;
constexpr int standard=0;   // hilt id 0 = the native Standard hilt of the family; 1.. = hilt_rows()[id-1]

inline Family family_of(Type t) {
    return t==Type::short_lightsaber?Family::short_blade:(t==Type::double_bladed?Family::staff:Family::single);
}
// CSWBaseItem +0xAC (camerahook / upcrystals column selector, CSWGuiUpgrade::UpdateItemPreview / OnInstallComponentPicked):
// 41 = Long (LongMdlVar), 40 = Short, 39 = Double [C 0x008CDB00, 0x008CD2C0].
inline bool family_from_hook(int hook,Family& f) {
    if(hook==41){f=Family::single;return true;} if(hook==40){f=Family::short_blade;return true;}
    if(hook==39){f=Family::staff;return true;} return false;
}
inline int hook_of(Family f){return f==Family::single?41:(f==Family::short_blade?40:39);}
inline const char* type_text(Type t) {
    switch(t){case Type::lightsaber:return "Lightsaber";case Type::short_lightsaber:return "Short Lightsaber";
    case Type::double_bladed:return "Double-Bladed Lightsaber";case Type::two_lightsabers:return "Two Lightsabers";}
    return "";
}
// Colour index = SABER01b / a_createpcsaber order. Names: K2's own crystal names ("Crystal, Cyan" strref 130467 for 0;
// the content lane's item titles use the same words).
inline const char* colour_name(int c) {
    static const char* n[colour_count]={"Cyan","Red","Green","Blue","Yellow","Violet","Orange","Silver","Bronze","Viridian"};
    return c>=0&&c<colour_count?n[c]:"";
}
// Crystal buttons: BTN_CRYSTAL<k> shows colour strip[k] (order 1..9,0; two rows of five). The icon is authored in the layout.
constexpr std::array<int,colour_count> strip{{1,2,3,4,5,6,7,8,9,0}};
inline int strip_slot(int colour){for(int k=0;k<colour_count;++k)if(strip[size_t(k)]==colour)return k;return -1;}
// upcrystals ModelVariation of the crystal item behind each colour -> iw_sbrcrstl_0NN (spec 3.5 [C]).
inline const char* crystal_icon(int c) {
    static const char* n[colour_count]={"iw_sbrcrstl_021","iw_sbrcrstl_018","iw_sbrcrstl_024","iw_sbrcrstl_014",
        "iw_sbrcrstl_015","iw_sbrcrstl_017","iw_sbrcrstl_023","iw_sbrcrstl_010","iw_sbrcrstl_020","iw_sbrcrstl_016"};
    return c>=0&&c<colour_count?n[c]:"";
}
// Standard (stock template) ModelVariation per family and colour: SABER01b stock_templates_private_v001.h (corroborated
// against the root Override/BIF g_w_*sbr* UTIs) == GUI_IMPL_SPEC 6.2.
inline int stock_mv(Family f,int c) {
    static const uint8_t t[3][colour_count]={{8,2,3,1,4,5,7,10,11,9},{7,2,3,1,4,5,6,9,10,8},{7,2,3,1,4,5,6,9,10,8}};
    return c>=0&&c<colour_count&&unsigned(f)<3?t[unsigned(f)][c]:-1;
}
struct HiltRow { const char* key; const char* name; Family family; uint8_t mv[colour_count]; const char* description; };
// install_manifest_sbs_v001.json rows (display order = director-approved names, GUI_IMPL_SPEC 3.3; not identity).
inline const std::array<HiltRow,8>& hilt_rows() {
    static const std::array<HiltRow,8> r{{
        {"single_1","Arbiter",Family::single,{128,129,130,131,132,133,134,135,136,137},"A black-gripped hilt under a steel emitter shroud."},
        {"single_2","Retaliator",Family::single,{140,141,142,143,144,145,146,147,148,149},"A heavy steel hilt with bronze-lined cut-outs."},
        {"single_3","Mediator",Family::single,{152,153,154,155,156,157,158,159,160,161},"A leather-wrapped grip inlaid with copper, under a dark red emitter collar."},
        {"single_4","Adept",Family::single,{164,165,166,167,168,169,170,171,172,173},"A squared steel hilt with a brass inlay and a heavy emitter shroud."},
        {"single_9","Firebrand",Family::single,{224,225,226,227,228,229,230,231,232,233},"A ribbed violet-black hilt with a red activator plate."},
        {"luke","Pathfinder",Family::single,{92,93,94,95,96,97,98,99,100,101},"A slim steel hilt with a ribbed black grip and a flared emitter."},
        {"dual_2","Avenger",Family::staff,{140,141,142,143,144,145,146,147,148,149},"A long steel staff hilt with dark centre grips and brass end caps."},
        {"dual_5","Vanquisher",Family::staff,{176,177,178,179,180,181,182,183,184,185},"A steel staff hilt with dark centre panels and brass emitter cups."},
    }};
    return r;
}
inline const char* standard_description(){return "A plain steel hilt of common Jedi make.";}
inline const char* model_prefix(Family f){return f==Family::single?"w_lghtsbr":(f==Family::short_blade?"w_shortsbr":"w_dblsbr");}
inline std::string resref(const char* prefix,int mv){char b[24]{};std::snprintf(b,sizeof b,"%s_%03d",prefix,mv);return b;}

// ------------------------------------------------------------------------------------------------ catalog (effective data)
class Catalog {
    std::array<std::array<bool,colour_count>,3> stock_{};          // stock model present per family/colour
    std::vector<std::array<bool,colour_count>> conv_;               // converted row present per hilt/colour
public:
    Catalog(){for(auto& f:stock_)f.fill(true);conv_.assign(hilt_rows().size(),{});}
    // exists(model_resref) -> true when the MDL resolves through the engine's effective resources.
    template<class Exists> void probe(Exists exists) {
        for(unsigned f=0;f<3;++f)for(int c=0;c<colour_count;++c)
            stock_[f][size_t(c)]=exists(resref(model_prefix(Family(f)),stock_mv(Family(f),c)));
        for(size_t h=0;h<hilt_rows().size();++h){const auto& r=hilt_rows()[h];
            for(int c=0;c<colour_count;++c)conv_[h][size_t(c)]=exists(resref(model_prefix(r.family),r.mv[c]));}
    }
    void set_all(bool stock,bool converted){for(auto& f:stock_)f.fill(stock);for(auto& h:conv_)h.fill(converted);}
    const HiltRow* row(Family f,int hilt) const {
        if(hilt<1||size_t(hilt)>hilt_rows().size())return nullptr;const auto& r=hilt_rows()[size_t(hilt-1)];
        return r.family==f?&r:nullptr;
    }
    bool available(Family f,int hilt,int c) const {
        if(c<0||c>=colour_count||unsigned(f)>2)return false;
        if(hilt==standard)return stock_[unsigned(f)][size_t(c)];
        return row(f,hilt)&&conv_[size_t(hilt-1)][size_t(c)];
    }
    unsigned colours(Family f,int hilt) const {unsigned m=0;for(int c=0;c<colour_count;++c)if(available(f,hilt,c))m|=1u<<c;return m;}
    // Rows offered for a family, fixed display order: Standard first and never absent, then converted rows with any colour.
    std::vector<int> hilts(Family f) const {
        std::vector<int> out{standard};
        for(size_t h=0;h<hilt_rows().size();++h)if(hilt_rows()[h].family==f&&colours(f,int(h+1)))out.push_back(int(h+1));
        if(out.size()>size_t(row_count))out.resize(size_t(row_count));
        return out;
    }
    int mv(Family f,int hilt,int c) const {
        if(!available(f,hilt,c))return -1;
        return hilt==standard?stock_mv(f,c):row(f,hilt)->mv[c];
    }
    std::string model(Family f,int hilt,int c) const {const int m=mv(f,hilt,c);return m<0?std::string():resref(model_prefix(f),m);}
    std::string icon(Family f,int hilt,int c) const {const int m=mv(f,hilt,c);return m<0?std::string():"i"+resref(model_prefix(f),m);}
    const char* name(Family f,int hilt) const {if(hilt==standard)return "Standard";const auto* r=row(f,hilt);return r?r->name:"";}
    const char* description(Family f,int hilt) const {if(hilt==standard)return standard_description();const auto* r=row(f,hilt);return r?r->description:"";}
    // Persistent key (SABER01b global_plan / RACE01-UI SaberDesign): family_hilt, e.g. single_native, staff_dual_2.
    std::string key(Family f,int hilt) const {
        static const char* fam[3]={"single","short","staff"};if(unsigned(f)>2)return {};
        if(hilt==standard)return std::string(fam[unsigned(f)])+"_native";const auto* r=row(f,hilt);
        return r?std::string(fam[unsigned(f)])+"_"+r->key:std::string();
    }
    // Item MV -> {hilt, colour} by table lookup only (D3). False = special (Heart, Mantle, ...) or unknown.
    bool reverse(Family f,int mv,int& hilt,int& c) const {
        for(int k=0;k<colour_count;++k)if(stock_mv(f,k)==mv){hilt=standard;c=k;return true;}
        for(size_t h=0;h<hilt_rows().size();++h){const auto& r=hilt_rows()[h];if(r.family!=f)continue;
            for(int k=0;k<colour_count;++k)if(r.mv[k]==mv){hilt=int(h+1);c=k;return true;}}
        return false;
    }
};

// Colour kept on a hilt change when the new hilt has it; otherwise Blue, Green, Yellow, Red, then strip order (spec 3.5).
inline int fallback_colour(const Catalog& cat,Family f,int hilt,int current) {
    if(cat.available(f,hilt,current))return current;
    for(int c:{3,2,4,1})if(cat.available(f,hilt,c))return c;
    for(int c:strip)if(cat.available(f,hilt,c))return c;
    return -1;
}
// Recommended (spec 3.6): Lightsaber + Standard + class colour. classes.2da: 3 Jedi Guardian Blue, 4 Jedi Consular Green,
// 5 Jedi Sentinel Yellow; any other class Blue [I: convention].
inline int class_colour(int class_id){return class_id==4?2:(class_id==5?4:3);}

// ------------------------------------------------------------------------------------------------ design
struct Design {
    Type type=Type::lightsaber;
    std::array<int,hand_count> hilt{{standard,standard}};
    std::array<int,hand_count> colour{{3,3}};
    bool valid=false;
};
inline bool operator==(const Design& a,const Design& b){return a.type==b.type&&a.hilt==b.hilt&&a.colour==b.colour&&a.valid==b.valid;}
inline bool operator!=(const Design& a,const Design& b){return !(a==b);}
inline int hands_of(Type t){return t==Type::two_lightsabers?2:1;}
// One item per hand: what a design resolves to (Two Lightsabers = two single items).
struct Item { Family family=Family::single; int hilt=standard, colour=0, mv=-1; std::string key, model, icon; };
inline bool resolve(const Catalog& cat,const Design& d,std::vector<Item>& out) {
    out.clear();if(!d.valid||unsigned(d.type)>3)return false;const Family f=family_of(d.type);
    for(int h=0;h<hands_of(d.type);++h){Item i;i.family=f;i.hilt=d.hilt[size_t(h)];i.colour=d.colour[size_t(h)];
        i.mv=cat.mv(f,i.hilt,i.colour);if(i.mv<0){out.clear();return false;}
        i.key=cat.key(f,i.hilt);i.model=cat.model(f,i.hilt,i.colour);i.icon=cat.icon(f,i.hilt,i.colour);out.push_back(i);}
    return true;
}
// RACE01-UI SaberDesign / SABER01b global_plan form: single 0 (includes Short, D1), dual 1, staff 2.
struct Choice { int form=0; std::string hilt1, hilt2; int colour1=0, colour2=0; bool valid=false; };
inline Choice to_choice(const Catalog& cat,const Design& d) {
    Choice c;std::vector<Item> items;if(!resolve(cat,d,items))return c;
    c.form=d.type==Type::two_lightsabers?1:(d.type==Type::double_bladed?2:0);
    c.hilt1=items[0].key;c.colour1=items[0].colour;
    if(items.size()>1){c.hilt2=items[1].key;c.colour2=items[1].colour;}
    c.valid=true;return c;
}

// ------------------------------------------------------------------------------------------------ turntable (spec 5)
// Same rules as SABER01b HiltPaneState: 50 deg/s (one turn per 7.2 s, JKA refdef.time/20), dt in (0, 0.25] else ignored,
// NaN/inf/negative rejected, wrap [0,360), drag pauses and resumes 2 s (visible time) after release, hidden = no advance.
// v2 (SABERGUI02): a pitch the player drags (clamped to +-max_pitch; the idle spin never changes it), reset with the yaw on a
// type/hilt change. pitch==0 keeps the v002 pose path byte-for-byte (no extra quaternion).
struct Turntable {
    float rate=50.f, yaw=30.f, start=30.f, pause=0.f, pitch=0.f, max_pitch=75.f;
    bool visible=true, dragging=false;
    void reset(){yaw=start;pitch=0.f;}
    bool tick(float dt) {
        if(!(dt>0.f)||!std::isfinite(dt)||dt>0.25f||!visible)return false;
        if(dragging)return false;
        if(pause>0.f){pause-=dt;if(pause>0.f)return false;}
        yaw=std::fmod(yaw+rate*dt,360.f);if(yaw<0.f)yaw+=360.f;return true;
    }
    void drag(float delta_deg,float delta_pitch=0.f){
        if(!std::isfinite(delta_deg)||!std::isfinite(delta_pitch))return;dragging=true;
        yaw=std::fmod(yaw+delta_deg,360.f);if(yaw<0.f)yaw+=360.f;
        const float m=std::fabs(max_pitch)>89.f?89.f:std::fabs(max_pitch);
        pitch+=delta_pitch;if(pitch>m)pitch=m;if(pitch<-m)pitch=-m;}
    void release(){if(dragging){dragging=false;pause=2.f;}}
};

// ------------------------------------------------------------------------------------------------ mouse drag (SABERGUI02)
// Input each frame (v002 review fixes, [C] exact EXE + engine analysis):
//  * button: the engine's left-button latch g_LeftMouseButtonDown 0x00A7FCC0 (CClientExoAppInternal::HandleLMouseDown
//    0x007B3569 writes 1, HandleLMouseUp 0x007B3689 writes 0). v001 read CSWGuiManager +0x1C bit 0, which is NOT the held
//    button: HandleLMouseDown 0x004131E0 stores (arg & 1) there and the caller passes (action value == -1), and
//    CExoInputInternal::HandleMouseMessage 0x0072E030 queues 1 for WM_LBUTTONDOWN and -1 only for WM_LBUTTONDBLCLK, so a
//    normal press clears it and the v001 drag could never start;
//  * cursor: CSWGuiManager +0x00 x, +0x04 y (HandleMouseMove 0x00412C00) are SCREEN pixels; control extents are PANEL
//    pixels. panel_cursor() applies exactly CSWGuiPanel::HitCheckMouse 0x0040EAE0's transform before the view test.
// A drag starts only on the press edge with the cursor inside the 3D view (a press that began on a crystal or a row never
// rotates; a button already held when the screen opens never starts one). While held, motion anywhere rotates: one full view
// width = yaw_per_width degrees, one full view height = pitch_per_height degrees (signs from the INI). Release ends it; a
// jump larger than the view (cursor warp, alt-tab) is ignored for that frame.
struct DragInput { int x=0, y=0; bool down=false; };
struct DragStep { float dyaw=0.f, dpitch=0.f; bool began=false, ended=false, active=false; };
class Drag {
    bool active_=false, was_down_=true; int lx_=0, ly_=0;
public:
    DragStep step(const DragInput& in,const std::array<int,4>& view,float yaw_per_width=360.f,float pitch_per_height=180.f){
        DragStep s;const bool inside=view[2]>0&&view[3]>0&&in.x>=view[0]&&in.x<view[0]+view[2]&&in.y>=view[1]&&in.y<view[1]+view[3];
        if(!in.down){s.ended=active_;active_=false;was_down_=false;return s;}
        if(!active_){if(!was_down_&&inside){active_=true;lx_=in.x;ly_=in.y;s.began=true;s.active=true;}was_down_=true;return s;}
        s.active=true;const int dx=in.x-lx_,dy=in.y-ly_;lx_=in.x;ly_=in.y;
        if(view[2]<=0||view[3]<=0||std::abs(dx)>view[2]||std::abs(dy)>view[3])return s;
        s.dyaw=float(dx)*yaw_per_width/float(view[2]);s.dpitch=float(dy)*pitch_per_height/float(view[3]);return s;
    }
    void cancel(){active_=false;was_down_=true;}
    bool active() const {return active_;}
};
// CSWGuiPanel::HitCheckMouse 0x0040EAE0 / GetAdjustedExtent 0x00410020 [C]: panel flags (+0x48) bit 0 clear = an unscaled
// 640x480 panel centred by ((render_w-640)/2, (render_h-480)/2) [0x009F42A4 / 0x009F42A8]; set = minus the panel extent x/y
// (+0x04/+0x08), to which flags bits 4/5 add the manager's centring term ((short +0x6C/+0x6E) - 640/480)/2 unless bit 3.
// Integer division truncates toward zero (cdq; sub; sar), as C++ int division does.
struct PanelFrame { int x=0, y=0; uint32_t flags=1u; int render_w=800, render_h=600, manager_w=800, manager_h=600; };
inline std::array<int,2> panel_cursor(const PanelFrame& f,int x,int y){
    if(!(f.flags&1u))return {x-(f.render_w-640)/2,y-(f.render_h-480)/2};
    int ax=f.x,ay=f.y;
    if(!((f.flags>>3)&1u)){if((f.flags>>4)&1u)ax+=(f.manager_w-640)/2;if((f.flags>>4)&2u)ay+=(f.manager_h-480)/2;}
    return {x-ax,y-ay};
}
// The K2 droid prologue (T3-M4 aboard the Ebon Hawk) is module 001EBO. The playtest grant never runs there, whatever
// PLAYDROID01 reports (it may be off, faulted, or not yet classified on the first frames of the module).
inline bool prologue_module(const char* m){
    const char* p="001ebo";if(!m)return false;
    for(int i=0;;++i){char c=m[i];if(c>='A'&&c<='Z')c=char(c+32);if(c!=p[i])return false;if(!c)return true;}
}

// ------------------------------------------------------------------------------------------------ screen A (chargen step)
struct RowView { int hilt=-1; std::string text, icon; bool visible=false, selected=false; };
struct StepView {
    std::string type, crystal, hilt_name, description;
    bool hands=false; int hand=0;
    std::array<RowView,row_count> rows{};
    std::array<bool,colour_count> crystal_enabled{}, crystal_selected{};   // by strip slot
    std::string model[hand_count];
};
enum class Event : uint8_t { none, type_changed, hand_changed, hilt_changed, colour_changed, recommended, ok, cancel, refused };
class StepModel {
    const Catalog& cat_;
    Design cur_{}, saved_{};
    bool has_saved_=false, done_=false;
    int hand_=0, class_id_=-1, fixed_colour_=-1;
    bool reset_yaw_=false;
    bool colour_ok(int h,int c) const {return cat_.available(family_of(cur_.type),cur_.hilt[size_t(h)],c);}
    std::vector<int> offered_hilts(Family f) const {
        auto list=cat_.hilts(f);
        if(fixed_colour_>=0)
            list.erase(std::remove_if(list.begin(),list.end(),[&](int h){return !cat_.available(f,h,fixed_colour_);}),list.end());
        return list;
    }
    void fix_hand(int h) {
        const Family f=family_of(cur_.type);
        const auto list=offered_hilts(f);
        int& hilt=cur_.hilt[size_t(h)];
        if(std::find(list.begin(),list.end(),hilt)==list.end())hilt=list.empty()?standard:list.front();
        if(fixed_colour_>=0){cur_.colour[size_t(h)]=fixed_colour_;return;}
        int c=fallback_colour(cat_,f,hilt,cur_.colour[size_t(h)]);
        cur_.colour[size_t(h)]=c<0?3:c;
    }
public:
    explicit StepModel(const Catalog& c):cat_(c){}
    // First open applies Recommended; a reopen shows the last OK'd design (spec 3.6).
    void open(int class_id,int fixed_colour=-1) {
        class_id_=class_id;fixed_colour_=fixed_colour;hand_=0;reset_yaw_=true;
        if(!has_saved_){recommended();return;}
        cur_=saved_;
        if(fixed_colour_>=0){fix_hand(0);fix_hand(1);}
    }
    void recommended() {
        cur_=Design{};cur_.type=Type::lightsaber;cur_.colour={{class_colour(class_id_),class_colour(class_id_)}};
        fix_hand(0);fix_hand(1);cur_.valid=true;hand_=0;reset_yaw_=true;
    }
    Event step_type(int dir) {
        if(dir!=1&&dir!=-1)return Event::refused;
        cur_.type=Type((int(cur_.type)+dir+type_count)%type_count);
        hand_=0;fix_hand(0);fix_hand(1);reset_yaw_=true;return Event::type_changed;
    }
    Event set_hand(int h) {
        if(cur_.type!=Type::two_lightsabers||h<0||h>1)return Event::refused;
        if(h==hand_)return Event::none;hand_=h;reset_yaw_=true;return Event::hand_changed;
    }
    Event select_row(int row) {
        const auto list=offered_hilts(family_of(cur_.type));if(row<0||size_t(row)>=list.size())return Event::refused;
        int& hilt=cur_.hilt[size_t(hand_)];if(hilt==list[size_t(row)])return Event::none;
        hilt=list[size_t(row)];
        const int c=fixed_colour_>=0?fixed_colour_:fallback_colour(cat_,family_of(cur_.type),hilt,cur_.colour[size_t(hand_)]);
        if(c<0)return Event::refused;cur_.colour[size_t(hand_)]=c;reset_yaw_=true;return Event::hilt_changed;
    }
    Event select_slot(int slot){return slot<0||slot>=colour_count?Event::refused:select_colour(strip[size_t(slot)]);}
    Event select_colour(int c) {
        if((fixed_colour_>=0&&c!=fixed_colour_)||!colour_ok(hand_,c))return Event::refused;
        if(cur_.colour[size_t(hand_)]==c)return Event::none;
        cur_.colour[size_t(hand_)]=c;return Event::colour_changed;   // a colour change keeps the yaw
    }
    // OK: the design becomes the step result; Cancel: back to the last OK'd design (or none) byte-identical.
    Design ok(){cur_.valid=true;saved_=cur_;has_saved_=true;done_=true;return saved_;}
    // A design OK'd in an earlier open of this chargen (the panel object is rebuilt on every open).
    void seed(const Design& d){if(d.valid){saved_=d;has_saved_=true;done_=true;}}
    void cancel(){cur_=has_saved_?saved_:Design{};hand_=0;}
    bool done() const {return done_;}
    bool has_saved() const {return has_saved_;}
    const Design& current() const {return cur_;}
    const Design& saved() const {return saved_;}
    int hand() const {return hand_;}
    bool take_reset_yaw(){const bool r=reset_yaw_;reset_yaw_=false;return r;}
    std::vector<Item> items() const {std::vector<Item> v;Design d=cur_;d.valid=true;resolve(cat_,d,v);return v;}
    StepView view() const {
        StepView v;const Family f=family_of(cur_.type);const int h=hand_;
        v.type=type_text(cur_.type);v.hands=cur_.type==Type::two_lightsabers;v.hand=h;
        const auto list=offered_hilts(f);
        for(size_t i=0;i<list.size()&&i<size_t(row_count);++i){auto& r=v.rows[i];r.hilt=list[i];r.visible=true;
            r.selected=list[i]==cur_.hilt[size_t(h)];r.text=cat_.name(f,list[i]);
            if(v.hands&&h==1&&list[i]==cur_.hilt[0])r.text+="   (Main)";
            const int c=fixed_colour_>=0?fixed_colour_:fallback_colour(cat_,f,list[i],cur_.colour[size_t(h)]);
            if(c>=0)r.icon=cat_.icon(f,list[i],c);}
        for(int k=0;k<colour_count;++k){const int c=strip[size_t(k)];
            v.crystal_enabled[size_t(k)]=(fixed_colour_<0||c==fixed_colour_)&&colour_ok(h,c);
            v.crystal_selected[size_t(k)]=cur_.colour[size_t(h)]==c;}
        v.crystal=colour_name(cur_.colour[size_t(h)]);v.hilt_name=cat_.name(f,cur_.hilt[size_t(h)]);
        v.description=std::string(v.hands?(h?"Off hand. ":"Main hand. "):"")+cat_.description(f,cur_.hilt[size_t(h)]);
        for(int k=0;k<hands_of(cur_.type);++k)v.model[k]=cat_.model(f,cur_.hilt[size_t(k)],cur_.colour[size_t(k)]);
        return v;
    }
};

// ------------------------------------------------------------------------------------------------ workbench Customize
enum class CustomizeState : uint8_t { refused_item, special, no_choice, ready };
inline const char* name(CustomizeState s){switch(s){case CustomizeState::refused_item:return "refused_item";
    case CustomizeState::special:return "special";case CustomizeState::no_choice:return "no_choice";case CustomizeState::ready:return "ready";}return "?";}
struct CustomizeView { std::string type, crystal, crystal_icon, hilt_name, description; std::array<RowView,row_count> rows{};
    bool ok_enabled=false; std::string model; };
// Hilt-change-only: the item keeps its colour (crystal), name, upgrades and properties; the write set is exactly the
// ModelVariation byte (CSWSItem +0x2A4). Unknown base items refuse; an MV that is neither stock nor a table row is special.
class CustomizeModel {
    const Catalog& cat_;
    Family family_=Family::single;
    CustomizeState state_=CustomizeState::refused_item;
    int installed_hilt_=standard, colour_=0, selected_=standard, original_mv_=-1;
public:
    explicit CustomizeModel(const Catalog& c):cat_(c){}
    CustomizeState begin(int baseitem_hook,int item_mv) {
        state_=CustomizeState::refused_item;original_mv_=item_mv;
        if(item_mv<0||item_mv>255||!family_from_hook(baseitem_hook,family_))return state_;
        if(!cat_.reverse(family_,item_mv,installed_hilt_,colour_)){state_=CustomizeState::special;return state_;}
        selected_=installed_hilt_;state_=CustomizeState::no_choice;
        if(rows().size()>1)state_=CustomizeState::ready;return state_;
    }
    // Rows: Standard + converted hilts that exist in the INSTALLED colour (the crystal never changes here).
    std::vector<int> rows() const {std::vector<int> out;if(state_==CustomizeState::refused_item||state_==CustomizeState::special)return out;
        for(int h:cat_.hilts(family_))if(cat_.available(family_,h,colour_))out.push_back(h);return out;}
    bool select_row(int row){const auto r=rows();if(state_!=CustomizeState::ready||row<0||size_t(row)>=r.size())return false;
        const bool changed=selected_!=r[size_t(row)];selected_=r[size_t(row)];return changed;}
    bool can_apply() const {return state_==CustomizeState::ready&&selected_!=installed_hilt_&&cat_.mv(family_,selected_,colour_)>0;}
    int new_mv() const {return can_apply()?cat_.mv(family_,selected_,colour_):-1;}
    // Writes exactly one byte; returns false (and writes nothing) when OK is not enabled.
    bool apply(uint8_t& mv_byte) const {const int m=new_mv();if(m<1||m>255||mv_byte!=uint8_t(original_mv_))return false;mv_byte=uint8_t(m);return true;}
    void cancel(){selected_=installed_hilt_;}
    CustomizeState state() const {return state_;}
    Family family() const {return family_;}
    int colour() const {return colour_;}
    int selected() const {return selected_;}
    int installed() const {return installed_hilt_;}
    int original_mv() const {return original_mv_;}
    CustomizeView view() const {
        CustomizeView v;v.type=type_text(family_==Family::single?Type::lightsaber:(family_==Family::short_blade?Type::short_lightsaber:Type::double_bladed));
        v.crystal=std::string("Crystal: ")+colour_name(colour_);v.crystal_icon=crystal_icon(colour_);
        if(state_==CustomizeState::special||state_==CustomizeState::refused_item){v.crystal="Crystal: special";v.crystal_icon.clear();
            v.description="This crystal keeps its own hilt.";return v;}
        const auto r=rows();
        for(size_t i=0;i<r.size()&&i<size_t(row_count);++i){auto& x=v.rows[i];x.hilt=r[i];x.visible=true;x.selected=r[i]==selected_;
            x.text=std::string(cat_.name(family_,r[i]))+(r[i]==installed_hilt_?"  (installed)":"");x.icon=cat_.icon(family_,r[i],colour_);}
        v.hilt_name=cat_.name(family_,selected_);v.description=std::string(cat_.description(family_,selected_))+" Only the hilt changes.";
        v.ok_enabled=can_apply();v.model=cat_.model(family_,selected_,colour_);return v;
    }
};

// ------------------------------------------------------------------------------------------------ save globals (SABERGUI02)
// Names and coding: cards/SABER01b_r17_v001.md (globalcat intents KJA_SBR_FORM/HILT1/HILT2/COL1/COL2/APPLIED, marker 0 untouched,
// 1 partial, 2 complete; nonzero never reapplies), GUI_IMPL_SPEC_v001 6.3 (FORM 0 single incl. Short, 1 dual, 2 staff; HILT2/COL2
// dual only), saber_story TECH_PLAN_v003 5 / SCRIPT_v003 3 numeric mirror (TYPE 0 none, 1 Lightsaber, 2 Short, 3 Two
// Lightsabers, 4 Double-Bladed; H1/H2 append-only hilt index; DUALHILT/DUALCOL 0 n/a, 1 same, 2 different) and the vanilla
// 003EBO_PC_Hilt (0 single, 1 short, 2 double) / 003EBO_PC_Lightsaber (colour index) that 262TEL a_createpcsaber maps
// 0..9 -> g_w_lghtsbr10/02/03/01/... [C extract_v001/ncs/a_createpcsaber__262tel.mod.txt].
constexpr const char* marker_global="KJA_SBR_APPLIED";
struct GlobalRow { const char* name; bool is_string; };
// The additive globalcat.2da rows this card ships (append-missing, case-insensitive Name, never overwrite).
inline const std::array<GlobalRow,11>& globalcat_rows(){
    static const std::array<GlobalRow,11> r{{{"KJA_SBR_FORM",false},{"KJA_SBR_HILT1",true},{"KJA_SBR_HILT2",true},{"KJA_SBR_COL1",false},
        {"KJA_SBR_COL2",false},{"KJA_SBR_APPLIED",false},{"KJA_SBR_TYPE",false},{"KJA_SBR_H1",false},{"KJA_SBR_H2",false},
        {"KJA_SBR_DUALHILT",false},{"KJA_SBR_DUALCOL",false}}};
    return r;
}
// Append-only hilt index (TECH_PLAN_v001 5 / SCRIPT_v003 3): never renumbered; 0 = none, 12+ reserved.
inline const std::array<const char*,12>& hilt_index_keys(){
    static const std::array<const char*,12> k{{"","single_native","single_single_1","single_single_2","single_single_3",
        "single_single_4","single_single_9","single_luke","short_native","staff_native","staff_dual_2","staff_dual_5"}};
    return k;
}
inline int hilt_index(const std::string& key){if(key.empty())return 0;
    for(size_t i=1;i<hilt_index_keys().size();++i)if(key==hilt_index_keys()[i])return int(i);return -1;}
inline int type_code(Type t){switch(t){case Type::lightsaber:return 1;case Type::short_lightsaber:return 2;
    case Type::two_lightsabers:return 3;case Type::double_bladed:return 4;}return 0;}
inline int form_code(Type t){return t==Type::two_lightsabers?1:(t==Type::double_bladed?2:0);}
struct GlobalValue { const char* name; bool is_string; int number; std::string text; };
// Every value in write order (the marker is written separately, before (1) and after (2) these). False = the design does not
// resolve in this catalog (nothing to write).
inline bool global_plan(const Catalog& cat,const Design& d,std::vector<GlobalValue>& out){
    out.clear();std::vector<Item> items;if(!resolve(cat,d,items))return false;
    const bool dual=d.type==Type::two_lightsabers;const Item& a=items[0];const Item* b=dual&&items.size()>1?&items[1]:nullptr;
    if(dual&&!b)return false;
    const int h1=hilt_index(a.key),h2=b?hilt_index(b->key):0;if(h1<=0||h2<0)return false;
    out.push_back({"KJA_SBR_FORM",false,form_code(d.type),{}});
    out.push_back({"KJA_SBR_HILT1",true,0,a.key});
    out.push_back({"KJA_SBR_HILT2",true,0,b?b->key:std::string()});
    out.push_back({"KJA_SBR_COL1",false,a.colour,{}});
    out.push_back({"KJA_SBR_COL2",false,b?b->colour:0,{}});
    out.push_back({"KJA_SBR_TYPE",false,type_code(d.type),{}});
    out.push_back({"KJA_SBR_H1",false,h1,{}});
    out.push_back({"KJA_SBR_H2",false,h2,{}});
    out.push_back({"KJA_SBR_DUALHILT",false,b?(a.key==b->key?1:2):0,{}});
    out.push_back({"KJA_SBR_DUALCOL",false,b?(a.colour==b->colour?1:2):0,{}});
    out.push_back({"003EBO_PC_Hilt",false,d.type==Type::short_lightsaber?1:(d.type==Type::double_bladed?2:0),{}});
    out.push_back({"003EBO_PC_Lightsaber",false,a.colour,{}});
    return true;
}

// ------------------------------------------------------------------------------------------------ playtest grant (SABERGUI02)
// Standard hilts: the native family/colour template (SABER01b stock_templates_private_v001: the 30 descriptors, = the
// templates 262TEL a_createpcsaber creates). Converted hilts: the SABERSHIP01 UTI whose resref digits are the MV
// (kja_lsb_<MV> on base item 8, kja_dsb_<MV> on base item 9; install_manifest_sbs_v001.json, 80 rows, tag = resref).
// Short is Standard-only. Two Lightsabers = two single items (main hand first); Double-Bladed = one staff item.
inline const char* stock_template(Family f,int c){
    static const char* t[3][colour_count]={
        {"g_w_lghtsbr10","g_w_lghtsbr02","g_w_lghtsbr03","g_w_lghtsbr01","g_w_lghtsbr04","g_w_lghtsbr05","g_w_lghtsbr08","g_w_lghtsbr09","g_w_lghtsbr07","g_w_lghtsbr11"},
        {"g_w_shortsbr10","g_w_shortsbr02","g_w_shortsbr03","g_w_shortsbr01","g_w_shortsbr04","g_w_shortsbr05","g_w_shortsbr08","g_w_shortsbr09","g_w_shortsbr07","g_w_shortsbr11"},
        {"g_w_dblsbr010","g_w_dblsbr002","g_w_dblsbr003","g_w_dblsbr001","g_w_dblsbr004","g_w_dblsbr005","g_w_dblsbr008","g_w_dblsbr009","g_w_dblsbr007","g_w_dblsbr011"}};
    return c>=0&&c<colour_count&&unsigned(f)<3?t[unsigned(f)][c]:"";
}
inline int base_item_of(Family f){return f==Family::single?8:(f==Family::short_blade?10:9);}
struct GrantItem { std::string resref; Family family=Family::single; int hilt=standard, colour=0, mv=-1, base_item=-1; bool converted=false; };
inline bool grant_plan(const Catalog& cat,const Design& d,std::vector<GrantItem>& out){
    out.clear();std::vector<Item> items;if(!resolve(cat,d,items))return false;
    for(const auto& i:items){GrantItem g;g.family=i.family;g.hilt=i.hilt;g.colour=i.colour;g.mv=i.mv;g.base_item=base_item_of(i.family);
        g.converted=i.hilt!=standard;
        if(!g.converted)g.resref=stock_template(i.family,i.colour);
        else if(i.family==Family::short_blade){out.clear();return false;}
        else{char b[17]{};std::snprintf(b,sizeof b,"%s_%03d",i.family==Family::single?"kja_lsb":"kja_dsb",i.mv);g.resref=b;}
        if(g.resref.empty()||g.resref.size()>16){out.clear();return false;}
        out.push_back(g);}
    return !out.empty();
}

// ------------------------------------------------------------------------------------------------ apply once (SABERGUI02)
// Route: RACE01-UI's ChargenChoices hand-off is not in the v004 bridge (it includes CHARGEN05 v003, no RACE01UI native), so
// the smallest safe direct route is used: the design OK'd in chargen is captured in this process and armed by the native Play
// handler wrapper; nothing else arms it.
//  * globals: at the first frame of the new game where the world and the player object exist and the VM is idle and free
//    (the TESTKIT01 gate: no dialogue/cutscene/menu/pause/Classic, stock handlers), any controlled creature (globals are
//    game-wide, so the T3-M4 prologue is fine);
//  * grant (playtest INI only): at the first such frame where the controlled creature is the Exile (not PLAYDROID01's T3-M4).
// Each step is attempted exactly once (success or failure); the KJA_SBR_APPLIED marker in the save makes the globals step
// idempotent across processes too. drop(): a save load (PrepareSaveLoad's rising edge, SaveLoadWatch), a new chargen, a
// chargen cancel. A design that was never armed is never applied.
struct SaveLoadWatch {bool loading=false;bool step(bool now){const bool rise=now&&!loading;loading=now;return rise;}};
struct ApplyFacts { bool world=false, vm_free=false, exile=false; };
enum class ApplyAction : uint8_t { none, globals, grant };
inline const char* name(ApplyAction a){return a==ApplyAction::globals?"globals":(a==ApplyAction::grant?"grant":"none");}
class ApplyOnce {
public:
    enum class State : uint8_t { idle, armed, globals_done, done };
private:
    State s_=State::idle;Design d_{};uint32_t epoch_=0;bool globals_=true,grant_=false;
    void advance(){if(s_==State::globals_done&&!grant_)s_=State::done;}
public:
    bool arm(const Design& d,uint32_t epoch,bool globals,bool grant){
        if(!d.valid||(!globals&&!grant))return false;d_=d;epoch_=epoch;globals_=globals;grant_=grant;
        s_=globals?State::armed:State::globals_done;return true;}
    bool drop(){const bool was=pending();s_=State::idle;d_=Design{};return was;}
    bool pending() const {return s_==State::armed||s_==State::globals_done;}
    State state() const {return s_;}
    const Design& design() const {return d_;}
    uint32_t epoch() const {return epoch_;}
    bool grant_enabled() const {return grant_;}
    ApplyAction next(const ApplyFacts& f) const {
        if(!f.world||!f.vm_free)return ApplyAction::none;
        if(s_==State::armed)return ApplyAction::globals;
        if(s_==State::globals_done&&grant_&&f.exile)return ApplyAction::grant;
        return ApplyAction::none;
    }
    void globals_finished(){if(s_==State::armed){s_=State::globals_done;advance();}}
    void grant_finished(){if(s_==State::globals_done)s_=State::done;}
};

// ------------------------------------------------------------------------------------------------ preview ownership
// The scene array owns its models (AddModel_2 appends, RemoveModelAt(i,1) deletes) [C 0x00418360 / 0x00418430]. Slot 0 is
// the room (upgitem_light); our sabers occupy slots 1..n. Every change removes our slots from the top down before adding,
// so no model of ours survives a change, Cancel, OK, exit or the panel destructor. Ops: int count(); bool remove(int slot);
// bool add(const std::string& model) (true = a model was appended); void pose(int slot,float yaw,int hand,int hands).
template<class Ops> class Preview {
    Ops& ops_;int owned_=0;
public:
    explicit Preview(Ops& o):ops_(o){}
    int owned() const {return owned_;}
    bool clear() {   // top-down so slot indices stay valid
        bool ok=true;while(owned_>0){const int slot=owned_;if(ops_.count()<=slot||!ops_.remove(slot)){ok=false;owned_=0;break;}--owned_;}
        return ok;
    }
    bool show(const std::string* models,int n,float yaw) {
        if(!clear())return false;if(ops_.count()<1)return false;   // the room must be slot 0
        for(int i=0;i<n;++i){if(models[i].empty()||!ops_.add(models[i]))break;++owned_;}
        for(int i=0;i<owned_;++i)ops_.pose(i+1,yaw,i,owned_);
        return owned_==n;
    }
    void turn(float yaw){for(int i=0;i<owned_;++i)ops_.pose(i+1,yaw,i,owned_);}
};

// ------------------------------------------------------------------------------------------------ step gate (CUSTPNL)
// Native stages: 0 Portrait, 1 Abilities, 2 Skills, 3 Feats, 4 Name, 5 Play [C CSWGuiCustomPanel +0x2120].
// Our step is the current step while stage == 4 and the design is not OK'd; Name/Play are held disabled then (gate on).
struct StepGate {
    enum class Look : uint8_t { future, current, past };
    static Look look(int stage,bool done){return done?Look::past:(stage>=4?Look::current:Look::future);}
    static bool hold_name_play(int stage,bool done,bool gate){return gate&&stage>=4&&!done;}
    static bool can_open(int stage){return stage>=4;}
};

// ------------------------------------------------------------------------------------------------ live geometry (v002)
// Rects are {x,y,w,h} exactly as the engine stores them (control +4), i.e. AFTER BindControl's resolution scaling
// (x,w * sx and y,h * sy, two independent ratios [C 0x0040F6E9..0x0040F789]). Every clone rect is derived from live native
// rects, never from 800x600 constants, so a scaled GUI keeps the native proportions (review v001 #2).
using Rect4=std::array<int,4>;
struct StepRects {Rect4 feats{},button{},number{},circle{};};
// custpnl_p [C]: Feats (BTN_STEPNAME4 442,452 268x28) spans the half-row pair Name (BTN_STEPNAME5 442,484 116) | Play
// (BTN_STEPNAME6 594,484 116) one row below; LBL_NUM6 (560,483 32x28) and LBL_6 (561,483 30x30) sit between them. Our step
// takes Play's column on the Feats row, Feats keeps Name's column, number/circle are LBL_NUM6/LBL_6 moved by (Feats.y-Play.y).
// False = the arrangement differs (a GUI mod already split Feats, or moved the pair): the step stays hidden.
inline bool step_rects(const Rect4& feats,const Rect4& name,const Rect4& play,const Rect4& num6,const Rect4& lbl6,StepRects& out){
    const Rect4* all[5]={&feats,&name,&play,&num6,&lbl6};
    for(const Rect4* r:all)if((*r)[2]<=0||(*r)[3]<=0)return false;
    if(name[1]!=play[1]||feats[1]>=play[1]||name[0]+name[2]>play[0])return false;
    const int tol=feats[2]/50+2;
    if(feats[0]>name[0]+tol||feats[0]+feats[2]<play[0]+play[2]-tol)return false;   // Feats no longer spans Name..Play
    const int dy=feats[1]-play[1];
    out.feats={name[0],feats[1],name[2],feats[3]};out.button={play[0],feats[1],play[2],feats[3]};
    out.number={num6[0],num6[1]+dy,num6[2],num6[3]};out.circle={lbl6[0],lbl6[1]+dy,lbl6[2],lbl6[3]};
    return true;
}
// upgrade_p [C]: BTN_ASSEMBLE and BTN_OK share 312,514 304x26. Customize takes the right 150/304 of Assemble; Assemble and OK
// keep the left 150/304 (rounded; the 4/304 gap is the native Back|Assemble spacing). False = Assemble is already narrow
// (aspect < 8:1; native 11.7:1, about 9..21:1 under any plausible sx/sy).
inline int scale_150_304(int w){return (w*150+152)/304;}
struct SplitRects {Rect4 customize{},assemble{},ok{};};
inline bool customize_split(const Rect4& as,const Rect4& ok,SplitRects& out){
    if(as[2]<=0||as[3]<=0||ok[2]<=0||ok[3]<=0||as[2]<8*as[3])return false;
    const int half=scale_150_304(as[2]);
    out.customize={as[0]+as[2]-half,as[1],half,as[3]};out.assemble={as[0],as[1],half,as[3]};
    out.ok={ok[0],ok[1],scale_150_304(ok[2]),ok[3]};
    return true;
}
// SABERGUI02: BindControl scales x by W/800 and y by H/600 independently [C 0x0040F6E9..0x0040F789; g_GuiLayoutScalingMode
// 0xA1B9F0 is only written inside CSWGuiMainInterface's ctor, so chargen/workbench panels stretch]. At 1920x1040 a 38x38 icon
// becomes 91x66; square_fit keeps an icon square (side = min(w,h)), centred in its scaled cell. Square input = unchanged.
inline Rect4 square_fit(const Rect4& r){
    if(r[2]<=0||r[3]<=0)return r;const int s=r[2]<r[3]?r[2]:r[3];
    return {r[0]+(r[2]-s)/2,r[1]+(r[3]-s)/2,s,s};
}

// ------------------------------------------------------------------------------------------------ preview tilt (v002)
// SGROLL03 correction: Q4 is the bridge's own {x,y,z,w} maths ONLY. The engine's memory order is {w,x,y,z} (Gob::Gob
// 0x00458B70 stores 1.0f at +0xB0; SetQuaternionFromAxisAngle 0x005195A0; BuildTransformMatrixFromQuaternion 0x00518390);
// the AddRoom {0,0,0,1} that v002 read as "x,y,z,w identity" is a 180 deg turn about Z in that order. Convert with
// to_engine()/from_engine() (saber_gui_roll_SGROLL03_v001.h) at every engine boundary.
// quat_mul(a,b) = Hamilton a*b: rotates by b first, then by a. The preview composes tilt*yaw so the turntable yaw stays the
// saber's own spin axis and the tilt (INI pitch/roll, default 0 = the v001 pose, no multiply) lays the spinning saber over.
// Whether the engine's handedness makes this a body-frame spin is [I] (first playtest frame).
struct Q4 {float x,y,z,w;};
inline Q4 quat_mul(const Q4& a,const Q4& b){
    return {a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y, a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
            a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w, a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z};
}

} // namespace kja_sabergui
