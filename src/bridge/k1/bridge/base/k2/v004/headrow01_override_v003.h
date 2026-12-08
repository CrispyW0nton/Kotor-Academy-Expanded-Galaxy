#pragma once
#include "headrow01_policy_v001.h"
namespace kja_headrow03 {
// A native CSWSScriptVarTable type-1 integer, not a pointer/OID side table. The name is private/versioned; its short
// length also avoids SetInt's journal path.
inline constexpr char key[] = "KJA_HR3";
constexpr int version = 0x03000000;
inline bool extended(int row) {
    return row >= 255 && row < kja_headrow01::target_rows;
}
inline int encode(int row) {
    return extended(row) ? version | row : 0;
}
inline int decode(int value) {
    const int row = value & 0xffff;
    return (value & ~0xffff) == version && extended(row) ? row : -1;
}
inline uint32_t server_id(uint32_t id) {
    return id == 0x7f000000 ? id : id & 0x7fffffffu;
}
enum class Result { replay, handled, refused };
// IO owns native GetInt/SetInt/Delete and the C4 update subscription. No state survives independently of the engine
// creature, so OID reuse cannot inherit it.
template <class IO> Result duplicate(bool enabled, IO& io, uintptr_t target, uintptr_t source, int native_row) {
    if (!enabled) return Result::replay;
    const int inherited = decode(io.read(source));
    const int row = extended(inherited) ? inherited : native_row;
    if (extended(row)) {
        if (!io.write(target, encode(row))) return Result::refused;
        io.byte(target, 255); // wire remains byte-wide; full row is read by C4's in-process client.
        io.refresh(target);   // also handles replace when FF -> FF produces no message delta.
        return Result::handled;
    }
    if (row != -1 && (row < 0 || row > 254)) return Result::refused;
    const bool had = decode(io.read(target)) >= 255;
    if (had && !io.clear(target)) return Result::refused;
    io.byte(target, uint8_t(row)); // exact native rows 0..254 and FF behavior.
    if (had) io.refresh(target);   // clear-to-FF also needs an explicit head update.
    return Result::handled;
}
}
