#pragma once
// SGROLL03 v001 (Claude 2026-10-07, round 19; director v013: "it should stay horizontal and roll, like the lightsaber is
// spiraling. Not moving like a turntable moving the blade around in a circular wide arc"): the roll preview hands the engine
// its orientation in the engine's own {w,x,y,z} order (v010..v013 wrote {x,y,z,w}, which the engine read as a 180 deg flip
// that swept the saber round the line of sight), lays each saber horizontal (pommel left) and centred in the view, spins it
// only about its own hilt axis (clockwise seen from the pommel, INI saber01_gui_roll_deg_s), orbits the group with the drag
// (yaw about screen-up, pitch about screen-right), stacks the dual pair along screen-up and frames the whole saber.
// Maths: saber_gui_roll_SGROLL03_v001.h (offline suite tests_saber_gui_SGROLL03_v001.cpp). The dormant turntable path
// (roll=0) now converts the engine's YPR quaternions before multiplying them.
// SABERGUI02 native layer v002 (review fixes, Claude 2026-10-07; file name kept, v001 is integrated in k2/v004):
//  * the drag reads the engine's left-button latch g_LeftMouseButtonDown 0x00A7FCC0 (v001's manager +0x1C bit 0 is set only by
//    a double-click, so the drag never started) and tests the cursor in PANEL space (HitCheckMouse's own transform);
//  * a type/hilt reset during a drag ends it (the idle spin no longer stays frozen);
//  * the playtest grant never runs in 001EBO (T3-M4 prologue), even when PLAYDROID01 is off or has not classified T3 yet;
//  * six more exact-EXE predicates pin the latch writers, the render-size reads and the panel/manager offsets used.
// SABERGUI02 native layer v001 (Claude, 2026-10-07; card SABERGUI02 = PROGRAM.md round 17 item 15, on SABERGUI01 v002).
// SABERGUI02 adds, on the same six sites and the same panel class:
//  * the live 3D preview turns under the mouse: a left-button drag that starts inside 3D_SABER rotates the saber (yaw from
//    horizontal motion, pitch from vertical motion), read from the GUI manager's own cursor and button state every Draw; the
//    JKA-style idle spin resumes 2 s after release. No caption, no illustration: the scene is the live native view;
//  * icons stay square under the non-uniform resolution scaling (square_fit after BindControl);
//  * layouts v2 (kjasbr_cg_p / kjasbr_wb_p): description = bordered frame + inset text label (LBL_DESC_FRAME + LBL_DESC);
//  * it functions: the design OK'd in chargen is armed by the Play wrapper and applied ONCE in the new game: KJA_SBR_* save
//    globals (+ 003EBO_PC_Hilt/Lightsaber) through the stock SetGlobalNumber/SetGlobalString handlers with readback and the
//    KJA_SBR_APPLIED marker (0 -> 1 -> 2), then (playtest INI) the designed item(s) through TESTKIT01's CreateItemOnObject
//    route into the Exile's inventory. A save load before that drops it (PrepareSaveLoad); it never runs twice.
// SABERGUI01 native layer v001 (Claude, 2026-10-07; card SABERGUI01, route research/c010_content_v001/sabergui01/ROUTE_v001.md).
// The full lightsaber customization screen for the playtest:
//  * screen A: chargen step "5 Lightsaber" in K2's own step list (CUSTPNL_p). A cloned step button opens a DLL-owned
//    CSWGuiPanel (the "bridge panel") built exactly like the native chargen sub-panels (operator new, CSWGuiPanel ctor,
//    StartLoadFromLayout / BindControl / StopLoadFromLayout, RegisterHandler, AddPanel(p,3,1)) from the generated
//    player-local layout kjasbr_cg_p.gui, and closed exactly like CSWGuiFeatsCharGen (PopModalPanel, owner SetVisible,
//    flags 0x200 -> GuiUpdate deletes it through vtable slot 0).
//  * workbench Customize: one cloned BTN_CUSTOMIZE on CSWGuiUpgrade (lightsaber mode only) opens the same panel class with
//    kjasbr_wb_p.gui over the workbench; OK writes exactly one byte (the held item's ModelVariation, +0x2A4) and refreshes the
//    native preview; native Assemble commits, native Back restores the rollback copy.
// Every pixel is a native control loaded from a layout resource; no file/table/TLK/save is written by this code. Default OFF:
// nothing is installed unless [kja] saber01_gui=1. All six sites install together or not at all (exact bytes), every callee
// is entry-byte predicated, every native touch is SEH-guarded and fails open (the step/button just stays hidden).
// Model: saber_gui_core_SABERGUI01_v001.h (offline suite tests_saber_gui_SABERGUI01_v001.cpp).
// v002 (review v001 fixes): save-load flag sampled every frame (drops an armed design on a load); clone rects derived from live
// (resolution-scaled) native rects; type keys only while a type arrow has focus; Customize SetEnabled only on change; a fault
// also removes the step clones and restores Feats / 5 / 6; workbench OK with no owner closes cleanly; preview turns the native
// way (-50 deg/s default) and takes an optional INI tilt.
#ifndef KJA_SABER01_NATIVE
#define KJA_SABER01_NATIVE
#endif
#include "saber_rebuild_provider_SBR2_v001.h"
#include "saber_custom_SABER01_v008.h" // identical native TableApi; single shared lifecycle consumer version
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <memory>
#include "saber_gui_core_SABERGUI02_v001.h"
#include "saber_rebuild_route_SBR2_v001.h"
#include "saber_gui_roll_SGROLL03_v001.h"   // SGROLL03: EngineQuat {w,x,y,z} + the horizontal-roll preview pose
#include "testkit_native_TESTKIT01_v001.h"   // TESTKIT01's VM stack helpers (open/push/run/restore/create/item readback)
#ifndef KJA_SABERGUI_ADDRESS
#define KJA_SABERGUI_ADDRESS(x) (x)
#endif

