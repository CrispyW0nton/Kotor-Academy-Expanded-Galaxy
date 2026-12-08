#pragma once
#include <windows.h>
#include <cstdint>
namespace kja_engine13s_native {
inline bool enabled = false, held = false;
inline DWORD thread = 0;
inline bool (*on_hide)(const uint32_t*) = nullptr;
// Only our retained presentation panel is excluded, after K2's own loading flag clears. All real loading, scene, pause,
// fault and other GUI gates remain. Called inside scripted_DLG01's existing SEH read on the game thread.
inline bool presentation_only(uintptr_t ci, uintptr_t panel) {
    return enabled && held && GetCurrentThreadId() == thread && *reinterpret_cast<const uint32_t*>(ci + 0x288) == 0 &&
           panel == *reinterpret_cast<const uintptr_t*>(ci + 0x278);
}
}
