#pragma once
#include <windows.h>
#include "switch06_core_v001.h"
namespace switch06 {
struct BridgePorts {
    std::uint32_t bytes = sizeof(BridgePorts), version = abi, guard_abi = 1;
    std::uint32_t(__stdcall* sample)() = nullptr;
    BOOL(__stdcall* peer_absent)() = nullptr;
    // EXP2/3 ports remain null until the exact existing peer/mapping owner is bound.
    BOOL(__stdcall* quiesce_peer)() = nullptr;
    BOOL(__stdcall* resume_peer)(std::uint64_t) = nullptr;
    BOOL(__stdcall* select_own_tab)() = nullptr;
    BOOL(__stdcall* own_tab)() = nullptr;
    BOOL(__stdcall* action)(Action) = nullptr;
    BOOL(__stdcall* restart)(Action) = nullptr;
};
using RegisterBridge = BOOL(__stdcall*)(const BridgePorts*);
using BridgeEnabled = BOOL(__stdcall*)();
using SubmitOffer = BOOL(__stdcall*)(std::uint32_t, std::uint32_t, Action, std::uint32_t);
}