namespace kja_sabergui_native {
using namespace kja_sabergui;
constexpr uintptr_t va(uintptr_t n){return KJA_SABERGUI_ADDRESS(n);}
template<class T> inline T& at(uintptr_t p,unsigned o=0){return *reinterpret_cast<T*>(p+o);}

// ------------------------------------------------------------------------------------------------ retail facts [C]
// Exact EXE 306f3cf9...ae51. Every address below is pinned in research/c010_content_v001/sabergui01/stage/re/ (capstone over
// the file on disk + engine analysis); the ret N of each callee is in cards/SABERGUI01_abi_v001.json.
namespace addr {
constexpr uintptr_t operator_new=0x919723,operator_delete=0x9196fd;                 // cdecl(size) / cdecl(ptr)
constexpr uintptr_t panel_ctor=0x40e5a0,panel_dtor=0x40e860,panel_vt=0x98739c;      // ctor ret 4 (manager); dtor ret
constexpr uintptr_t start_load=0x40ee40,bind_control=0x40f620,stop_load=0x40f5a0;   // ret 0xC / ret 0x10 / ret
constexpr uintptr_t add_control=0x40fd80,panel_set_visible=0x40fe60,set_active=0x40ec00; // ret 4 / ret 4 / ret 8
constexpr uintptr_t register_handler=0x418af0,add_panel=0x410530,pop_modal=0x4109c0;  // ret 0xC / ret 0xC / ret
constexpr uintptr_t base_draw=0x40ec90,base_input=0x40eaa0;                          // ret 4 (float) / ret 8
constexpr uintptr_t set_text=0x416e30,set_color=0x417010,set_fill_image=0x414840;    // ret 4 / ret 4 / ret 8
constexpr uintptr_t button_ctor=0x41a510,label_ctor=0x419740,hilight_ctor=0x758960,control_ctor=0x418990; // ret (none)
constexpr uintptr_t button_vt=0x987a1c,label_vt=0x9878bc,hilight_vt=0x987e2c,view_vt=0x9a3d34;
constexpr uintptr_t button_set_enabled=0x41a210,label_set_enabled=0x419a10,hilight_set_active=0x419be0; // ret 4
constexpr uintptr_t play_sound=0x4122a0,scene_camera=0x417f40;                       // ret 4 / ret (this = view+0x60)
constexpr uintptr_t add_model=0x418360,remove_model=0x418430,get_model=0x4184b0;     // ret 8 / ret 8 / ret 4
constexpr uintptr_t add_room=0x470290,quat=0x515620;                                 // Scene vt+0x70 ret 0xC; cdecl
constexpr uintptr_t gob_play=0x4e3270,gob_set_position=0x461490,gob_set_orientation=0x4614e0; // ret 0x10 / 0x10 / 0x14
constexpr uintptr_t gob_behavior=0x461530,gob_find_part=0x4587f0;                    // ret 4 / ret 4
constexpr uintptr_t cam_attach=0x4819e0,cam_fov=0x47f190;                            // ret 0xC / ret 4
constexpr uintptr_t init_resref=0x710840,exists=0x711ed0,resman=0xa1b490,previews=0x9f42b4;
constexpr uintptr_t get_base_item=0x6d6e30;                                          // thiscall(item) ret
// CSWGuiCustomPanel (CUSTPNL_p)
constexpr uintptr_t custpnl_vt=0x9aa9a4,set_stage=0x9145e0,on_finish=0x914d60;      // SetStage ret 4, OnFinishButton ret 4
// CSWGuiUpgrade (upgrade_p)
constexpr uintptr_t upgrade_vt=0x9a88a4,upgrade_draw=0x8cce70,update_preview=0x8cd2c0; // Draw ret 4, UpdateItemPreview ret
// colour globals written by CSWGuiCustomPanel::SetStage (runtime-initialised .data, read at use)
constexpr uintptr_t col_light_olive=0xa7fdac,col_teal=0xa7fe24,col_dark_teal=0xa7fde8,col_muted_olive=0xa7fd4c;
// the six SABERGUI01 sites
constexpr uintptr_t sg1=0x9142db,sg2=0x9145c0,sg3=0x9aa9d8,sg4=0x8ca916,sg5=0x8cb21c,sg6=0x9a88d8;
// SGQUICK: CSWGuiQuickPanel (QUICKPNL_p). vt 0x009AAA24 (slot 0 = scalar deleting dtor 0x009157A0, ctor store 0x0091540E);
// OnFinishButton 0x00915E50 thiscall(control) ret 4 (stage +0x1298 >= 2 and control +0x50, then 0x00916500); SetStage 0x009159E0.
// Sites: sq1 0x00915880 E8 DB 8F AF FF (~CSWGuiQuickPanel -> base dtor 0x0040E860); sq2 0x009AAA58 = vt+0x34 Draw (0x0040EC90).
constexpr uintptr_t quickpnl_vt=0x9aaa24,quick_dtor_slot0=0x9157a0,quick_on_finish=0x915e50,sq1=0x915880,sq2=0x9aaa58;
// SABERGUI02 v002 drag input: the left-button latch and the render size HitCheckMouse uses (int globals, read only)
constexpr uintptr_t lmb_down=0xa7fcc0,render_w=0x9f42a4,render_h=0x9f42a8;
}
namespace panel {constexpr unsigned manager=0x1c,active=0x20,controls=0x24,   // active: SetActiveControl writes +0x20 [C 0x0040EC3E]
control_count=0x28,flags=0x48,creature=0x68,owner=0x6c,magic=0x70,size=0x78;}
namespace custpnl {constexpr unsigned stage=0x2120,hil=0x70,hil_size=0x1c0,num=0xaf0,num_size=0x148,btn=0x12a0,btn_size=0x1d0;}
namespace quickpnl {constexpr unsigned stage=0x1298,btn=0x988,btn_size=0x1d0,text_strref=0x8;}   // 3 steps: 0 Portrait, 1 Name, 2 Play
namespace upgrade {constexpr unsigned mode=0x3d2c,item=0x3d34,assemble=0x3690,ok=0x3860;}
namespace ctl {constexpr unsigned flags=0x48,enabled=0x50,id=0x54,parent=0x38,
    label_border=0x60,label_fill=0x74,label_border_colour=0x88,label_text=0xf0,
    button_border_colour=0x98,button_text=0x178,button_flag40=0x1b0,label_flag40=0x128,
    text_colour=0x1c,view_size=0x94,label_size=0x148,hilight_size=0x1c0,button_size=0x1d0;}
constexpr uint32_t magic=0x4b4a5342; // 'KJSB'

struct Predicate {uintptr_t address;const char* bytes;const char* name;};
inline const Predicate (&predicates())[67] {
    static const Predicate p[67]={
    {0x919723,"\x8b\xff\x55\x8b\xec\x83\xec\x0c","operator_new"},{0x9196fd,"\x8b\xff\x55\x8b\xec\x5d\xe9\xad","operator_delete"},
    {0x40e5a0,"\x55\x8b\xec\x6a\xff\x68\xae\x82","panel_ctor"},{0x40e860,"\x55\x8b\xec\x6a\xff\x68\xe3\x82","panel_dtor"},
    {0x40ee40,"\x55\x8b\xec\x6a\xff\x68\x13\x83","start_load"},{0x40f620,"\x55\x8b\xec\x81\xec\xac\x00\x00","bind_control"},
    {0x40f5a0,"\x55\x8b\xec\x83\xec\x10\x89\x4d","stop_load"},{0x40fd80,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","add_control"},
    {0x40fe60,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","panel_set_visible"},{0x418af0,"\x55\x8b\xec\x83\xec\x1c\x89\x4d","register_handler"},
    {0x410530,"\x55\x8b\xec\x83\xec\x08\x89\x4d","add_panel"},{0x4109c0,"\x55\x8b\xec\x83\xec\x24\x89\x4d","pop_modal"},
    {0x40ec90,"\x55\x8b\xec\x83\xec\x3c\x89\x4d","base_draw"},{0x40eaa0,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","base_input"},
    {0x40ec00,"\x55\x8b\xec\x83\xec\x08\x89\x4d","set_active"},{0x416e30,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","set_text"},
    {0x417010,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","set_color"},{0x414840,"\x55\x8b\xec\x83\xec\x38\xa1\x20","set_fill_image"},
    {0x41a510,"\x55\x8b\xec\x6a\xff\x68\x41\x8b","button_ctor"},{0x419740,"\x55\x8b\xec\x6a\xff\x68\x53\x8a","label_ctor"},
    {0x758960,"\x55\x8b\xec\x6a\xff\x68\xb8\x9f","hilight_ctor"},{0x41a210,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","button_set_enabled"},
    {0x4122a0,"\x55\x8b\xec\x51\x89\x4d\xfc\x0f","play_sound"},{0x418990,"\x55\x8b\xec\x6a\xff\x68\x6e\x89","control_ctor"},
    {0x417f40,"\x55\x8b\xec\x6a\xff\x68\xb3\x88","scene_camera"},{0x418360,"\x55\x8b\xec\x83\xec\x08\x89\x4d","add_model"},
    {0x418430,"\x55\x8b\xec\x83\xec\x18\x89\x4d","remove_model"},{0x4184b0,"\x55\x8b\xec\x83\xec\x08\x89\x4d","get_model"},
    {0x470290,"\x55\x8b\xec\x6a\xff\x68\x6a\xa8","add_room"},{0x515620,"\x55\x8b\xec\x83\xec\x6c\xd9\x45","quat"},
    {0x4e3270,"\x55\x8b\xec\x6a\xff\x68\xce\xc9","play_animation"},{0x461490,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","set_position"},
    {0x4614e0,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","set_orientation"},{0x461530,"\x55\x8b\xec\x51\x89\x4d\xfc\x83","behavior"},
    {0x4587f0,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","find_part"},{0x4819e0,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","cam_attach"},
    {0x47f190,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","cam_fov"},{0x710840,"\x55\x8b\xec\x83\xec\x14\x89\x4d","init_resref"},
    {0x711ed0,"\x55\x8b\xec\x83\xec\x10\x89\x4d","exists"},{0x9145e0,"\x55\x8b\xec\x83\xec\x18\x89\x4d","set_stage"},
    {0x914d60,"\x55\x8b\xec\x83\xec\x08\x89\x4d","on_finish"},{0x8cd2c0,"\x55\x8b\xec\x6a\xff\x68\x66\xb6","update_preview"},
    {0x8cce70,"\x55\x8b\xec\x83\xec\x64\x89\x4d","upgrade_draw"},{0x6d6e30,"\x55\x8b\xec\x83\xec\x0c\x89\x4d","get_base_item"},
    {0x419a10,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","label_set_enabled"},{0x419be0,"\x55\x8b\xec\x83\xec\x0c\x89\x4d","hilight_set_active"},
    {0x98739c,"\xf0\xfd\x87\x00\x80\xe9\x40\x00","panel_vtable"},
    // SABERGUI02: the apply route (TESTKIT01's VM stack helpers + CreateItemOnObject, the four global handlers, pops, dtor)
    {0x6fd9c0,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","vm_push_int"},{0x6fda90,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","vm_push_string"},
    {0x6fdb10,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","vm_push_object"},{0x6fdaf0,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","vm_pop_object"},
    {0x6fd9a0,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","vm_pop_int"},{0x6fda70,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","vm_pop_string"},
    {0x6ff450,"\x55\x8b\xec\x83\xec\x20\x89\x4d","vm_set_stack_pointer"},{0x733780,"\x55\x8b\xec\x83\xec\x08\x89\x4d","exo_dtor"},
    {0x51c0e0,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b","item_by_id"},{0x66f480,"\x55\x8b\xec\x6a\xff\x68\xeb\x9d","create_item_on_object"},
    {0x67db70,"\x55\x8b\xec\x6a\xff\x68\x28\xab","get_global_number"},{0x691750,"\x55\x8b\xec\x6a\xff\x68\x28\xab","set_global_number"},
    {0x67dcb0,"\x55\x8b\xec\x6a\xff\x68\x60\xab","get_global_string"},{0x691890,"\x55\x8b\xec\x6a\xff\x68\x60\xab","set_global_string"},
    // SABERGUI02 v002 drag input: latch writers (mov [0xA7FCC0],1 / 0), HitCheckMouse's render-size reads and flags bit 0,
    // GetAdjustedExtent's flags bit 3 and its manager (+0x1C) +0x6C read
    {0x7b3569,"\xc7\x05\xc0\xfc\xa7\x00\x01\x00","lmb_latch_set"},{0x7b3689,"\xc7\x05\xc0\xfc\xa7\x00\x00\x00","lmb_latch_clear"},
    {0x40eb11,"\xa1\xa4\x42\x9f\x00\x2d\x80\x02","hitcheck_render_w"},{0x40eb28,"\xa1\xa8\x42\x9f\x00\x2d\xe0\x01","hitcheck_render_h"},
    {0x40eb09,"\x8b\x48\x48\x83\xe1\x01\x75\x30","hitcheck_flags"},{0x41006a,"\x8b\x42\x1c\x0f\xbf\x40\x6c\x2d","adjusted_extent_mgr"}};
    return p;
}

// ------------------------------------------------------------------------------------------------ configuration and state
struct Config {
    bool chargen=true, workbench=true, gate_name=true;
    float turn_deg_s=-50.f, dual_offset_m=0.045f;   // negative = the native workbench direction (CSWGuiUpgrade::Draw -70*dt [C])
    float pitch_deg=0.f, roll_deg=0.f;               // optional preview tilt (0/0 = upright, as v001)
    char layout_cg[17]="kjasbr_cg_p", layout_wb[17]="kjasbr_wb_p";
    // SABERGUI02: drag (degrees per full view width / height; negative flips the direction; 0 disables that axis), pitch limit,
    // and what the armed chargen design does in the new game (globals: KJA_SBR_* save globals; grant: playtest items).
    float drag_yaw_deg=360.f, drag_pitch_deg=120.f, max_pitch_deg=60.f;
    bool apply_globals=true, apply_grant=false, square_icons=true;
    // SGROLL: roll each hilt about its own long axis (model axis 0 x, 1 y, 2 z; 2 = the measured hilt axis); display_yaw_deg =
    // the starting orbit yaw. SGROLL03: orbit_flip = view case B (the camera basis turned 180 deg about Z; flips the rest pose
    // and the orbit axes together), roll_deg_s = spin rate (+ = clockwise seen from the pommel, 0 = still), screen_roll_deg =
    // extra rest turn about the line of sight (0 = horizontal), view_dist_m = camera-to-saber distance (0 = fit the whole saber
    // to the view width with fit_margin).
    bool roll=true; int roll_axis=2; float display_yaw_deg=0.f; bool orbit_flip=false;
    float roll_deg_s=50.f, screen_roll_deg=0.f, view_dist_m=0.f, fit_margin=1.08f;
};
inline Config cfg;
inline DWORD thread=0;
inline bool installed=false,faulted=false;
inline void(*report)(const char*)=nullptr;
// Route case B hand-off sink (SABER01b Consumer::deliver once integrated); nullptr = not persisted (logged).
inline bool(*persist)(const Design&)=nullptr;
inline bool(*save_loaded)()=nullptr;
inline void note(const char* t){if(report)report(t);}
inline void notef(const char* f,...){char b[512];va_list ap;va_start(ap,f);vsnprintf(b,sizeof b,f,ap);va_end(ap);note(b);}
inline bool on_thread(){return installed&&!faulted&&thread&&GetCurrentThreadId()==thread;}
inline void fault(const char* where){faulted=true;notef("SABERGUI01 %s fault; feature disabled, native behaviour continues",where);}

struct Exo {char* text=nullptr;uint32_t n=0;};
struct Vec {float x,y,z;};
// SGROLL03: every quaternion that crosses the engine boundary is in Gob+0xB0 memory order {w,x,y,z} (Gob::Gob 0x00458B70,
// SetQuaternionFromAxisAngle 0x005195A0, CSWGuiUpgrade::Draw 0x008CCE70, BuildTransformMatrixFromQuaternion 0x00518390 [C]).
// The bridge's own maths is Q4 {x,y,z,w}; convert only with to_engine()/from_engine().
using Quat=EngineQuat;
struct ResRef {char b[16];};

// ------------------------------------------------------------------------------------------------ POD native helpers (SEH-safe)
using ThisV=void(__thiscall*)(uintptr_t);
inline uintptr_t game_new(size_t n){return reinterpret_cast<uintptr_t(__cdecl*)(size_t)>(va(addr::operator_new))(n);}
inline void game_delete(uintptr_t p){reinterpret_cast<void(__cdecl*)(uintptr_t)>(va(addr::operator_delete))(p);}
inline uintptr_t vslot(uintptr_t obj,unsigned off){return at<uintptr_t>(at<uintptr_t>(obj),off);}
inline void destroy(uintptr_t c){reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(vslot(c,0))(c,1);}
inline void make_resref(ResRef& r,const char* name){std::memset(r.b,0,16);
    reinterpret_cast<void(__thiscall*)(void*,const char*)>(va(addr::init_resref))(r.b,name);}
inline bool resource_exists(const char* name,uint16_t type){
    char ref[16]{};const size_t n=strnlen(name,17);if(!n||n>16)return false;
    for(size_t i=0;i<n;++i){char ch=name[i];ref[i]=(ch>='A'&&ch<='Z')?char(ch+32):ch;}
    const auto rm=at<uintptr_t>(va(addr::resman));if(!rm)return false;
    return reinterpret_cast<int(__thiscall*)(uintptr_t,const void*,uint32_t,int*)>(va(addr::exists))(rm,ref,type,nullptr)!=0;
}
inline void set_text(uintptr_t params,const char* text){Exo e{const_cast<char*>(text),uint32_t(strlen(text)+1)};
    reinterpret_cast<void(__thiscall*)(uintptr_t,const Exo*)>(va(addr::set_text))(params,&e);}
inline void set_colour(uintptr_t params,const float* rgb){reinterpret_cast<void(__thiscall*)(uintptr_t,const float*)>(va(addr::set_color))(params,rgb);}
inline void set_fill(uintptr_t border_params,const char* name){ResRef r;make_resref(r,name);
    reinterpret_cast<void(__thiscall*)(uintptr_t,const ResRef*,int)>(va(addr::set_fill_image))(border_params,&r,0);}
inline void set_visible(uintptr_t c,bool on){uint32_t& f=at<uint32_t>(c,ctl::flags);f=on?(f|2u):(f&~2u);}
inline bool visible(uintptr_t c){return (at<uint32_t>(c,ctl::flags)&2u)!=0;}
inline void set_enabled(uintptr_t c,bool on){const auto fn=vslot(c,0x88);
    if(fn==va(addr::button_set_enabled)||fn==va(addr::label_set_enabled))reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(fn)(c,on?1:0);}
inline void place(uintptr_t c,const Rect4& r){reinterpret_cast<void(__thiscall*)(uintptr_t,const int*)>(vslot(c,4))(c,r.data());}
inline Rect4 rect_of(uintptr_t c){Rect4 r;std::memcpy(r.data(),reinterpret_cast<const void*>(c+4),16);return r;}
inline void play_click(uintptr_t panel_ptr){const auto m=at<uintptr_t>(panel_ptr,panel::manager);
    if(m)reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(va(addr::play_sound))(m,1);}
inline bool member(uintptr_t p,uintptr_t c){if(!c||at<uintptr_t>(c,ctl::parent)!=p)return false;
    const int id=at<int>(c,ctl::id),n=at<int>(p,panel::control_count);const auto list=at<uintptr_t>(p,panel::controls);
    return id>=0&&id<n&&n<=256&&list&&at<uintptr_t>(list,unsigned(id)*4)==c;}
inline void register_click(uintptr_t c,uintptr_t owner,uintptr_t fn){
    for(int ev:{0x27,0x2d})reinterpret_cast<void(__thiscall*)(uintptr_t,int,uintptr_t,uintptr_t)>(va(addr::register_handler))(c,ev,owner,fn);}
inline uintptr_t make_control(int kind){   // 0 label, 1 button, 2 label hilight, 3 3D scene view
    static const size_t size[4]={ctl::label_size,ctl::button_size,ctl::hilight_size,ctl::view_size};
    const auto c=game_new(size[kind]);if(!c)RaiseException(0xe0534701,0,0,nullptr);std::memset(reinterpret_cast<void*>(c),0,size[kind]);
    if(kind==0)reinterpret_cast<ThisV>(va(addr::label_ctor))(c);
    else if(kind==1)reinterpret_cast<ThisV>(va(addr::button_ctor))(c);
    else if(kind==2)reinterpret_cast<ThisV>(va(addr::hilight_ctor))(c);
    else{reinterpret_cast<ThisV>(va(addr::control_ctor))(c);at<uintptr_t>(c)=va(addr::view_vt);   // CSWGuiUpgrade ctor sequence
         reinterpret_cast<ThisV>(va(addr::scene_camera))(c+0x60);}                                     // 0x008CA035..0x008CA0A3
    return c;
}
inline bool bind(uintptr_t p,uintptr_t c,const char* tag,int take_slot){Exo e{const_cast<char*>(tag),uint32_t(strlen(tag)+1)};
    reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t,const Exo*,int,int)>(va(addr::bind_control))(p,c,&e,take_slot,1);
    return at<uintptr_t>(c,ctl::parent)==p;}

// ------------------------------------------------------------------------------------------------ the 3D scene (Preview Ops)
// scene = view+0x60 (CSWGuiScene), scene+0x14 = Scene, scene+0x18 = Camera; slot 0 = room upgitem_light [C 0x008CAAC7].
struct NativeScene {
    uintptr_t view=0;Family family=Family::single;float dual_offset=0.045f;bool attached=false,tilt_ready=false,tilted=false;
    Quat tilt{1.f,0.f,0.f,0.f};   // engine identity {w=1,0,0,0} (only read when tilted)
    float pitch=0.f;   // SABERGUI02: the dragged pitch, applied last (about the room's pitch axis); 0 = the v002 path exactly
    float spin=0.f;    // SGSCREW: the continuous spin angle about each hilt's own axis (degrees)
    int logged=0;      // SGROLL03: slots whose first pose after a model change has been logged
    uintptr_t scene() const {return view+0x60;}
    static bool gob_ok(uintptr_t g){return g&&vslot(g,0x18)==va(addr::gob_play)&&vslot(g,0x5c)==va(addr::gob_set_position)&&
        vslot(g,0x60)==va(addr::gob_set_orientation)&&vslot(g,0x108)==va(addr::gob_behavior)&&vslot(g,0x10c)==va(addr::gob_find_part);}
    int count() const {return view?at<int>(scene(),0x20):0;}
    uintptr_t model(int slot) const {return reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,int)>(va(addr::get_model))(scene(),slot);}
    bool remove(int slot){reinterpret_cast<void(__thiscall*)(uintptr_t,int,int)>(va(addr::remove_model))(scene(),slot,1);return true;}
    void attach_camera() {   // UpdateItemPreview lightsaber branch, 0x008CD698..0x008CD716
        const auto cam=at<uintptr_t>(view,0x78),room=model(0);if(!cam||!gob_ok(room))return;
        if(vslot(cam,0x74)!=va(addr::cam_attach)||vslot(cam,0x44)!=va(addr::cam_fov))return;
        char hook[16];std::snprintf(hook,sizeof hook,"camerahook%d",hook_of(family));
        if(!reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,const char*)>(vslot(room,0x10c))(room,hook))strcpy_s(hook,"camerahook");
        reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t,const char*,int)>(vslot(cam,0x74))(cam,room,hook,0);
        reinterpret_cast<void(__thiscall*)(uintptr_t,float)>(vslot(cam,0x44))(cam,22.7299995f);  // 0x41B5CED9
        attached=true;logged=0;
    }
    bool add(const std::string& name){
        if(!attached)attach_camera();
        Exo e{const_cast<char*>(name.c_str()),uint32_t(name.size()+1)};
        const auto g=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,const Exo*,int)>(va(addr::add_model))(scene(),&e,-1);
        if(!g)return false;
        if(gob_ok(g))reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,float,int,float)>(vslot(g,0x18))(g,"powered",1.f,0,0.f);
        return true;
    }
    void pose(int slot,float yaw,int hand,int hands){
        const auto g=model(slot);if(!gob_ok(g))return;
        if(reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,int)>(vslot(g,0x108))(g,-1))return;  // attach behaviour owns it
        using QFn=Quat*(__cdecl*)(Quat*,float,float,float);
        if(!tilt_ready){tilt_ready=true;   // once per panel: the INI tilt as an engine quaternion (0/0 = no tilt, v001 path)
            if(cfg.pitch_deg!=0.f||cfg.roll_deg!=0.f){reinterpret_cast<QFn>(va(addr::quat))(&tilt,0.f,cfg.pitch_deg,cfg.roll_deg);tilted=true;}}
        Quat q{},out{};
        if(cfg.roll){   // SGROLL03 (director R19: "stay horizontal and roll, like the lightsaber is spiraling")
            // Each saber lies horizontal and centred in the view and turns only about its own hilt axis (model z through the
            // origin: dummy_blade / lshandle01 resolve to identity at x=y=0); the drag orbits the camera round the group; the
            // dual pair is stacked along screen-up. The pose is computed in Q4 maths (saber_gui_roll_SGROLL03_v001.h) and handed
            // to Gob vt+0x60 in the ENGINE order {w,x,y,z}; the position goes through Gob vt+0x5C for every saber.
            ScrewView v;v.spin_deg=spin;v.yaw_deg=yaw;v.pitch_deg=pitch;v.screen_roll_deg=cfg.screen_roll_deg;v.dist_m=cfg.view_dist_m;
            v.margin=cfg.fit_margin;v.dual_offset=dual_offset;v.roll_axis=cfg.roll_axis;v.case_b=cfg.orbit_flip;
            const Rect4 r=rect_of(view);if(r[2]>0&&r[3]>0)v.aspect=float(r[2])/float(r[3]);   // the camera viewport = the view
            const ScrewPose sp=screw_pose(family,v,hand,hands);
            q=to_engine(sp.q);
            reinterpret_cast<void(__thiscall*)(uintptr_t,Quat*,Quat)>(vslot(g,0x60))(g,&out,q);
            Vec pos{sp.pos.x,sp.pos.y,sp.pos.z},o{};reinterpret_cast<void(__thiscall*)(uintptr_t,Vec*,Vec)>(vslot(g,0x5c))(g,&o,pos);
            if(slot>=1&&slot<=2&&!(logged&(1<<slot))){logged|=1<<slot;   // once per slot per model change (live diagnosis)
                notef("SGROLL03 pose slot=%d hand=%d/%d hook=%d q_wxyz=%.4f,%.4f,%.4f,%.4f pos=%.3f,%.3f,%.3f dist=%.3f aspect=%.3f "
                    "spin=%.0f yaw=%.0f pitch=%.0f",slot,hand,hands,hook_of(family),double(q.w),double(q.x),double(q.y),double(q.z),
                    double(pos.x),double(pos.y),double(pos.z),double(sp.dist),double(v.aspect),double(spin),double(yaw),double(pitch));}
            return;}
        // turntable (roll=0): QuaternionFromYawPitchRollDegrees writes ENGINE order; convert before any Q4 product (SGROLL03)
        reinterpret_cast<QFn>(va(addr::quat))(&q,yaw,0.f,0.f);
        if(tilted)q=to_engine(quat_mul(from_engine(tilt),from_engine(q)));
        if(pitch!=0.f){Quat p{};reinterpret_cast<QFn>(va(addr::quat))(&p,0.f,pitch,0.f);   // drag pitch * (tilt * yaw)
            q=to_engine(quat_mul(from_engine(p),from_engine(q)));}
        reinterpret_cast<void(__thiscall*)(uintptr_t,Quat*,Quat)>(vslot(g,0x60))(g,&out,q);
        if(hands==2){Vec pos{0.f,0.f,hand?-dual_offset:dual_offset},o{};
            reinterpret_cast<void(__thiscall*)(uintptr_t,Vec*,Vec)>(vslot(g,0x5c))(g,&o,pos);}
    }
};

// ------------------------------------------------------------------------------------------------ the bridge panel
enum class Mode : uint8_t { chargen, workbench };
enum Kind : uint8_t { L=0, B=1, H=2, V=3 };
struct TagDef {const char* tag;Kind kind;};
inline const TagDef cg_tags[]={{"MAIN_TITLE_LBL",L},{"SUB_TITLE_LBL",L},{"LBL_BAR1",L},{"LBL_BAR2",L},{"LBL_TYPE",L},
    {"BTN_TYPE_L",B},{"BTN_TYPE_R",B},{"BTN_HAND_MAIN",B},{"BTN_HAND_OFF",B},{"LBL_HILTFRAME",L},
    {"BTN_HILT0",B},{"BTN_HILT1",B},{"BTN_HILT2",B},{"BTN_HILT3",B},{"BTN_HILT4",B},{"BTN_HILT5",B},{"BTN_HILT6",B},
    {"LBL_HILTICON0",L},{"LBL_HILTICON1",L},{"LBL_HILTICON2",L},{"LBL_HILTICON3",L},{"LBL_HILTICON4",L},{"LBL_HILTICON5",L},{"LBL_HILTICON6",L},
    {"LBL_PREVIEW_FRAME",L},{"3D_SABER",V},{"LBL_CRYSTAL_FRAME",L},{"LBL_CRYSTAL",L},{"LBL_CRYSTALNAME",L},
    {"BTN_CRYSTAL0",B},{"BTN_CRYSTAL1",B},{"BTN_CRYSTAL2",B},{"BTN_CRYSTAL3",B},{"BTN_CRYSTAL4",B},
    {"BTN_CRYSTAL5",B},{"BTN_CRYSTAL6",B},{"BTN_CRYSTAL7",B},{"BTN_CRYSTAL8",B},{"BTN_CRYSTAL9",B},
    {"LBL_HILTNAME",L},{"LBL_DESC_FRAME",L},{"LBL_DESC",L},{"BTN_BACK",B},{"BTN_ACCEPT",B},{"BTN_RECOMMENDED",B}};
inline const TagDef wb_tags[]={{"LBL_TITLE2",L},{"LBL_TITLE",L},{"LBL_TYPE",L},{"LBL_HILTFRAME",L},
    {"BTN_HILT0",B},{"BTN_HILT1",B},{"BTN_HILT2",B},{"BTN_HILT3",B},{"BTN_HILT4",B},{"BTN_HILT5",B},{"BTN_HILT6",B},
    {"LBL_HILTICON0",L},{"LBL_HILTICON1",L},{"LBL_HILTICON2",L},{"LBL_HILTICON3",L},{"LBL_HILTICON4",L},{"LBL_HILTICON5",L},{"LBL_HILTICON6",L},
    {"LBL_PREVIEW_FRAME",L},{"3D_SABER",V},{"LBL_CRYSTAL",L},{"LBL_CRYSTALICON",L},{"LBL_HILTNAME",L},{"LBL_DESC_FRAME",L},
    {"LBL_DESC",L},{"BTN_BACK",B},{"BTN_ACCEPT",B}};
constexpr int cg_count=int(sizeof cg_tags/sizeof cg_tags[0]),wb_count=int(sizeof wb_tags/sizeof wb_tags[0]),max_controls=48;
static_assert(cg_count==45&&wb_count==27,"tag tables must match kjasbr_*_p.gui v2 (make_saber_gui_v002.py receipt)");

struct Colours {float text[3]{},border[3]{};};
struct PanelState {
    uintptr_t panel=0,owner=0,item=0;Mode mode=Mode::chargen;int count=0;
    uintptr_t c[max_controls]{};bool made[max_controls]{};Colours authored[max_controls]{};
    Catalog catalog;StepModel step{catalog};CustomizeModel bench{catalog};
    NativeScene scene;std::unique_ptr<Preview<NativeScene>> preview;Turntable turn;Drag drag;bool drag_logged=false;
    std::string shown[2];int item_mv=-1,item_hook=0;bool dirty=true,closing=false;
    bool story=false;int story_path=0;uint64_t story_generation=0;
    bool campaign=false;   // SABERGUI03 v003: screen A opened from the workbench selection (no chargen creature; OK -> campaign_ok)
    bool rebuild=false;uint64_t rebuild_ticket=0; // SBR2: separate, non-mutating quest-design result
    int find(const char* tag) const {const TagDef* t=mode==Mode::chargen?cg_tags:wb_tags;
        for(int i=0;i<count;++i)if(!std::strcmp(t[i].tag,tag))return i;return -1;}
    uintptr_t get(const char* tag) const {const int i=find(tag);return i<0?0:c[i];}
    bool is_button(int i) const {return (mode==Mode::chargen?cg_tags:wb_tags)[i].kind==B;}
};
inline PanelState* g_panel=nullptr;
inline kja_sbr2_route::Route g_rebuild_route;
inline bool capture_rebuild_design(PanelState& s){
    if(!s.rebuild)return false;
    const auto& request=g_rebuild_route.request();
    if(request.restrict_crystals&&!kja_sbr2_provider::colours_available(request.crystals,s.step.current()))return false;
    return g_rebuild_route.accept(s.rebuild_ticket,s.owner,s.catalog,s.step.current());
}
inline void cancel_rebuild_design(PanelState& s){
    if(s.rebuild)g_rebuild_route.cancel(s.rebuild_ticket,s.owner);
}
// Per CUSTPNL instance: our three clones and the step state. One chargen at a time.
struct StepClones {uintptr_t panel=0,button=0,number=0,circle=0;bool finish_wrapped=false,held=false,released=true,armed=false,gate_off=false;
    bool styled=false,enabled=false,reverted=false;uint8_t look=0;Rect4 saved_feats{};};
inline StepClones g_step{};
inline Design g_design{};inline bool g_design_ok=false;   // last OK'd design of the current chargen
inline ApplyOnce g_apply;inline uint32_t g_epoch=0;       // SABERGUI02: armed at Play, applied once in the new game
// SGFIX01 (B1 v002, Claude 2026-10-08; live kja_bridge.log frame=109557 and frame=30591): the quick chargen's Play armed the
// design (g_quick.armed) and, in the same frame, the chargen teardown destroyed the CUSTOM panel too, whose destructor saw
// g_step.armed=false and dropped it ("design dropped: chargen cancelled"), so no chargen design ever reached a new game. A
// panel destructor may now drop only a pending design that no chargen Play committed: g_play_epoch is the epoch a Play
// (custom or quick) armed; a new chargen resets it. A save load and a new chargen still drop an unapplied design.
inline uint32_t g_play_epoch=0;
inline bool teardown_may_drop(bool pending,uint32_t pending_epoch,uint32_t play_epoch){
    return pending&&(play_epoch==0||pending_epoch!=play_epoch);}
struct BenchClone {uintptr_t panel=0,button=0;Rect4 assemble_rect{},ok_rect{};SplitRects split{};bool narrowed=false,logged_hidden=false;
    int enabled=-1;};   // last SetEnabled value (-1 = not applied since shown): SetEnabled resets the text colour [C 0x0041A232]
inline BenchClone g_bench{};
inline uintptr_t g_vt[29]{};   // [0] = RTTI locator copy, [1..28] = CSWGuiPanel::vftable copy with three slots replaced

// Colours of the authored nodes (restored when a row/crystal/hand is deselected)
inline const float beige[3]={0.8f,0.8f,0.698f};
inline void select_look(PanelState& s,int i,bool selected){
    const auto c=s.c[i];if(!c||!s.is_button(i))return;
    set_colour(c+ctl::button_text,selected?beige:s.authored[i].text);
    std::memcpy(reinterpret_cast<void*>(c+ctl::button_border_colour),selected?beige:s.authored[i].border,12);
}

// ------------------------------------------------------------------------------------------------ view -> controls
inline void label_text(PanelState& s,const char* tag,const std::string& t){const auto c=s.get(tag);if(c)set_text(c+ctl::label_text,t.c_str());}
inline void button_text(PanelState& s,const char* tag,const std::string& t){const auto c=s.get(tag);if(c)set_text(c+ctl::button_text,t.c_str());}
inline void show_models(PanelState& s,const std::string* models,int n,bool reset){
    if(!s.preview||!at<int>(va(addr::previews)))return;
    bool same=true;for(int i=0;i<2;++i)same&=(i<n?models[i]:std::string())==s.shown[i];
    if(same&&!reset)return;
    if(reset&&!cfg.roll){if(s.drag.active())s.turn.release();s.turn.reset();s.drag.cancel();}   // SGSCREW: a hilt change keeps the orbit   // v002: a reset ends a drag (spin resumes)
    s.scene.pitch=s.turn.pitch;
    if(s.mode==Mode::chargen)s.scene.family=family_of(s.step.current().type);
    s.scene.attached=false;   // re-attach the camera to camerahook<39|40|41> on every change, as UpdateItemPreview does
    s.preview->show(models,n,s.turn.yaw);for(int i=0;i<2;++i)s.shown[i]=i<n?models[i]:std::string();
    notef("SABERGUI01 preview models=%s%s%s owned=%d",n>0?models[0].c_str():"-",n>1?",":"",n>1?models[1].c_str():"",s.preview->owned());
}
inline void apply_rows(PanelState& s,const std::array<RowView,row_count>& rows){
    char tag[24];
    for(int i=0;i<row_count;++i){const auto& r=rows[size_t(i)];
        std::snprintf(tag,sizeof tag,"BTN_HILT%d",i);const int bi=s.find(tag);
        std::snprintf(tag,sizeof tag,"LBL_HILTICON%d",i);const auto icon=s.get(tag);
        if(bi>=0&&s.c[bi]){set_visible(s.c[bi],r.visible);set_enabled(s.c[bi],r.visible);
            if(r.visible){set_text(s.c[bi]+ctl::button_text,r.text.c_str());select_look(s,bi,r.selected);}}
        if(icon){set_visible(icon,r.visible&&!r.icon.empty());if(r.visible&&!r.icon.empty())set_fill(icon+ctl::label_fill,r.icon.c_str());}}
}
inline void apply_chargen(PanelState& s){
    const StepView v=s.step.view();
    if(s.rebuild){label_text(s,"MAIN_TITLE_LBL","New Lightsaber");label_text(s,"SUB_TITLE_LBL","");button_text(s,"BTN_ACCEPT","Save design");}
    label_text(s,"LBL_TYPE",v.type);label_text(s,"LBL_CRYSTALNAME",v.crystal);
    label_text(s,"LBL_HILTNAME",v.hilt_name);label_text(s,"LBL_DESC",v.description);
    for(int h=0;h<2;++h){const int i=s.find(h?"BTN_HAND_OFF":"BTN_HAND_MAIN");if(i<0)continue;
        set_visible(s.c[i],v.hands);set_enabled(s.c[i],v.hands);if(v.hands)select_look(s,i,v.hand==h);}
    apply_rows(s,v.rows);
    char tag[24];
    for(int k=0;k<colour_count;++k){std::snprintf(tag,sizeof tag,"BTN_CRYSTAL%d",k);const int i=s.find(tag);if(i<0)continue;
        set_visible(s.c[i],v.crystal_enabled[size_t(k)]);set_enabled(s.c[i],v.crystal_enabled[size_t(k)]);
        if(s.rebuild&&g_rebuild_route.request().restrict_crystals){
            Design d=s.step.current();d.colour[size_t(s.step.hand())]=strip[size_t(k)];
            set_enabled(s.c[i],v.crystal_enabled[size_t(k)]&&kja_sbr2_provider::colours_available(g_rebuild_route.request().crystals,d));
        }
        select_look(s,i,v.crystal_selected[size_t(k)]);}
    if(s.rebuild&&g_rebuild_route.request().restrict_crystals){
        if(auto button=s.get("BTN_ACCEPT"))set_enabled(button,kja_sbr2_provider::colours_available(g_rebuild_route.request().crystals,s.step.current()));
    }
    if(s.story)if(const auto button=s.get("BTN_ACCEPT"))set_enabled(button,true);
    std::string models[2]={v.model[0],v.model[1]};
    show_models(s,models,s.step.current().type==Type::two_lightsabers?2:1,s.step.take_reset_yaw());
}
inline void apply_bench(PanelState& s){
    const CustomizeView v=s.bench.view();
    label_text(s,"LBL_TYPE",v.type);label_text(s,"LBL_CRYSTAL",v.crystal);label_text(s,"LBL_HILTNAME",v.hilt_name);
    label_text(s,"LBL_DESC",v.description);
    if(const auto icon=s.get("LBL_CRYSTALICON")){set_visible(icon,!v.crystal_icon.empty());if(!v.crystal_icon.empty())set_fill(icon+ctl::label_fill,v.crystal_icon.c_str());}
    apply_rows(s,v.rows);
    if(const auto ok=s.get("BTN_ACCEPT"))set_enabled(ok,v.ok_enabled);
    std::string models[2]={v.model,{}};show_models(s,models,v.model.empty()?0:1,false);
}
inline void apply(PanelState& s){if(s.mode==Mode::chargen)apply_chargen(s);else apply_bench(s);s.dirty=false;}

// ------------------------------------------------------------------------------------------------ close / destroy
namespace k1sb {inline bool confirming(const PanelState&);inline void cancel(const PanelState&);}
inline void close_panel(PanelState& s,bool accepted){
    if(s.closing)return;s.closing=true;
    if(!accepted){cancel_rebuild_design(s);if(s.story)k1sb::cancel(s);}
    const auto p=s.panel,m=at<uintptr_t>(p,panel::manager);
    __try{if(s.preview)s.preview->clear();}__except(EXCEPTION_EXECUTE_HANDLER){}
    if(m)reinterpret_cast<void(__thiscall*)(uintptr_t)>(va(addr::pop_modal))(m);                 // CancelSelection 0x0090B3BB
    if(s.owner)reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(va(addr::panel_set_visible))(s.owner,1);
    uint32_t& f=at<uint32_t>(p,panel::flags);f&=~0x80u;f=(f&~0x300u)|0x200u;                    // GuiUpdate deletes via slot 0
    notef("SABERGUI01 %s %s",s.mode==Mode::chargen?"chargen":"customize",accepted?"ok":"cancel");
}
// CSWGuiPanel slot 0 replacement: thiscall(flags) ret 4 -> this.
inline uintptr_t __fastcall bridge_dtor(uintptr_t p,uintptr_t,unsigned flags){
    PanelState* s=g_panel&&g_panel->panel==p?g_panel:nullptr;uintptr_t owned[max_controls]{};int n=0;
    if(s)cancel_rebuild_design(*s); // includes Esc/native teardown; accepted result is already detached
    __try{if(s){if(s->preview)s->preview->clear();for(int i=0;i<s->count;++i)if(s->made[i])owned[n++]=s->c[i];}}
    __except(EXCEPTION_EXECUTE_HANDLER){fault("panel drain");}
    reinterpret_cast<ThisV>(va(addr::panel_dtor))(p);                                            // frees the array only
    __try{for(int i=0;i<n;++i)destroy(owned[i]);}__except(EXCEPTION_EXECUTE_HANDLER){fault("panel control cleanup");}
    if(s){g_panel=nullptr;delete s;}
    if(flags&1)game_delete(p);
    return p;
}

// ------------------------------------------------------------------------------------------------ events
inline bool live(uintptr_t p){return on_thread()&&g_panel&&g_panel->panel==p&&!g_panel->closing&&at<uint32_t>(p,panel::magic)==magic;}
inline void campaign_ok(PanelState& s);   // SABERGUI03 v003 (saber_gui_campaign_SABERGUI03_v003.h, included at the end of this file)
namespace k1sb {inline void ok(PanelState&);}
inline void ok_impl(PanelState& s){
    if(s.story){k1sb::ok(s);return;}
    if(s.rebuild){
        if(g_rebuild_route.request().restrict_crystals&&!kja_sbr2_provider::colours_available(g_rebuild_route.request().crystals,s.step.current())){
            note("SBR2 chosen colour needs an owned crystal; design remains open");return;
        }
        const bool captured=capture_rebuild_design(s);
        notef("SBR2 quest design captured=%d ticket=%llu (no globals, parts, or items changed)",int(captured),s.rebuild_ticket);
        close_panel(s,captured);return;
    }
    if(s.campaign){campaign_ok(s);return;}   // SABERGUI03: a campaign design never touches the chargen design / g_apply
    if(s.mode==Mode::chargen){g_design=s.step.ok();g_design_ok=true;
        const Choice ch=to_choice(s.catalog,g_design);
        notef("SABERGUI01 chargen design type=%s hilt1=%s colour1=%d hilt2=%s colour2=%d form=%d",type_text(g_design.type),
            ch.hilt1.c_str(),ch.colour1,ch.hilt2.empty()?"-":ch.hilt2.c_str(),ch.colour2,ch.form);
        close_panel(s,true);return;}
    // workbench: exactly one byte, only on the item the workbench still holds, only from the MV we read at open
    if(!s.owner){note("SABERGUI01 customize closed: the workbench screen is gone (nothing written)");close_panel(s,false);return;}
    const auto item=at<uintptr_t>(s.owner,upgrade::item);
    if(!item||item!=s.item){note("SABERGUI01 customize refused: the workbench item changed");close_panel(s,false);return;}
    uint8_t& mv=at<uint8_t>(item,0x2a4);const int old=mv;
    if(!s.bench.apply(mv)){notef("SABERGUI01 customize refused (mv=%d state=%s)",old,name(s.bench.state()));close_panel(s,false);return;}
    notef("SABERGUI01 customize item=%08x mv %d->%d (only ModelVariation written; Assemble commits, Back restores)",unsigned(item),old,int(mv));
    reinterpret_cast<ThisV>(va(addr::update_preview))(s.owner);                                  // native view shows it
    close_panel(s,true);
}
inline void click_impl(uintptr_t p,uintptr_t c){
    auto& s=*g_panel;int i=-1;for(int k=0;k<s.count;++k)if(s.c[k]==c)i=k;
    if(i<0||!s.is_button(i)||!at<int>(c,ctl::enabled)||!visible(c))return;
    const char* tag=(s.mode==Mode::chargen?cg_tags:wb_tags)[i].tag;bool changed=false;
    if(!std::strcmp(tag,"BTN_BACK")){play_click(p);if(s.mode==Mode::chargen)s.step.cancel();close_panel(s,false);return;}
    if(s.story&&k1sb::confirming(s))return;
    if(!std::strcmp(tag,"BTN_ACCEPT")){play_click(p);ok_impl(s);return;}
    if(!std::strncmp(tag,"BTN_HILT",8)){const int row=tag[8]-'0';
        changed=s.mode==Mode::chargen?s.step.select_row(row)==Event::hilt_changed:s.bench.select_row(row);if(changed&&!cfg.roll)s.turn.reset();}
    else if(s.mode==Mode::chargen){
        if(!std::strcmp(tag,"BTN_TYPE_L"))changed=s.step.step_type(-1)==Event::type_changed;
        else if(!std::strcmp(tag,"BTN_TYPE_R"))changed=s.step.step_type(1)==Event::type_changed;
        else if(!std::strcmp(tag,"BTN_HAND_MAIN"))changed=s.step.set_hand(0)==Event::hand_changed;
        else if(!std::strcmp(tag,"BTN_HAND_OFF"))changed=s.step.set_hand(1)==Event::hand_changed;
        else if(!std::strcmp(tag,"BTN_RECOMMENDED")){s.step.recommended();changed=true;}
        else if(!std::strncmp(tag,"BTN_CRYSTAL",11))changed=s.step.select_slot(tag[11]-'0')==Event::colour_changed;}
    play_click(p);
    if(changed){s.dirty=true;apply(s);}
}
inline void __fastcall on_click(uintptr_t p,uintptr_t,uintptr_t c){
    if(!live(p))return;__try{click_impl(p,c);}__except(EXCEPTION_EXECUTE_HANDLER){fault("panel click");}}
// SABERGUI02 drag (v002): the GUI manager's cursor (+0x00/+0x04 screen pixels, HandleMouseMove 0x00412C00) moved into this
// panel's control space exactly as CSWGuiPanel::HitCheckMouse 0x0040EAE0 does, and the engine's left-button latch
// g_LeftMouseButtonDown 0x00A7FCC0 (1 at CClientExoAppInternal::HandleLMouseDown, 0 at HandleLMouseUp) [C], once per Draw.
inline PanelFrame frame_of(uintptr_t p,uintptr_t m){
    PanelFrame f;f.x=at<int>(p,4);f.y=at<int>(p,8);f.flags=at<uint32_t>(p,panel::flags);
    f.render_w=at<int>(va(addr::render_w));f.render_h=at<int>(va(addr::render_h));
    f.manager_w=at<int16_t>(m,0x6c);f.manager_h=at<int16_t>(m,0x6e);return f;
}
inline void drag_impl(uintptr_t p,PanelState& s){
    const auto m=at<uintptr_t>(p,panel::manager);const auto v=s.scene.view;if(!m||!v||!s.preview||!s.preview->owned())return;
    const int sx=at<int>(m,0),sy=at<int>(m,4);const auto c=panel_cursor(frame_of(p,m),sx,sy);
    DragInput in;in.x=c[0];in.y=c[1];in.down=at<uint32_t>(va(addr::lmb_down))!=0;
    const DragStep d=s.drag.step(in,rect_of(v),cfg.drag_yaw_deg,cfg.drag_pitch_deg);   // SGSCREW: both axes orbit the view
    if(d.began&&!s.drag_logged){s.drag_logged=true;notef("SABERGUI02 preview drag began at %d,%d (screen %d,%d; view %d,%d %dx%d)",in.x,in.y,
        sx,sy,rect_of(v)[0],rect_of(v)[1],rect_of(v)[2],rect_of(v)[3]);}
    if(d.active&&(d.dyaw!=0.f||d.dpitch!=0.f)){s.turn.drag(d.dyaw,d.dpitch);s.scene.pitch=s.turn.pitch;s.preview->turn(s.turn.yaw);}
    else if(d.active)s.turn.drag(0.f,0.f);
    if(d.ended){s.turn.release();notef("SABERGUI02 preview drag ended yaw=%.0f pitch=%.0f (idle spin resumes in 2 s)",
        double(s.turn.yaw),double(s.turn.pitch));}
}
inline void draw_impl(uintptr_t p,float dt){auto& s=*g_panel;
    if(s.dirty)apply(s);drag_impl(p,s);
    if(cfg.roll){   // SGSCREW: the spin never pauses (dragging only moves the orbit); every frame re-poses with both
        if(s.preview&&s.preview->owned()&&dt>0.f&&dt<=0.25f){
            s.scene.spin=advance_spin(s.scene.spin,cfg.roll_deg_s,dt);   // SGROLL03: + = clockwise seen from the pommel
            s.scene.pitch=s.turn.pitch;s.preview->turn(s.turn.yaw);}
        return;}
    if(s.preview&&s.preview->owned()&&s.turn.tick(dt)){s.scene.pitch=s.turn.pitch;s.preview->turn(s.turn.yaw);}}
// Fail-open: after any fault the open panel closes itself on its next frame (input is no longer ours to interpret).
inline bool ours(uintptr_t p){return installed&&thread&&GetCurrentThreadId()==thread&&g_panel&&g_panel->panel==p&&!g_panel->closing&&
    at<uint32_t>(p,panel::magic)==magic;}
inline void close_safe(PanelState& s){__try{close_panel(s,false);}__except(EXCEPTION_EXECUTE_HANDLER){s.closing=true;}}
inline void __fastcall bridge_draw(uintptr_t p,uintptr_t,float dt){
    if(live(p)){__try{draw_impl(p,dt);}__except(EXCEPTION_EXECUTE_HANDLER){fault("panel draw");}}
    if(faulted&&ours(p)){note("SABERGUI01 panel closed after a fault");close_safe(*g_panel);}
    reinterpret_cast<void(__thiscall*)(uintptr_t,float)>(va(addr::base_draw))(p,dt);
}
inline int input_impl(uintptr_t p,unsigned ev){auto& s=*g_panel;
    if(ev==0x28||ev==0x2e){play_click(p);if(s.mode==Mode::chargen)s.step.cancel();close_panel(s,false);return 1;}
    if(s.story&&k1sb::confirming(s))return 1;
    if(s.mode!=Mode::chargen)return 0;
    bool changed=false;
    if(ev==0x2a){s.step.recommended();changed=true;}
    else if(ev==0x35||ev==0x3f||ev==0x36||ev==0x40){
        // Left/Right cycle the type only while a type arrow has focus; anywhere else they stay native focus navigation
        // (crystal grid, Main/Off hand, Cancel/OK/Recommended) (review v001 #3).
        const auto active=at<uintptr_t>(p,panel::active);
        if(!active||(active!=s.get("BTN_TYPE_L")&&active!=s.get("BTN_TYPE_R")))return 0;
        changed=s.step.step_type(ev==0x35||ev==0x3f?-1:1)==Event::type_changed;}
    else return 0;
    play_click(p);if(changed){s.dirty=true;apply(s);}return 1;
}
inline void __fastcall bridge_input(uintptr_t p,uintptr_t,unsigned ev,int down){
    int handled=0;if(down&&live(p)){__try{handled=input_impl(p,ev);}__except(EXCEPTION_EXECUTE_HANDLER){fault("panel input");}}
    if(!handled)reinterpret_cast<void(__thiscall*)(uintptr_t,unsigned,int)>(va(addr::base_input))(p,ev,down);
}

// ------------------------------------------------------------------------------------------------ construction
inline bool make_vtable(){
    if(g_vt[1])return true;
    std::memcpy(g_vt,reinterpret_cast<const void*>(va(addr::panel_vt)-4),sizeof g_vt);  // RTTI locator + 28 slots
    g_vt[1+0]=reinterpret_cast<uintptr_t>(&bridge_dtor);
    g_vt[1+0x34/4]=reinterpret_cast<uintptr_t>(&bridge_draw);
    g_vt[1+0x3c/4]=reinterpret_cast<uintptr_t>(&bridge_input);
    return true;
}
// SEH-only body: creates every control, binds it from the layout (take the authored slot, as native ctors do), then
// StopLoadFromLayout and handler registration. Returns 0 on success, else the failing step.
inline int build_raw(PanelState& s,const char* layout){
    const auto p=s.panel;const TagDef* t=s.mode==Mode::chargen?cg_tags:wb_tags;
    ResRef r;make_resref(r,layout);
    reinterpret_cast<void(__thiscall*)(uintptr_t,const ResRef*,int,int)>(va(addr::start_load))(p,&r,1,1);  // as FTCHRGEN/upgrade
    for(int i=0;i<s.count;++i){s.c[i]=make_control(t[i].kind==H?2:t[i].kind);s.made[i]=true;
        if(!bind(p,s.c[i],t[i].tag,1))return 100+i;}
    reinterpret_cast<ThisV>(va(addr::stop_load))(p);
    if(at<int>(p,panel::control_count)!=s.count)return 2;
    for(int i=0;i<s.count;++i){if(!member(p,s.c[i]))return 200+i;
        const uintptr_t want=t[i].kind==B?addr::button_vt:(t[i].kind==V?addr::view_vt:addr::label_vt);
        if(at<uintptr_t>(s.c[i])!=va(want))return 300+i;
        if(t[i].kind==B){std::memcpy(s.authored[i].text,reinterpret_cast<const void*>(s.c[i]+ctl::button_text+ctl::text_colour),12);
            std::memcpy(s.authored[i].border,reinterpret_cast<const void*>(s.c[i]+ctl::button_border_colour),12);
            register_click(s.c[i],p,reinterpret_cast<uintptr_t>(&on_click));}}
    return 0;
}
inline int scene_raw(PanelState& s){
    if(!at<int>(va(addr::previews)))return 0;                                                  // native: no scene work at all
    const auto view=s.get("3D_SABER");if(!view)return 1;const auto sc=at<uintptr_t>(view,0x74);
    if(!sc||vslot(sc,0x70)!=va(addr::add_room))return 2;
    Vec pos{0,0,0};Quat q{0,0,0,1};   // raw bytes {0,0,0,1}, exactly what CSWGuiUpgrade passes [C 0x008CAAFA]; kept vanilla
    reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,Vec*,Quat*)>(va(addr::add_room))(sc,"gui3D_room",&pos,&q);
    Exo room{const_cast<char*>("upgitem_light"),14};
    if(!reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,const Exo*,int)>(va(addr::add_model))(view+0x60,&room,-1))return 3;
    return 0;
}
inline int class_of(uintptr_t creature){   // CSWGuiFeatsCharGen::ApplyRecommendedFeats 0x0090B6B0: stats +0x32 count, +0xF8 class
    const auto st=creature?at<uintptr_t>(creature,0x310):0;if(!st)return -1;const int n=at<uint8_t>(st,0x32);
    return n>=1&&n<=2?at<uint8_t>(st,0xf8+unsigned(n-1)*0x20):-1;
}
inline uintptr_t panel_new_raw(uintptr_t manager){
    const auto p=game_new(panel::size);if(!p)return 0;std::memset(reinterpret_cast<void*>(p),0,panel::size);
    reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t)>(va(addr::panel_ctor))(p,manager);return p;}
inline bool open_safe(PanelState& s,const char* layout,int& step){
    __try{step=build_raw(s,layout);if(step)return false;step=scene_raw(s);if(step){step+=900;return false;}return true;}
    __except(EXCEPTION_EXECUTE_HANDLER){step=-1;return false;}
}
inline bool add_safe(PanelState& s,uintptr_t focus){
    __try{reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t,int,int)>(va(addr::add_panel))(at<uintptr_t>(s.panel,panel::manager),s.panel,3,1);
        if(focus)reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t,int)>(vslot(s.panel,8))(s.panel,focus,0);return true;}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline void discard_safe(uintptr_t p){__try{bridge_dtor(p,0,1);}__except(EXCEPTION_EXECUTE_HANDLER){fault("construction rollback");}}
// SABERGUI02: keep icons square in their scaled cells (vt+4 SetExtent, as every clone placement). Only icon-only controls.
inline bool square_raw(PanelState& s){
    const TagDef* t=s.mode==Mode::chargen?cg_tags:wb_tags;
    for(int i=0;i<s.count;++i){const char* g=t[i].tag;
        if(!s.c[i]||!(!std::strncmp(g,"LBL_HILTICON",12)||!std::strncmp(g,"BTN_CRYSTAL",11)||!std::strcmp(g,"LBL_CRYSTALICON")))continue;
        const Rect4 r=rect_of(s.c[i]),q=square_fit(r);if(q!=r)place(s.c[i],q);}
    return true;
}
inline bool square_safe(PanelState& s){__try{return square_raw(s);}__except(EXCEPTION_EXECUTE_HANDLER){return false;}}
// Opens the bridge panel over `owner` (CUSTPNL in chargen, CSWGuiUpgrade in the workbench). False = nothing changed.
inline bool open(Mode mode,uintptr_t owner){
    if(g_panel||!owner){note("SABERGUI01 open refused (a panel is already open)");return false;}
    const char* layout=mode==Mode::chargen?cfg.layout_cg:cfg.layout_wb;
    if(!resource_exists(layout,0x7ff)){notef("SABERGUI01 layout %s.gui missing; nothing opened",layout);return false;}
    const auto manager=at<uintptr_t>(owner,panel::manager);if(!manager||!make_vtable())return false;
    auto st=std::make_unique<PanelState>();auto& s=*st;s.mode=mode;s.owner=owner;s.count=mode==Mode::chargen?cg_count:wb_count;
    s.catalog.probe([](const std::string& m){return resource_exists(m.c_str(),2002)&&resource_exists(m.c_str(),3008);});
    if(mode==Mode::workbench){s.item=at<uintptr_t>(owner,upgrade::item);s.item_mv=s.item?at<uint8_t>(s.item,0x2a4):-1;
        const auto bi=s.item?reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(va(addr::get_base_item))(s.item):0;
        s.item_hook=bi?at<uint8_t>(bi,0xac):0;
        if(s.bench.begin(s.item_hook,s.item_mv)!=CustomizeState::ready){notef("SABERGUI01 customize refused (%s hook=%d mv=%d)",
            name(s.bench.state()),s.item_hook,s.item_mv);return false;}
        s.scene.family=s.bench.family();}
    const auto p=panel_new_raw(manager);if(!p){note("SABERGUI01 allocation refused");return false;}
    at<uintptr_t>(p)=reinterpret_cast<uintptr_t>(&g_vt[1]);
    at<uintptr_t>(p,panel::creature)=mode==Mode::chargen?at<uintptr_t>(owner,0x68):0;at<uintptr_t>(p,panel::owner)=owner;
    at<uint32_t>(p,panel::magic)=magic;s.panel=p;g_panel=st.release();
    int step=0;
    if(!open_safe(s,layout,step)){notef("SABERGUI01 %s construction refused at step %d; rolled back",layout,step);discard_safe(p);return false;}
    s.scene.view=s.get("3D_SABER");s.scene.dual_offset=cfg.dual_offset_m;s.preview=std::make_unique<Preview<NativeScene>>(s.scene);
    s.turn.rate=cfg.turn_deg_s;if(cfg.turn_deg_s==0.f)s.turn.visible=false;s.turn.max_pitch=cfg.max_pitch_deg;
    if(cfg.roll){s.turn.rate=0.f;s.turn.visible=true;s.turn.start=s.turn.yaw=cfg.display_yaw_deg;s.scene.spin=0.f;}   // SGSCREW: the turntable state is the orbit only (SGROLL03: the spin rate is roll_deg_s)
    if(cfg.square_icons&&!square_safe(s)){notef("SABERGUI02 %s icon fit faulted; rolled back",layout);discard_safe(p);return false;}
    if(mode==Mode::chargen){if(g_design_ok)s.step.seed(g_design);s.step.open(class_of(at<uintptr_t>(owner,0x68)));
        s.scene.family=family_of(s.step.current().type);}
    apply(s);
    const uintptr_t focus=s.get("BTN_HILT0");
    if(mode==Mode::workbench)reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(va(addr::panel_set_visible))(owner,0);
    if(!add_safe(s,focus)){   // the manager may already list it: never delete here; GuiUpdate deletes a 0x200 panel via slot 0
        note("SABERGUI01 AddPanel faulted; panel marked for native deletion");
        if(mode==Mode::workbench)reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(va(addr::panel_set_visible))(owner,1);
        s.closing=true;uint32_t& f=at<uint32_t>(p,panel::flags);f=(f&~0x380u)|0x200u;fault("add panel");return false;}
    notef("SABERGUI01 open %s layout=%s controls=%d converted_hilts single=%d staff=%d previews=%d",mode==Mode::chargen?"chargen":"customize",
        layout,s.count,int(s.catalog.hilts(Family::single).size())-1,int(s.catalog.hilts(Family::staff).size())-1,at<int>(va(addr::previews)));
    {const Rect4 v=s.scene.view?rect_of(s.scene.view):Rect4{};const PanelFrame f=frame_of(p,manager);const auto o=panel_cursor(f,0,0);
     notef("SABERGUI02 live preview view=%d,%d %dx%d drag yaw=%.0f/width pitch=%.0f/height max_pitch=%.0f spin=%.0f deg/s "
        "panel_origin=%d,%d flags=0x%x render=%dx%d button=engine_latch mode=%s axis=%d display_yaw=%.0f roll=%.0f deg/s "
        "screen_roll=%.0f dist=%.3f m (0=fit) margin=%.2f view_case=%c quat=wxyz",v[0],v[1],v[2],v[3],
        double(cfg.drag_yaw_deg),double(cfg.drag_pitch_deg),double(cfg.max_pitch_deg),double(cfg.roll?cfg.roll_deg_s:cfg.turn_deg_s),
        -o[0],-o[1],f.flags,f.render_w,f.render_h,cfg.roll?"roll03":"turntable",cfg.roll_axis,double(cfg.display_yaw_deg),
        double(cfg.roll_deg_s),double(cfg.screen_roll_deg),double(cfg.view_dist_m),double(cfg.fit_margin),cfg.orbit_flip?'B':'A');}
    return true;
}

// ------------------------------------------------------------------------------------------------ CUSTPNL: step "5 Lightsaber"
inline uintptr_t native_step(uintptr_t p,int i){return p+custpnl::btn+unsigned(i)*custpnl::btn_size;}
inline uintptr_t native_num(uintptr_t p,int i){return p+custpnl::num+unsigned(i)*custpnl::num_size;}
inline uintptr_t native_hil(uintptr_t p,int i){return p+custpnl::hil+unsigned(i)*custpnl::hil_size;}
// SetStage 0x009145E0 treatment of one step (button, number label, hilight circle).
enum class Look : uint8_t { future, current, past };
inline void style(uintptr_t btn,uintptr_t num,uintptr_t hil,Look look,bool enabled){
    const float* text=reinterpret_cast<const float*>(va(look==Look::current?addr::col_light_olive:(look==Look::past?addr::col_teal:addr::col_dark_teal)));
    const void* border=reinterpret_cast<const void*>(va(look==Look::current?addr::col_light_olive:(look==Look::past?addr::col_dark_teal:addr::col_muted_olive)));
    if(hil&&vslot(hil,0x40)==va(addr::hilight_set_active))reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(vslot(hil,0x40))(hil,look==Look::current);
    set_enabled(num,enabled);set_enabled(btn,enabled);
    set_colour(num+ctl::label_text,text);set_colour(btn+ctl::button_text,text);std::memcpy(reinterpret_cast<void*>(btn+ctl::button_border_colour),border,12);
    uint32_t& fl=at<uint32_t>(num,ctl::label_flag40);uint32_t& fb=at<uint32_t>(btn,ctl::button_flag40);
    if(look==Look::current){fl|=0x40;fb|=0x40;}else{fl&=~0x40u;fb&=~0x40u;}
}
inline void __fastcall step_click(uintptr_t p,uintptr_t,uintptr_t c);
inline void __fastcall finish_wrap(uintptr_t p,uintptr_t,uintptr_t c);
inline bool overlaps(const Rect4& a,const Rect4& b){return a[0]<b[0]+b[2]&&b[0]<a[0]+a[2]&&a[1]<b[1]+b[3]&&b[1]<a[1]+a[3];}
inline bool clone_step_raw(uintptr_t p){
    const auto feats=native_step(p,3);
    for(int i=0;i<6;++i)if(!member(p,native_step(p,i))||!member(p,native_num(p,i))||!member(p,native_hil(p,i)))return false;
    // v002: every rect from the live (resolution-scaled) native rects: Name's column, Play's column, LBL_NUM6 / LBL_6 one row up
    const Rect4 fr=rect_of(feats);StepRects g;
    if(!step_rects(fr,rect_of(native_step(p,4)),rect_of(native_step(p,5)),rect_of(native_num(p,5)),rect_of(native_hil(p,5)),g))
        return false;                                                            // a GUI mod already split / moved the rows
    const int n=at<int>(p,panel::control_count);const auto list=at<uintptr_t>(p,panel::controls);if(!list||n<20||n>120)return false;
    for(int i=0;i<n;++i){const auto c=at<uintptr_t>(list,unsigned(i)*4);if(!c||c==feats||!visible(c))continue;const Rect4 r=rect_of(c);
        if(overlaps(r,g.button)||overlaps(r,g.number)||overlaps(r,g.circle))return false;}   // anchors moved: the step stays hidden
    uintptr_t made[3]{};const char* donor[3]={"LBL_6","BTN_STEPNAME1","LBL_NUM6"};const int kind[3]={2,1,0};
    const Rect4* rects[3]={&g.circle,&g.button,&g.number};
    __try{
        for(int i=0;i<3;++i){made[i]=make_control(kind[i]);if(!bind(p,made[i],donor[i],0))RaiseException(0xe0534702,0,0,nullptr);
            at<int>(made[i],ctl::id)=n+i;place(made[i],*rects[i]);}
        for(unsigned off:{0x5cu,0x60u,0x64u,0x68u,0x6cu})at<int>(made[1],off)=-1;        // MOVETO: none (CHARGEN05 clone rule)
        set_text(made[1]+ctl::button_text,"Lightsaber");set_text(made[2]+ctl::label_text,"5");
        register_click(made[1],p,reinterpret_cast<uintptr_t>(&step_click));
        for(int i=0;i<3;++i)reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t)>(va(addr::add_control))(p,made[i]);
        if(at<int>(p,panel::control_count)!=n+3)RaiseException(0xe0534703,0,0,nullptr);
        for(int i=0;i<3;++i)if(!member(p,made[i]))RaiseException(0xe0534704,0,0,nullptr);
        place(feats,g.feats);set_text(native_num(p,4)+ctl::label_text,"6");set_text(native_num(p,5)+ctl::label_text,"7");
        g_step=StepClones{};g_step.panel=p;g_step.circle=made[0];g_step.button=made[1];g_step.number=made[2];
        g_step.saved_feats=fr;return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){}
    __try{const auto l=at<uintptr_t>(p,panel::controls);int k=at<int>(p,panel::control_count);
        while(k>n&&k<=n+3){const auto last=at<uintptr_t>(l,unsigned(k-1)*4);if(last!=made[0]&&last!=made[1]&&last!=made[2])break;
            at<uintptr_t>(l,unsigned(--k)*4)=0;}
        if(k==n){at<int>(p,panel::control_count)=n;for(auto m:made)if(m)destroy(m);}else fault("step clone rollback");
    }__except(EXCEPTION_EXECUTE_HANDLER){fault("step clone rollback");}
    return false;
}
inline void __fastcall custpnl_load(uintptr_t p,uintptr_t){
    if(on_thread()&&cfg.chargen&&at<uintptr_t>(p)==va(addr::custpnl_vt)){
        __try{if(g_apply.drop())note("SABERGUI02 design dropped: a new chargen started before it was applied");
            g_design_ok=false;g_design=Design{};g_play_epoch=0;                  // a new chargen starts without a design
            if(!resource_exists(cfg.layout_cg,0x7ff))notef("SABERGUI01 %s.gui missing; Lightsaber step not shown",cfg.layout_cg);
            else if(clone_step_raw(p))note("SABERGUI01 step 5 Lightsaber added to the chargen step list (Feats 116 px, Name 6, Play 7)");
            else note("SABERGUI01 step list anchors moved or clone refused; Lightsaber step not shown");}
        __except(EXCEPTION_EXECUTE_HANDLER){fault("step clone");}}
    reinterpret_cast<ThisV>(va(addr::stop_load))(p);
}
inline void __fastcall custpnl_destroy(uintptr_t p,uintptr_t){
    uintptr_t owned[3]{};
    __try{if(GetCurrentThreadId()==thread&&g_step.panel==p){owned[0]=g_step.circle;owned[1]=g_step.button;owned[2]=g_step.number;
            if(!g_step.armed){                                                    // Cancel / back to mode selection
                if(teardown_may_drop(g_apply.pending(),g_apply.epoch(),g_play_epoch)){if(g_apply.drop())note("SABERGUI02 design dropped: chargen cancelled");}
                else if(g_apply.pending())notef("SABERGUI02 design kept: committed at Play epoch=%u (custom panel closed after Play)",g_play_epoch);}
            g_step=StepClones{};}
        if(g_panel&&g_panel->owner==p)g_panel->owner=0;}
    __except(EXCEPTION_EXECUTE_HANDLER){fault("step destroy snapshot");}
    reinterpret_cast<ThisV>(va(addr::panel_dtor))(p);
    __try{for(auto c:owned)if(c)destroy(c);}__except(EXCEPTION_EXECUTE_HANDLER){fault("step clone cleanup");}
}
inline void step_tick(uintptr_t p){
    if(g_step.panel!=p)return;
    if(!g_step.finish_wrapped){register_click(native_step(p,5),p,reinterpret_cast<uintptr_t>(&finish_wrap));g_step.finish_wrapped=true;}
    const int stage=at<int>(p,custpnl::stage);const bool done=g_design_ok;
    const auto gl=StepGate::look(stage,done);const Look look=gl==StepGate::Look::current?Look::current:(gl==StepGate::Look::past?Look::past:Look::future);
    const bool enabled=stage==4||(stage>4&&!done);
    if(!g_step.styled||g_step.look!=uint8_t(look)||g_step.enabled!=enabled){   // only on change (SetEnabled resets colours)
        style(g_step.button,g_step.number,g_step.circle,look,enabled);g_step.styled=true;g_step.look=uint8_t(look);g_step.enabled=enabled;}
    if(StepGate::hold_name_play(stage,done,cfg.gate_name&&!g_step.gate_off)){
        // first frame of the hold, or SetStage (Back / a child accept) re-enabled Name or Play: hold them again, focus ours
        if(!g_step.held||at<int>(native_step(p,4),ctl::enabled)||at<int>(native_step(p,5),ctl::enabled)){
            for(int i=4;i<6;++i)style(native_step(p,i),native_num(p,i),native_hil(p,i),Look::future,false);
            reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t,int)>(vslot(p,8))(p,g_step.button,0);g_step.held=true;}
    }else if(g_step.held){g_step.held=false;
        reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(va(addr::set_stage))(p,stage);}   // native look of Name/Play back
}
// Never leave Name/Play held when we can no longer run: after a fault (or a screen that cannot open) SetStage restores them.
inline void release_hold(uintptr_t p){g_step.gate_off=true;if(!g_step.held)return;g_step.held=false;
    __try{reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(va(addr::set_stage))(p,at<int>(p,custpnl::stage));}
    __except(EXCEPTION_EXECUTE_HANDLER){}
    note("SABERGUI01 Name/Play released (the Lightsaber step is optional for the rest of this chargen)");}
