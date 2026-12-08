#pragma once
#include <windows.h>
#include "switch06_core_v001.h"
namespace switch06 {
#pragma pack(push, 1)
struct VisibleProof {
    std::uint32_t magic_value = magic, version = abi, bytes = sizeof(VisibleProof);
    volatile LONG sequence = 0;
    IdWire self{};
    std::uint64_t at_ms = 0;
    std::uint32_t safety = 0, ui_thread = 0;
};
#pragma pack(pop)
static_assert(sizeof(VisibleProof) == 44, "visible proof ABI");
}
