//  GPL-2.0-only. Included by kja_game.cpp after the existing console lease implementation.
#include "spawnpick_flight_SPAWNPICK01_v001.h"
bool KJA_SpawnpickFlightScale(float& scale){
 if(!kja_console_ja::ownNoclip||!kja_console_wire::fresh(kja_console_ja::lease.qpc)||!kja::fresh(input)
    ||!kja_console_ja::lease.enabled||!kja_console_ja::lease.requested||!(input.flags&KJA_K2_FOREGROUND))return false;
 static cvar_t* option=gi.cvar("kja_spawnpick_noclip","1",0);
 static bool logged=false;if(!logged){logged=true;gi.Printf("SPAWNPICK config JA noclip=%d fast=Shift_x4 slow=Ctrl_x0.25 mouse_turbo=legacy_only lease=CONSOLE01\n",option->integer!=0);}
 const bool fast=(GetAsyncKeyState(VK_LSHIFT)&0x8000)!=0;
 const bool slow=(GetAsyncKeyState(VK_LCONTROL)&0x8000)!=0;
 if(!kja_spawnpick_flight::scale(option->integer!=0,true,true,true,fast,slow,scale))return false;
 static int previous=-1;const int mode=slow?2:fast?1:0;
 if(mode!=previous){previous=mode;gi.Printf("SPAWNPICK noclip speed=%s multiplier=%.2f\n",slow?"slow":fast?"fast":"normal",slow?.25:fast?4.:1.);}
 return true;
}