// After a fault the step must not stay on screen doing nothing (review v001 #5): hide our three clones, give Feats its native
// extent back and renumber Name 5 / Play 6. Once per CUSTPNL.
inline void revert_step(uintptr_t p){g_step.reverted=true;
    const uintptr_t clones[3]={g_step.button,g_step.number,g_step.circle};
    __try{for(int i=0;i<3;++i)if(clones[i])set_visible(clones[i],false);
        place(native_step(p,3),g_step.saved_feats);
        set_text(native_num(p,4)+ctl::label_text,"5");set_text(native_num(p,5)+ctl::label_text,"6");}
    __except(EXCEPTION_EXECUTE_HANDLER){}
    note("SABERGUI01 Lightsaber step removed after a fault (Feats full width, Name 5, Play 6 restored)");}
inline void __fastcall custpnl_draw(uintptr_t p,uintptr_t,float dt){
    if(on_thread()&&g_step.panel==p){__try{step_tick(p);}__except(EXCEPTION_EXECUTE_HANDLER){fault("step tick");}}
    if(faulted&&installed&&GetCurrentThreadId()==thread&&g_step.panel==p){
        if(g_step.held)release_hold(p);
        if(!g_step.reverted)revert_step(p);}
    reinterpret_cast<void(__thiscall*)(uintptr_t,float)>(va(addr::base_draw))(p,dt);
}
inline void __fastcall step_click(uintptr_t p,uintptr_t,uintptr_t c){
    if(!on_thread()||g_step.panel!=p||c!=g_step.button)return;
    bool opened=false;
    __try{if(!at<int>(c,ctl::enabled)||!StepGate::can_open(at<int>(p,custpnl::stage)))return;opened=open(Mode::chargen,p);}
    __except(EXCEPTION_EXECUTE_HANDLER){fault("step open");}
    if(!opened)release_hold(p);   // the screen could not open: never block Name/Play
}
// BTN_STEPNAME6 (Play) 0x27/0x2D records are replaced by this wrapper (RegisterHandler replaces the record for the event id
// [C 0x00418AF0]); it reads the native predicates BEFORE the native handler runs (the handler starts the game and may delete
// this panel), arms the one-shot hand-off, then runs CSWGuiCustomPanel::OnFinishButton unchanged.
inline void __fastcall finish_wrap(uintptr_t p,uintptr_t,uintptr_t c){
    if(on_thread()&&g_step.panel==p){
        __try{if(at<int>(p,custpnl::stage)==5&&at<int>(c,ctl::enabled)){
                if(g_design_ok&&g_apply.arm(g_design,++g_epoch,cfg.apply_globals,cfg.apply_grant)){g_step.armed=true;g_play_epoch=g_epoch;
                    notef("SABERGUI02 finish: design armed for the new game type=%s hilt=%d/%d colour=%d/%d globals=%d grant=%d epoch=%u",
                        type_text(g_design.type),g_design.hilt[0],g_design.hilt[1],g_design.colour[0],g_design.colour[1],
                        int(cfg.apply_globals),int(cfg.apply_grant),g_epoch);}
                else if(g_design_ok)note("SABERGUI02 finish: design not armed (saber01_gui_globals=0 and saber01_gui_grant=0)");
                else note("SABERGUI01 finish without a lightsaber design (step not completed)");}}
        __except(EXCEPTION_EXECUTE_HANDLER){fault("finish wrapper");}}
    reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t)>(va(addr::on_finish))(p,c);
}

