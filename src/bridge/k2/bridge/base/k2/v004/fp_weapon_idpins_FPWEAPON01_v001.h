#pragma once
#include <windows.h>
namespace fpvm01_idmap {
inline bool qualify() {
    __try {
        if (reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) != 0x400000) return false;
        if (std::memcmp(
                reinterpret_cast<const void*>(0x73fec0),
                "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\x08\x50\x8b\x4d\xfc\x8b\x49\x04\xe8\x8a\x82\x05\x00\x8b\xe5\x5d\xc2\x04\x00",
                28))
            return false;
        if (std::memcmp(
                reinterpret_cast<const void*>(0x798160),
                "\x55\x8b\xec\x51\x89\x4d\xfc\x81\x7d\x08\x00\x00\x00\x7f\x74\x0a\x8b\x45\x08\x0d\x00\x00\x00\x80\xeb\x03\x8b\x45\x08\x8b\xe5\x5d\xc2\x04\x00",
                35))
            return false;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
}
