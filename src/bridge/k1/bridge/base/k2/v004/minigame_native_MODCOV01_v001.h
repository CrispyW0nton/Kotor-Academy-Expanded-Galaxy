#pragma once
// Read-only probe "is the current client area a mini-game area?". 2.0-only.
//  Pure pointer reads on the game thread inside SEH; no native call, no write. Evidence [C] = read-only disassembly of
//  the installed swkotor2.exe (sha256 306f3cf9..., PE stamp 0x5603005D), cross-checked with the K2 decomp knowledge map
//  minigames_MAP_v001.md (CClientExoApp::GetMinigame 0x007400A0):
//    0x0051C9AB  mov ecx,[0xA1B4A4]; mov edx,[ecx+4]; ...; mov ecx,edx; call 0x007400A0   (CClientExoApp = AppManager+4)
//    0x007400A0  GetMinigame: thiscall, no stack args, plain ret: call 0x0073F430; if(module) call 0x007FAE30
//    0x0073F430  GetModule: ecx=[this+4] (CClientExoAppInternal) -> 0x00726F80: return [ecx+0x18] (CSWCModule*)
//    0x007FAE30  CSWCModule::GetAreaField268: area=[this+0x48]; return area ? [area+0x268] : 0  (CSWMiniGame*)
//    0x008392A6  CSWMiniGame::CSWMiniGame stores vtable 0x009A34E8 at +0
//    0x0083C5CB  CSWMiniGame::SetGameType stores 1 (swoop) or 2 (turret) at +0x80 (other values refused)
//  CSWCArea::LoadArea (0x007A2FB0) allocates the 0x11C-byte mini-game only for areas whose message flags one, so a
//  non-null +0x268 with that vtable is an ARE MiniGame area (107PER turret, the swoop tracks, ...). A stray pointer
//  (wrong vtable) or a fault reads as "no mini-game": the manifest's status=MINIGAME rows stay the second line.
#include <cstdint>
namespace kja_modcov_native {
inline uint32_t faults = 0;
inline int minigame() {
    __try {
        const uintptr_t manager = *reinterpret_cast<const uintptr_t*>(0xa1b4a4);
        if (!manager) return 0;
        const uintptr_t client = *reinterpret_cast<const uintptr_t*>(manager + 4);
        if (!client) return 0;
        const uintptr_t internal = *reinterpret_cast<const uintptr_t*>(client + 4);
        if (!internal) return 0;
        const uintptr_t module = *reinterpret_cast<const uintptr_t*>(internal + 0x18);
        if (!module) return 0;
        const uintptr_t area = *reinterpret_cast<const uintptr_t*>(module + 0x48);
        if (!area) return 0;
        const uintptr_t game = *reinterpret_cast<const uintptr_t*>(area + 0x268);
        if (!game) return 0;
        if (*reinterpret_cast<const uint32_t*>(game) != 0x009a34e8u) return 0;
        const uint32_t type = *reinterpret_cast<const uint32_t*>(game + 0x80);
        return type == 1u || type == 2u ? int(type) : 3;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++faults;
        return 0;
    }
}
}