// ------------------------------------------------------------------------------------------------ QUICKPNL: step 3 "Lightsaber" (SGQUICK)
// SGQUICK (Claude 2026-10-07, director: "We need the lightsaber customization screen to show up on quick character
// customization option as well"). Quick chargen has three steps (0 Portrait, 1 Name, 2 Play). Instead of a fourth cloned
// row, step 3 reads "Lightsaber" until a design is accepted: its click opens the same screen A (owner = the quick panel,
// creature at +0x68 as on CUSTPNL). Once a design is accepted, step 3 shows its own native text again and Play arms the
// design exactly like finish_wrap, then runs CSWGuiQuickPanel::OnFinishButton unchanged. If the screen cannot open, or after
// a fault, Play is restored and the step is optional. The two quick sites install all-or-none, independently of the six
// custom/workbench sites, so a failure here never touches custom chargen or the workbench.
struct QuickStep {uintptr_t panel=0;bool wrapped=false,armed=false,gate_off=false,saved=false;int shown=-1;std::string text;int32_t strref=-1;};
inline QuickStep g_quick;
inline bool quick_installed=false;
inline uintptr_t quick_play(uintptr_t p){return p+quickpnl::btn+2u*quickpnl::btn_size;}
inline void __fastcall quick_finish_wrap(uintptr_t p,uintptr_t,uintptr_t c);
inline void quick_tick(uintptr_t p){
    const uintptr_t play=quick_play(p);
    if(g_quick.panel!=p){                                   // first frame of a new quick chargen
        if(g_apply.drop())note("SABERGUI02 design dropped: a new chargen started before it was applied");
        g_design_ok=false;g_design=Design{};g_quick=QuickStep{};g_quick.panel=p;g_play_epoch=0;
        if(!resource_exists(cfg.layout_cg,0x7ff)){g_quick.gate_off=true;notef("SABERGUI01 %s.gui missing; quick Lightsaber step not shown",cfg.layout_cg);}
        else note("SABERGUI02 quick chargen: step 3 reads Lightsaber until a design is accepted, then its native text (Play)");}
    if(faulted)g_quick.gate_off=true;
    if(!g_quick.saved){                                     // CSWGuiTextParams: CExoString at +0, strref at +8 (SetText 0x00416E30)
        const char* s=at<const char*>(play+ctl::button_text);g_quick.text=(s&&*s)?s:"Play";
        g_quick.strref=at<int32_t>(play+ctl::button_text,quickpnl::text_strref);g_quick.saved=true;}
    if(!g_quick.wrapped){                                   // 0x27 click only: QUICKPNL maps 0x2D on step 3 to RequestCancel
        reinterpret_cast<void(__thiscall*)(uintptr_t,int,uintptr_t,uintptr_t)>(va(addr::register_handler))(
            play,0x27,p,reinterpret_cast<uintptr_t>(&quick_finish_wrap));g_quick.wrapped=true;}
    const int want=(!g_design_ok&&!g_quick.gate_off&&cfg.gate_name)?1:0;
    if(g_quick.shown!=want){
        if(want)set_text(play+ctl::button_text,"Lightsaber");
        else{set_text(play+ctl::button_text,g_quick.text.c_str());at<int32_t>(play+ctl::button_text,quickpnl::text_strref)=g_quick.strref;}
        g_quick.shown=want;}
}
inline void __fastcall quickpnl_draw(uintptr_t p,uintptr_t,float dt){
    if(on_thread()&&cfg.chargen&&at<uintptr_t>(p)==va(addr::quickpnl_vt)){
        __try{quick_tick(p);}__except(EXCEPTION_EXECUTE_HANDLER){fault("quick tick");}}
    reinterpret_cast<void(__thiscall*)(uintptr_t,float)>(va(addr::base_draw))(p,dt);
}
inline void __fastcall quickpnl_destroy(uintptr_t p,uintptr_t){
    __try{if(GetCurrentThreadId()==thread&&g_quick.panel==p){
            if(!g_quick.armed){
                if(teardown_may_drop(g_apply.pending(),g_apply.epoch(),g_play_epoch)){if(g_apply.drop())note("SABERGUI02 design dropped: quick chargen cancelled");}
                else if(g_apply.pending())notef("SABERGUI02 design kept: committed at Play epoch=%u (quick panel closed after Play)",g_play_epoch);}
            g_quick.panel=0;g_quick.wrapped=false;g_quick.saved=false;g_quick.shown=-1;g_quick.armed=false;g_quick.gate_off=false;}
        if(g_panel&&g_panel->owner==p)g_panel->owner=0;}
    __except(EXCEPTION_EXECUTE_HANDLER){fault("quick destroy snapshot");}
    reinterpret_cast<ThisV>(va(addr::panel_dtor))(p);
}
inline void __fastcall quick_finish_wrap(uintptr_t p,uintptr_t,uintptr_t c){
    bool consumed=false;
    if(on_thread()&&g_quick.panel==p){
        __try{if(at<int>(p,quickpnl::stage)>=2&&at<int>(c,ctl::enabled)){
                if(!g_design_ok&&!g_quick.gate_off&&cfg.gate_name){consumed=true;   // step 3 is "Lightsaber": open screen A
                    if(!open(Mode::chargen,p)){g_quick.gate_off=true;
                        note("SABERGUI02 quick: the Lightsaber screen could not open; Play restored (the step is optional)");}}
                else if(g_design_ok&&g_apply.arm(g_design,++g_epoch,cfg.apply_globals,cfg.apply_grant)){g_quick.armed=true;g_play_epoch=g_epoch;
                    notef("SABERGUI02 quick finish: design armed for the new game type=%s hilt=%d/%d colour=%d/%d globals=%d grant=%d epoch=%u",
                        type_text(g_design.type),g_design.hilt[0],g_design.hilt[1],g_design.colour[0],g_design.colour[1],
                        int(cfg.apply_globals),int(cfg.apply_grant),g_epoch);}
                else if(g_design_ok)note("SABERGUI02 quick finish: design not armed (saber01_gui_globals=0 and saber01_gui_grant=0)");
                else note("SABERGUI02 quick finish without a lightsaber design (step optional for this chargen)");}}
        __except(EXCEPTION_EXECUTE_HANDLER){fault("quick finish wrapper");consumed=false;}}
    if(consumed)return;
    reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t)>(va(addr::quick_on_finish))(p,c);
}

