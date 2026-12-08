#pragma once
#include "../SWITCH06/switch06_bridge_api_v001.h"
#include "../SWITCH06/switch06_visible_v001.h"
#include "../SWITCH07/switch07_observation_v001.h"
#include "switch08_mapping_v007.h"
extern "C" std::uint32_t __stdcall switch06_observe_idle();
extern "C" BOOL __stdcall switch06_observe_peer_absent();
extern "C" BOOL __stdcall switch07_select_own_tab();
extern "C" BOOL __stdcall switch07_own_tab();
extern "C" BOOL __stdcall switch07_native_action(switch06::Action);
extern "C" BOOL __stdcall switch07_restart(switch06::Action);
namespace switch08_host {
bool frame();
bool quarantined();
bool peer_absent();
bool input_blocked();
bool offer(unsigned, unsigned, switch06::Action, std::uint32_t);
}
#pragma comment(linker, "/EXPORT:Switch06BridgeGuardAbi=_Switch06BridgeGuardAbi@0")
extern "C" DWORD __stdcall Switch06BridgeGuardAbi() {
    return 3;
}
#pragma comment(linker, "/EXPORT:Switch06VisibleProof=_Switch06VisibleProof,DATA")
extern "C" {
alignas(8) switch06::VisibleProof Switch06VisibleProof{};
}
inline void switch06_publish_visible() {
    auto& p = Switch06VisibleProof;
    static switch06::IdWire id{};
    if (!id.pid) {
        FILETIME a{}, b{}, c{}, d{};
        if (!GetProcessTimes(GetCurrentProcess(), &a, &b, &c, &d)) return;
        id = {GetCurrentProcessId(), (std::uint64_t(a.dwHighDateTime) << 32) | a.dwLowDateTime};
    }
    InterlockedIncrement(&p.sequence);
    MemoryBarrier();
    p.self = id;
    p.at_ms = GetTickCount64();
    p.safety = switch06_observe_idle();
    p.ui_thread = GetCurrentThreadId();
    MemoryBarrier();
    InterlockedIncrement(&p.sequence);
}
namespace switch06_host {
inline bool quarantined() {
    return switch08_host::quarantined();
}
inline bool frame_guard() {
    switch06_publish_visible();
    switch07_publish_frame();
    return switch08_host::frame();
}
inline bool offer(unsigned source, unsigned target, switch06::Action action) {
    return switch08_host::offer(source, target, action, switch06_observe_idle());
}
}
