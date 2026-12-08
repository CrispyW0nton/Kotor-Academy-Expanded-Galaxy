//  KJA bridge, GPL-2.0-only.
#include "kja_mapping.h"
#include "../../../../protocol/kja_equipment_v001.h"
#include "../client/client.h"
#include "sys/sys_local.h"
#include "kja_engine.h"
#include "kja_module_engine_MODRT01_v001.h" // Per-module map load from the launch-checked install
#include "kja_vfx_mapping_VFX01_v002.h"
#include "engine13s_engine_v001.h"

static kja::Mapping mapping;
static bool held[MAX_KEYS] = {};
static bool baseline = false;
static kja_k2_block previous = {};
static int wheelRemainder = 0;
static uint32_t inhibitedKeys[8]={},inhibitedButtons=0;
static bool wasScripted=false;

bool KJA_EngineEnabled() {
    if (!Cvar_Get("kja_enable", "0", 0)->integer) { mapping.close(); return false; }
    const char* error = mapping.open();
    if (error) {
        if (*error) { Com_Printf("KJA: bridge disabled: %s\n", error); Cvar_Set("kja_enable", "0"); mapping.close(); }
        return false;
    }
    return true;
}
bool KJA_Hidden() {
    return KJA_EngineEnabled() && Cvar_Get("kja_hidden", "0", 0)->integer;
}

bool KJA_PauseWorld() {
    if (cls.state != CA_ACTIVE) return false; // let the initial map snapshot reach the client
    kja_k2_block input = {};
    // Client commands and rendering continue while server world time is stopped.
    return !mapping.read(input) || kja_script_blocked(&input)
        || (!kja::following(input) && !kja::live(input));
}

#include "jkaswitch13s1_engine_v002.h"
static int KeyForDIK(int code) {
    // SP's fakeAscii_t is not the MP K_* enum. Letters bind to uppercase A_CAP_*.
    if (code >= 0x02 && code <= 0x0a) return '1' + code - 0x02;
    if (code == 0x0b) return '0';
    if (code >= 0x10 && code <= 0x19) return "QWERTYUIOP"[code - 0x10];
    if (code >= 0x1e && code <= 0x26) return "ASDFGHJKL"[code - 0x1e];
    if (code >= 0x2c && code <= 0x32) return "ZXCVBNM"[code - 0x2c];
    static const int fn[] = {A_F1,A_F2,A_F3,A_F4,A_F5,A_F6,A_F7,A_F8,A_F9,A_F10};
    if (code >= 0x3b && code <= 0x44) return fn[code - 0x3b];
    switch (code) {
    case 0x0c: return A_MINUS; case 0x0d: return A_EQUALS;
    case 0x0e: return A_BACKSPACE; case 0x0f: return A_TAB;
    case 0x1a: return A_OPEN_SQUARE; case 0x1b: return A_CLOSE_SQUARE;
    case 0x1c: return A_ENTER; case 0x9c: return A_KP_ENTER;
    case 0x1d: case 0x9d: return A_CTRL;
    case 0x2a: case 0x36: return A_SHIFT;
    case 0x38: case 0xb8: return A_ALT;
    case 0x27: return A_SEMICOLON; case 0x28: return A_SINGLE_QUOTE;
    case 0x2b: return A_BACKSLASH; case 0x33: return A_COMMA;
    case 0x34: return A_PERIOD; case 0x35: case 0xb5: return A_FORWARD_SLASH;
    case 0x37: return A_STAR; case 0x39: return A_SPACE;
    case 0x3a: return A_CAPSLOCK; case 0x45: return A_NUMLOCK; case 0x46: return A_SCROLLLOCK;
    case 0x47: return A_KP_7; case 0x48: return A_KP_8; case 0x49: return A_KP_9;
    case 0x4a: return A_KP_MINUS; case 0x4b: return A_KP_4; case 0x4c: return A_KP_5;
    case 0x4d: return A_KP_6; case 0x4e: return A_KP_PLUS; case 0x4f: return A_KP_1;
    case 0x50: return A_KP_2; case 0x51: return A_KP_3; case 0x52: return A_KP_0;
    case 0x53: return A_KP_PERIOD; case 0x57: return A_F11; case 0x58: return A_F12;
    case 0xc7: return A_HOME; case 0xc8: return A_CURSOR_UP; case 0xc9: return A_PAGE_UP;
    case 0xcb: return A_CURSOR_LEFT; case 0xcd: return A_CURSOR_RIGHT;
    case 0xcf: return A_END; case 0xd0: return A_CURSOR_DOWN; case 0xd1: return A_PAGE_DOWN;
    case 0xd2: return A_INSERT; case 0xd3: return A_DELETE;
    default: return A_NULL; // Escape and console belong to K2.
    }
}

// The common frame calls this after startup/console commands have been applied.
void KJA_ModuleFrame() {
    KJA_ModuleEngineRT(KJA_EngineEnabled());
}