// ------------------------------------------------------------------------------------------------ workbench: BTN_CUSTOMIZE
inline void __fastcall customize_click(uintptr_t p,uintptr_t,uintptr_t c);
inline bool clone_customize_raw(uintptr_t p){
    const auto as=p+upgrade::assemble,ok=p+upgrade::ok;if(!member(p,as)||!member(p,ok))return false;
    const Rect4 ra=rect_of(as),ro=rect_of(ok);SplitRects sp;
    if(!customize_split(ra,ro,sp))return false;                                    // v002: scaled from the live Assemble; GUI mod: refuse
    const int n=at<int>(p,panel::control_count);if(n<20||n>120)return false;uintptr_t made=0;
    __try{made=make_control(1);if(!bind(p,made,"BTN_ASSEMBLE",0))RaiseException(0xe0534705,0,0,nullptr);
        at<int>(made,ctl::id)=n;place(made,sp.customize);for(unsigned off:{0x5cu,0x60u,0x64u,0x68u,0x6cu})at<int>(made,off)=-1;
        set_text(made+ctl::button_text,"Customize");set_visible(made,false);
        register_click(made,p,reinterpret_cast<uintptr_t>(&customize_click));
        reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t)>(va(addr::add_control))(p,made);
        if(at<int>(p,panel::control_count)!=n+1||!member(p,made))RaiseException(0xe0534706,0,0,nullptr);
        g_bench=BenchClone{};g_bench.panel=p;g_bench.button=made;g_bench.assemble_rect=ra;g_bench.ok_rect=ro;g_bench.split=sp;
        return true;}
    __except(EXCEPTION_EXECUTE_HANDLER){}
    __try{const auto l=at<uintptr_t>(p,panel::controls);const int k=at<int>(p,panel::control_count);
        if(k==n+1&&at<uintptr_t>(l,unsigned(n)*4)==made){at<uintptr_t>(l,unsigned(n)*4)=0;at<int>(p,panel::control_count)=n;}
        if(at<int>(p,panel::control_count)==n){if(made)destroy(made);}else fault("customize clone rollback");}
    __except(EXCEPTION_EXECUTE_HANDLER){fault("customize clone rollback");}
    return false;
}
inline void __fastcall upgrade_load(uintptr_t p,uintptr_t){
    if(on_thread()&&cfg.workbench&&at<uintptr_t>(p)==va(addr::upgrade_vt)){
        __try{if(!resource_exists(cfg.layout_wb,0x7ff))notef("SABERGUI01 %s.gui missing; Customize not shown",cfg.layout_wb);
            else if(clone_customize_raw(p))note("SABERGUI01 workbench Customize button added (lightsaber mode only)");
            else note("SABERGUI01 workbench anchors differ; Customize not shown");}
        __except(EXCEPTION_EXECUTE_HANDLER){fault("customize clone");}}
    reinterpret_cast<ThisV>(va(addr::stop_load))(p);
}
inline void __fastcall upgrade_destroy(uintptr_t p,uintptr_t){
    uintptr_t owned=0;
    __try{if(GetCurrentThreadId()==thread&&g_bench.panel==p){owned=g_bench.button;g_bench=BenchClone{};}
        if(g_panel&&g_panel->owner==p)g_panel->owner=0;}
    __except(EXCEPTION_EXECUTE_HANDLER){fault("customize destroy snapshot");}
    reinterpret_cast<ThisV>(va(addr::panel_dtor))(p);
    __try{if(owned)destroy(owned);}__except(EXCEPTION_EXECUTE_HANDLER){fault("customize clone cleanup");}
}
struct BenchCache {uintptr_t item=0;int mv=-1,hook=0;bool ready=false;};
inline BenchCache g_bench_cache{};
inline bool bench_ready(uintptr_t item){
    const int mv=at<uint8_t>(item,0x2a4);
    if(g_bench_cache.item==item&&g_bench_cache.mv==mv)return g_bench_cache.ready;
    const auto bi=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(va(addr::get_base_item))(item);const int hook=bi?at<uint8_t>(bi,0xac):0;
    Catalog cat;cat.probe([](const std::string& m){return resource_exists(m.c_str(),2002)&&resource_exists(m.c_str(),3008);});
    CustomizeModel w(cat);const auto st=w.begin(hook,mv);
    g_bench_cache={item,mv,hook,st==CustomizeState::ready};
    notef("SABERGUI01 workbench item=%08x hook=%d mv=%d customize=%s",unsigned(item),hook,mv,name(st));
    return g_bench_cache.ready;
}
inline void bench_tick(uintptr_t p){
    if(g_bench.panel!=p||!g_bench.button)return;
    const auto item=at<uintptr_t>(p,upgrade::item);const bool saber=at<uint8_t>(p,upgrade::mode)==1&&item&&!g_panel;
    // Only beside the main-state Assemble button (not while BTN_OK confirms a component pick in the same place).
    const bool show=saber&&visible(p+upgrade::assemble);
    if(saber&&!show&&!g_bench.logged_hidden){g_bench.logged_hidden=true;note("SABERGUI01 lightsaber mode with BTN_ASSEMBLE hidden: Customize waits for it");}
    if(show){set_visible(g_bench.button,true);
        // SetEnabled only when the value changes: it resets the text colour, so a per-frame call killed the hover look (review v001 #4)
        const int en=bench_ready(item)?1:0;if(en!=g_bench.enabled){set_enabled(g_bench.button,en!=0);g_bench.enabled=en;}
        if(!g_bench.narrowed){place(p+upgrade::assemble,g_bench.split.assemble);place(p+upgrade::ok,g_bench.split.ok);g_bench.narrowed=true;}}
    else{if(!g_panel){set_visible(g_bench.button,false);g_bench.enabled=-1;}
        if(g_bench.narrowed&&!g_panel){place(p+upgrade::assemble,g_bench.assemble_rect);place(p+upgrade::ok,g_bench.ok_rect);g_bench.narrowed=false;}}
}
inline void __fastcall upgrade_draw_hook(uintptr_t p,uintptr_t,float dt){
    reinterpret_cast<void(__thiscall*)(uintptr_t,float)>(va(addr::upgrade_draw))(p,dt);
    if(on_thread()&&g_bench.panel==p){__try{bench_tick(p);}__except(EXCEPTION_EXECUTE_HANDLER){fault("customize tick");}}
    // after a fault: no inert button, native Assemble/OK extents back
    if(faulted&&installed&&GetCurrentThreadId()==thread&&g_bench.panel==p&&g_bench.button&&!g_panel){
        __try{set_visible(g_bench.button,false);
            if(g_bench.narrowed){place(p+upgrade::assemble,g_bench.assemble_rect);place(p+upgrade::ok,g_bench.ok_rect);g_bench.narrowed=false;}}
        __except(EXCEPTION_EXECUTE_HANDLER){}}
}
inline void __fastcall customize_click(uintptr_t p,uintptr_t,uintptr_t c){
    if(!on_thread()||g_bench.panel!=p||c!=g_bench.button)return;
    __try{if(!at<int>(c,ctl::enabled)||!visible(c)||at<uint8_t>(p,upgrade::mode)!=1)return;open(Mode::workbench,p);}
    __except(EXCEPTION_EXECUTE_HANDLER){fault("customize open");}
}

// ------------------------------------------------------------------------------------------------ SABERGUI02: apply once in the new game
// Replaces SABERGUI01's route-B ENGAGE delivery (101PER has no [manifest] row, so no ENGAGE was ever counted there, and
// SABER01b's Consumer refuses writes outside RACE01-UI's dispatch window): the armed design is applied by the bridge's
// sabergui_apply_run() at the KjaFrame boundary (VM idle, TESTKIT01 gate), once.
namespace tn=kja_testkit_native;
// Stock handlers [C: CSWVirtualMachineCommands ctor stores 0x006672B8 [+0x910]=0x0067DB70 (580 GetGlobalNumber; 578 shares it),
// 0x006688ED [+0x914]=0x00691750 (581 SetGlobalNumber: pops name then value, stores value & 0xFF; 579 shares it),
// 0x006672C8 [+0x308]=0x0067DCB0 (194 GetGlobalString), 0x006688FD [+0x280]=0x00691890 (160 SetGlobalString); all ret 8].
// Stack helpers [C ret]: StackPopInteger 0x006FD9A0 thiscall(int*) ret 4, StackPopString 0x006FDA70 thiscall(CExoString*) ret 4,
// CExoString::~CExoString 0x00733780 thiscall ret (frees the engine-owned copy PopString made).
constexpr int id_get_number=580,id_set_number=581,id_get_string=194,id_set_string=160;
namespace vmaddr {constexpr uintptr_t get_number=0x67db70,set_number=0x691750,get_string=0x67dcb0,set_string=0x691890,
    pop_int=0x6fd9a0,pop_string=0x6fda70,exo_dtor=0x733780;}