void KJA_InputFrame() {
    bool wanted[MAX_KEYS] = {};
    kja_k2_block input = {};
    const bool enabled = KJA_EngineEnabled();
    const bool have = enabled && mapping.read(input);
    const bool live = have && kja::live(input) && !KJA_Engine13SHolding();
    if (enabled) {
        // GUI/focus pauses are implemented by the game bridge; keep the client clock alive
        // so follow poses, command acknowledgements and heartbeats still arrive.
        Cvar_Set("cl_paused", "0");
        Cvar_Set("sv_paused", "0");
        if (cls.state == CA_ACTIVE && Cvar_Get("kja_startup", "0", 0)->integer) {
            Cvar_Set("kja_startup", "0");
            kja_loadout equipment; kja_get_loadout(&input,&equipment);
            Cbuf_AddText(equipment.tag == KJA_EQUIP_TAG ? "setforceall 3\n" : "setforceall 3\ngive all\n");
            Com_Printf("KJA: active client; queued startup powers/loadout\n");
        }
    }
    const bool scripted=have&&kja_script_blocked(&input);
    // Keys held in dialogue (including reply numbers/Force/jump/attack) must be
    // released before they can become JA actions on the exit frame.
    // A busy seqlock is NOT evidence of a physical key release. Clearing these
    // masks on a failed read re-pressed held fire/movement a few frames later.
    if(have&&kja::fresh(input)){
        for(int i=0;i<8;++i){
            inhibitedKeys[i]&=input.keys_down[i];
            if(scripted||wasScripted)inhibitedKeys[i]|=input.keys_down[i];
        }
        inhibitedButtons&=input.mouse_buttons;
        if(scripted||wasScripted)inhibitedButtons|=input.mouse_buttons;
        wasScripted=scripted;
    }
    if (live) {
        for (int code = 0; code < 256; ++code)
            if ((input.keys_down[code >> 5]&~inhibitedKeys[code >> 5]) & (1u << (code & 31))) wanted[KeyForDIK(code)] = true;
        static const int buttons[] = {A_MOUSE1,A_MOUSE2,A_MOUSE3,A_MOUSE4,A_MOUSE5};
        for (int i = 0; i < 5; ++i) wanted[buttons[i]] = ((input.mouse_buttons&~inhibitedButtons) & (1u << i)) != 0;
    }
    // Diff in JA-key space so releasing one of two Ctrl/Shift keys cannot release the other.
    for (int key = 1; key < MAX_KEYS; ++key) {
        if (wanted[key] != held[key]) Sys_QueEvent(0, SE_KEY, key, wanted[key], 0, NULL);
        held[key] = wanted[key];
    }
    if (live && baseline) {
        // Unsigned subtraction defines accumulator rollover; bound event floods after a K2 restart.
        int dx = static_cast<int32_t>(uint32_t(input.mouse_dx_total) - uint32_t(previous.mouse_dx_total));
        int dy = static_cast<int32_t>(uint32_t(input.mouse_dy_total) - uint32_t(previous.mouse_dy_total));
        if (dx >= -32768 && dx <= 32768 && dy >= -32768 && dy <= 32768 && (dx || dy))
            Sys_QueEvent(0, SE_MOUSE, dx, dy, 0, NULL);
        int wheel = static_cast<int32_t>(uint32_t(input.mouse_wheel_total) - uint32_t(previous.mouse_wheel_total));
        if (wheel >= -12000 && wheel <= 12000) wheelRemainder += wheel;
        while (wheelRemainder >= WHEEL_DELTA || wheelRemainder <= -WHEEL_DELTA) {
            int key = wheelRemainder > 0 ? A_MWHEELUP : A_MWHEELDOWN;
            Sys_QueEvent(0, SE_KEY, key, qtrue, 0, NULL);
            Sys_QueEvent(0, SE_KEY, key, qfalse, 0, NULL);
            wheelRemainder += wheelRemainder > 0 ? -WHEEL_DELTA : WHEEL_DELTA;
        }
    }
    if (!live) wheelRemainder = 0;
    baseline = live;
    if (have) previous = input;
}

// Filter before either OpenAL or DMA backend starts a weapon sound.
int KJA_VfxSoundDecision(const char* name) {
    // 1: inactive, leave the existing whitelist policy in charge.
    if (!name || !KJA_EngineEnabled()) return -1;
    static kja_vfx::Mapping vfx;
    static kja_vfx_request request{};static kja_k2_block input{};
    kja_vfx_request nextRequest{};kja_k2_block nextInput{};kja_loadout e{};
    if (!vfx.open(false)) return -1;
    // A writer may briefly hold an odd seqlock; use the last coherent snapshot
    // until its own heartbeat expires, never the partially copied read buffer.
    if(kja_vfx::read(vfx.data->request,nextRequest))request=nextRequest;
    if(mapping.read(nextInput))input=nextInput;
    if(!kja_vfx::fresh(request.qpc)||!(request.flags&KJA_VFX_ACTIVE)||!kja::live(input)
        ||input.combat_mode!=KJA_COMBAT_ACTION) return -1;
    kja_get_loadout(&input,&e);
    if(!kja_valid_loadout(&e)||e.player_id!=request.player_id) return -1;
    // Footsteps/voice use other resource trees. Matching is case-insensitive.
    char lower[MAX_QPATH];Q_strncpyz(lower,name,sizeof(lower));Q_strlwr(lower);
    bool weapon=!strncmp(lower,"sound/weapons/",14);
    // Force sounds (force/jump whoosh) are movement, not weapon sounds.
    // The kja_snd_allow whitelist still decides which force/* sounds play.
    bool force=!strncmp(lower,"sound/weapons/force/",20);
    bool saber=strstr(lower,"/saber/")!=nullptr;
    bool allowSaber=kja_vfx_saber(e.right.weapon_class)||kja_vfx_saber(e.left.weapon_class);
    bool mute=weapon&&!force&&(!saber||!allowSaber);
    if(mute&&Cvar_Get("kja_vfx_debug","0",0)->integer)Com_Printf("VFX01 MUTED %s\n",lower);
    return mute?0:-1; // Keep whitelist authority for all other sounds.
}