inline bool globals_handlers(const tn::Vm& v){
    __try{const auto t=reinterpret_cast<const uintptr_t*>(v.table);
        return t[id_get_number]==va(vmaddr::get_number)&&t[id_set_number]==va(vmaddr::set_number)&&
               t[id_get_string]==va(vmaddr::get_string)&&t[id_set_string]==va(vmaddr::set_string);}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
// One stock action each on the idle VM; the stack depth is restored on every path (TESTKIT01 restore). POD only (SEH).
inline bool vm_set_number(const tn::Vm& v,const char* name,int value){
    char nb[33];tn::ExoStr n{};tn::copy_name(nb,name,n);const int size=tn::depth(v);bool ok=false;
    __try{ok=tn::push_int(v,value)&&tn::push_string(v,&n)&&tn::run(v,id_set_number,2)>=0;}__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    tn::restore(v,size);return ok;
}
inline bool vm_get_number(const tn::Vm& v,const char* name,int& out){
    char nb[33];tn::ExoStr n{};tn::copy_name(nb,name,n);const int size=tn::depth(v);bool ok=false;out=-1;
    __try{ok=tn::push_string(v,&n)&&tn::run(v,id_get_number,1)>=0&&
            reinterpret_cast<int(__thiscall*)(uintptr_t,int*)>(va(vmaddr::pop_int))(v.vm,&out)!=0;}
    __except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    tn::restore(v,size);return ok;
}
inline bool vm_set_string(const tn::Vm& v,const char* name,const char* value){
    char nb[33],xb[33];tn::ExoStr n{},x{};tn::copy_name(nb,name,n);tn::copy_name(xb,value,x);const int size=tn::depth(v);bool ok=false;
    __try{ok=tn::push_string(v,&x)&&tn::push_string(v,&n)&&tn::run(v,id_set_string,2)>=0;}__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    tn::restore(v,size);return ok;
}
inline bool vm_get_string(const tn::Vm& v,const char* name,char (&out)[33]){
    char nb[33];tn::ExoStr n{},r{};tn::copy_name(nb,name,n);const int size=tn::depth(v);bool ok=false;out[0]=0;
    __try{if(tn::push_string(v,&n)&&tn::run(v,id_get_string,1)>=0&&
            reinterpret_cast<int(__thiscall*)(uintptr_t,tn::ExoStr*)>(va(vmaddr::pop_string))(v.vm,&r)!=0){
            if(!r.c)ok=true;else{size_t k=0;for(;k<32&&r.c[k];++k)out[k]=r.c[k];out[k]=0;ok=!r.c[k];}}}
    __except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    __try{if(r.c)reinterpret_cast<void(__thiscall*)(tn::ExoStr*)>(va(vmaddr::exo_dtor))(&r);}__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    tn::restore(v,size);return ok;
}
inline bool write_verified(const tn::Vm& v,const GlobalValue& g){
    bool ok=false;char shown[48]{},back[33]{};
    if(g.is_string){ok=vm_set_string(v,g.name,g.text.c_str())&&vm_get_string(v,g.name,back)&&g.text==back;
        std::snprintf(shown,sizeof shown,"\"%s\"",g.text.c_str());}
    else{int r=-1;ok=vm_set_number(v,g.name,g.number)&&vm_get_number(v,g.name,r)&&r==g.number;
        std::snprintf(shown,sizeof shown,"%d",g.number);std::snprintf(back,sizeof back,"%d",r);}
    notef("SABERGUI02 global %s=%s readback=%s ok=%d",g.name,shown,back,int(ok));
    return ok;
}
inline Catalog effective_catalog(){Catalog c;c.probe([](const std::string& m){return resource_exists(m.c_str(),2002)&&resource_exists(m.c_str(),3008);});return c;}
// Marker semantics (cards/SABER01b_r17_v001.md): read; nonzero = already applied in this save, write nothing; else 1, values,
// 2. A marker that does not read back 1 means globalcat.2da lacks the rows (SetGlobalNumber ignores unknown names): nothing
// else is written. A value that fails its readback leaves the marker at 1 (partial; never retried).
inline void apply_globals(const tn::Vm& v,const Design& d,const char* module){
    if(!globals_handlers(v)){note("SABERGUI02 apply globals refused: a global handler is not the stock retail one (nothing written)");return;}
    const Catalog cat=effective_catalog();std::vector<GlobalValue> plan;
    if(!global_plan(cat,d,plan)){note("SABERGUI02 apply globals refused: the design does not resolve in the installed content (nothing written)");return;}
    int before=-1;if(!vm_get_number(v,marker_global,before)){note("SABERGUI02 apply globals refused: marker read failed (nothing written)");return;}
    if(before!=0){notef("SABERGUI02 apply globals skipped: %s=%d already (this save carries a design; nothing rewritten)",marker_global,before);return;}
    int m=-1;
    if(!vm_set_number(v,marker_global,1)||!vm_get_number(v,marker_global,m)||m!=1){
        notef("SABERGUI02 apply globals refused: %s reads %d after writing 1 (globalcat.2da without the SABERGUI02 rows?); nothing else written",
            marker_global,m);return;}
    int ok=0;for(const auto& g:plan)ok+=write_verified(v,g)?1:0;
    int after=1;if(ok==int(plan.size())&&vm_set_number(v,marker_global,2)&&vm_get_number(v,marker_global,after)&&after==2){}
    else if(ok==int(plan.size()))after=-1;
    notef("SABERGUI02 apply globals module=%s marker_before=%d written=%d/%d marker_after=%d ok=%d",module&&module[0]?module:"-",
        before,ok,int(plan.size()),after,int(after==2));
}
struct GrantRaw {bool created=false,valid=false;uint32_t id=0;int base=-1,mv=-1;};
inline bool grant_raw(const tn::Vm& v,const char* resref,uint32_t pc,GrantRaw& out,bool hide=false){
    out=GrantRaw{};tn::ItemInfo info{};
    if(!tn::create(v,resref,pc,1,hide,info))return false;   // TESTKIT01 route; K1 story shows the confirmed native list.
    out.created=true;out.valid=info.valid;out.id=info.id;out.base=info.base;
    if(!info.valid)return true;
    __try{const uintptr_t app=*reinterpret_cast<uintptr_t*>(tn::app_global),srv=app?tn::at<uintptr_t>(app,8):0;
        const uintptr_t it=srv?reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uint32_t)>(tn::item_by_id_fn)(srv,info.id):0;
        if(it)out.mv=tn::at<uint8_t>(it,0x2a4);}
    __except(EXCEPTION_EXECUTE_HANDLER){out.mv=-1;}
    return true;
}
inline void apply_grant(const tn::Vm& v,const Design& d,uint32_t pc,const char* module){
    const Catalog cat=effective_catalog();std::vector<GrantItem> items;
    if(!grant_plan(cat,d,items)){note("SABERGUI02 grant refused: the design does not resolve in the installed content (nothing granted)");return;}
    int granted=0;
    for(size_t i=0;i<items.size();++i){const auto& g=items[i];
        if(!resource_exists(g.resref.c_str(),2025)){notef("SABERGUI02 grant MISSING resref=%s (no such UTI in Override/BIF)",g.resref.c_str());continue;}
        GrantRaw r;if(!grant_raw(v,g.resref.c_str(),pc,r)){notef("SABERGUI02 grant fault resref=%s; stopped",g.resref.c_str());break;}
        const bool ok=r.valid&&r.base==g.base_item&&r.mv==g.mv;granted+=r.valid?1:0;
        notef("SABERGUI02 grant %s resref=%s item=%08x base=%d/%d mv=%d readback_mv=%d ok=%d",items.size()>1?(i?"off-hand":"main-hand"):"item",
            g.resref.c_str(),r.id,r.base,g.base_item,g.mv,r.mv,int(ok));}
    notef("SABERGUI02 grant done items=%d/%d player=%08x module=%s (inventory; equip through the native inventory)",granted,int(items.size()),pc,
        module&&module[0]?module:"-");
}
inline bool apply_pending(){return installed&&g_apply.pending();}
// Called every KjaFrame by the bridge while apply_pending(): why = the TESTKIT01 gate (enabled, foreground ignored, droid
// ignored), vm = the VM it opened this frame, pc = the controlled creature, exile = not PLAYDROID01's droid.
inline void apply_frame(kja_testkit::Refusal why,const tn::Vm& vm,uint32_t pc,bool exile,const char* module){
    if(!installed||!thread||GetCurrentThreadId()!=thread||!g_apply.pending())return;
    static uint32_t noted_epoch=0;static int noted=-1;
    ApplyFacts f;f.world=why!=kja_testkit::Refusal::player&&why!=kja_testkit::Refusal::thread&&why!=kja_testkit::Refusal::native;
    const bool prologue=prologue_module(module);   // v002: 001EBO is the T3-M4 prologue whatever PLAYDROID01 reports
    f.vm_free=why==kja_testkit::Refusal::ok;f.exile=exile&&!prologue;
    const ApplyAction a=g_apply.next(f);
    if(a==ApplyAction::none){
        const int key=int(g_apply.state());   // one line per step and design (the first in-world reason), never per frame
        if(f.world&&(noted_epoch!=g_apply.epoch()||noted!=key)){noted_epoch=g_apply.epoch();noted=key;
            notef("SABERGUI02 apply waiting step=%s reason=%s module=%s",g_apply.state()==ApplyOnce::State::armed?"globals":"grant",
                f.vm_free&&!f.exile?(prologue?"not_exile (001EBO T3-M4 prologue)":"not_exile (PLAYDROID01 droid)"):kja_testkit::name(why),
                module&&module[0]?module:"-");}
        return;}
    const Design d=g_apply.design();
    if(a==ApplyAction::globals){apply_globals(vm,d,module);g_apply.globals_finished();}
    else{apply_grant(vm,d,pc,module);g_apply.grant_finished();}
    if(!g_apply.pending())notef("SABERGUI02 apply complete epoch=%u (once; a later save load never re-applies)",g_apply.epoch());
}

// Per-frame poll from the bridge (every frame; FORM02 samples the same flag from the same frame on the game thread).
// Save-load watch (SABERGUI01 v002 review #1): kja_form_native::save_load_flag() is set only between PrepareSaveLoad 0x0052FB80
// and PlaceActivePartyAfterModuleLoad 0x005F9A20 [C]. PrepareSaveLoad's only caller is the player->server load-game message
// (CSWSMessage::HandlePlayerToServerModuleMessage, engine analysis) [C], so a new game started from Play never raises it.
// Its rising edge drops a pending design; an unreadable flag counts as a load (never apply a stale design to another save).
inline void poll_raw(){
    static SaveLoadWatch loads;
    if(save_loaded&&thread&&GetCurrentThreadId()==thread){bool now=true;
        __try{now=save_loaded();}__except(EXCEPTION_EXECUTE_HANDLER){now=true;}
        if(loads.step(now)&&g_apply.drop())note("SABERGUI02 design dropped: a save was loaded before it was applied (nothing written)");}
}
inline void poll_engage(uint32_t,const char*){
    if(!installed)return;
    __try{poll_raw();}__except(EXCEPTION_EXECUTE_HANDLER){fault("save-load watch");}
}

// ------------------------------------------------------------------------------------------------ install (all six or none)
struct Patch {uintptr_t address;unsigned char before[5],after[5];unsigned bytes;DWORD protection=0;};
// SGPRED (Claude 2026-10-07, candidate009 v005 live log): the director's Custom Animation Patch (KotorPatcher hook in
// custom-animation-core.dll) detours Gob::PlayAnimation 0x4E3270 at runtime: E9 rel32 -> stub {pushad; pushfd; call
// handler; popfd; popad; 55 8B EC 6A FF; jmp 0x4E3275}. The strict 8-byte predicate refused the whole install, so chargen
// had no saber step. Calling a function through such a transparent detour is exactly what the game's own callers do, so
// accept only that shape: original bytes 5..7 intact, the stub committed and executable, and inside the stub the stolen
// first 5 bytes replayed and followed by JMP back to address+5. Any other difference still refuses the install.
inline unsigned detours_seen=0;
inline const char* detour_name=nullptr;
inline bool transparent_detour(uintptr_t at,const char* original){
    const auto* p=reinterpret_cast<const unsigned char*>(at);
    if(p[0]!=0xe9||std::memcmp(p+5,original+5,3))return false;
    int32_t rel=0;std::memcpy(&rel,p+1,4);
    const uintptr_t stub=at+5+static_cast<uintptr_t>(static_cast<intptr_t>(rel));
    MEMORY_BASIC_INFORMATION mbi{};
    if(!VirtualQuery(reinterpret_cast<const void*>(stub),&mbi,sizeof mbi)||mbi.State!=MEM_COMMIT)return false;
    if(!(mbi.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY)))return false;
    const uintptr_t end=reinterpret_cast<uintptr_t>(mbi.BaseAddress)+mbi.RegionSize;
    const auto* s=reinterpret_cast<const unsigned char*>(stub);
    for(uintptr_t i=0;i<128&&stub+i+10<=end;++i){
        if(std::memcmp(s+i,original,5)||s[i+5]!=0xe9)continue;
        int32_t back=0;std::memcpy(&back,s+i+6,4);
        if(stub+i+10+static_cast<uintptr_t>(static_cast<intptr_t>(back))==at+5)return true;
    }
    return false;
}
inline bool predicates_ok(const char*& bad){
    detours_seen=0;detour_name=nullptr;
    __try{for(const auto& p:predicates()){const uintptr_t at=va(p.address);
        if(!std::memcmp(reinterpret_cast<const void*>(at),p.bytes,8))continue;
        // CHARGENK1_01: a known six-byte owner must prove its target, trampoline, tail and thread.
        if(p.address==addr::add_panel&&kja_handoff_hooks::owns_menu_callee(at,p.bytes)){
            ++detours_seen;detour_name=p.name;
            note("CHARGENK1_01 AddPanel owned VERT02 hook verified: exact target, six stolen bytes, return +6, tail and thread");continue;}
        if(transparent_detour(at,p.bytes)){++detours_seen;detour_name=p.name;continue;}
        bad=p.name;return false;}}
    __except(EXCEPTION_EXECUTE_HANDLER){bad="read fault";return false;}
    return true;
}
template<unsigned N> inline bool install_patches(Patch (&sites)[N],const uintptr_t (&targets)[N]){   // SGQUICK: N sites, all or none
    unsigned done=0;bool success=false;
    __try{
        for(unsigned i=0;i<N;++i){auto& s=sites[i];if(std::memcmp(reinterpret_cast<void*>(s.address),s.before,s.bytes))return false;
            if(s.bytes==5){s.after[0]=0xe8;const uint32_t d=uint32_t(targets[i]-s.address-5);std::memcpy(s.after+1,&d,4);}
            else{const uint32_t ptr=uint32_t(targets[i]);std::memcpy(s.after,&ptr,4);}}
        for(auto& s:sites){DWORD old=0;if(!VirtualProtect(reinterpret_cast<void*>(s.address),s.bytes,PAGE_EXECUTE_READWRITE,&old))break;
            s.protection=old;std::memcpy(reinterpret_cast<void*>(s.address),s.after,s.bytes);++done;DWORD ignored=0;
            if(!VirtualProtect(reinterpret_cast<void*>(s.address),s.bytes,old,&ignored))break;
            FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(s.address),s.bytes);}
        success=done==N;
    }__except(EXCEPTION_EXECUTE_HANDLER){success=false;}
    if(!success){__try{while(done){auto& s=sites[--done];if(std::memcmp(reinterpret_cast<void*>(s.address),s.after,s.bytes))continue;
                DWORD old=0;if(VirtualProtect(reinterpret_cast<void*>(s.address),s.bytes,PAGE_EXECUTE_READWRITE,&old)){
                    std::memcpy(reinterpret_cast<void*>(s.address),s.before,s.bytes);DWORD ig;VirtualProtect(reinterpret_cast<void*>(s.address),s.bytes,s.protection,&ig);
                    FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(s.address),s.bytes);}}}
        __except(EXCEPTION_EXECUTE_HANDLER){faulted=true;}}
    return success;
}
// SGQUICK: the two quick sites, all or none, only after the six custom/workbench sites are in. Checks the quick vtable
// identity and the OnFinishButton we call (prologue + ret 4) before writing anything.
inline bool install_quick(){
    __try{if(at<uint32_t>(va(addr::quickpnl_vt))!=uint32_t(va(addr::quick_dtor_slot0)))return false;
        if(std::memcmp(reinterpret_cast<const void*>(va(addr::quick_on_finish)),"\x55\x8b\xec\x83\xec\x08\x89\x4d",8)&&
           !transparent_detour(va(addr::quick_on_finish),"\x55\x8b\xec\x83\xec\x08\x89\x4d"))return false;
        if(std::memcmp(reinterpret_cast<const void*>(va(addr::quick_on_finish)+0x31),"\xc2\x04\x00",3))return false;}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
    Patch sites[2]={{va(addr::sq1),{0xe8,0xdb,0x8f,0xaf,0xff},{},5},{va(addr::sq2),{0x90,0xec,0x40,0x00},{},4}};
    const uintptr_t targets[2]={reinterpret_cast<uintptr_t>(&quickpnl_destroy),reinterpret_cast<uintptr_t>(&quickpnl_draw)};
    return install_patches(sites,targets);
}
// Call once from the bridge's initialize() on the game thread (exact EXE already accepted), only when [kja] saber01_gui=1.
inline bool install(DWORD owner,const Config& c){
    if(installed)return true;if(GetCurrentThreadId()!=owner)return false;cfg=c;
    const char* bad=nullptr;
    if(!predicates_ok(bad)){notef("SABERGUI01 callee predicate %s differs; nothing installed (chargen and workbench stay native)",bad);return false;}
    if(detours_seen)notef("SABERGUI02 %u callee hook(s) verified (last: %s); exact owned VERT02 or transparent +5 trampoline, calling through the hook",detours_seen,detour_name);
    thread=owner;
    Patch sites[6]={{va(addr::sg1),{0xe8,0xc0,0xb2,0xaf,0xff},{},5},{va(addr::sg2),{0xe8,0x9b,0xa2,0xaf,0xff},{},5},
        {va(addr::sg3),{0x90,0xec,0x40,0x00},{},4},{va(addr::sg4),{0xe8,0x85,0x4c,0xb4,0xff},{},5},
        {va(addr::sg5),{0xe8,0x3f,0x36,0xb4,0xff},{},5},{va(addr::sg6),{0x70,0xce,0x8c,0x00},{},4}};
    const uintptr_t targets[6]={reinterpret_cast<uintptr_t>(&custpnl_load),reinterpret_cast<uintptr_t>(&custpnl_destroy),
        reinterpret_cast<uintptr_t>(&custpnl_draw),reinterpret_cast<uintptr_t>(&upgrade_load),
        reinterpret_cast<uintptr_t>(&upgrade_destroy),reinterpret_cast<uintptr_t>(&upgrade_draw_hook)};
    installed=install_patches(sites,targets);
    if(!installed){thread=0;note("SABERGUI01 site bytes differ or protect failed; nothing installed (chargen and workbench stay native)");return false;}
    notef("SABERGUI01 native hooks ready (0x9142DB 0x9145C0 0x9AA9D8 0x8CA916 0x8CB21C 0x9A88D8) chargen=%d workbench=%d gate_name=%d turn=%.0f layouts=%s/%s",
        int(cfg.chargen),int(cfg.workbench),int(cfg.gate_name),double(cfg.turn_deg_s),cfg.layout_cg,cfg.layout_wb);
    notef("SABERGUI02 v001 ready: live preview drag yaw=%.0f pitch=%.0f max_pitch=%.0f square_icons=%d; new game applies globals=%d grant=%d",
        double(cfg.drag_yaw_deg),double(cfg.drag_pitch_deg),double(cfg.max_pitch_deg),int(cfg.square_icons),int(cfg.apply_globals),
        int(cfg.apply_grant));
    if(cfg.chargen){quick_installed=install_quick();
        notef("SABERGUI02 quick chargen %s (0x915880 0x9AAA58)",quick_installed?"hooks ready: step 3 = Lightsaber until a design is accepted":
            "hooks refused (bytes differ); quick chargen stays native");}
    return true;
}
} // namespace kja_sabergui_native
// SABERGUI03 v003 (B1 SABER-DESIGN, Claude 2026-10-08): the workbench campaign designer shares this panel class and namespace.
#include "saber_gui_campaign_SABERGUI03_v003.h"
