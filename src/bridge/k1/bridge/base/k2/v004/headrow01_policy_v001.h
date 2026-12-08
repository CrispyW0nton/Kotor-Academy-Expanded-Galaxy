#pragma once
#include <cstdint>
namespace kja_headrow01 {
constexpr int target_rows = 1024, target_max_row = target_rows - 1, legacy_max_row = 254;
inline bool enabled = false; // Startup only; native guard must install before enabling.
// CHARGEN09 clones explicit hf6ah body-cell rules; no preview row arithmetic.
inline unsigned body_cell_row(bool, unsigned row) {
    return row;
}
// DuplicateHeadAppearance has only a byte channel. Retain the old target when there is no lossless byte representation.
// FF means the target's own head; converting an extended source to FF would silently choose a different head.
inline bool duplicate_representable(bool extension, int row) {
    return !extension || row == -1 || (row >= 0 && row <= legacy_max_row);
}
inline uint8_t duplicate_byte(bool extension, int row, uint8_t previous) {
    return duplicate_representable(extension, row) ? uint8_t(row) : previous;
}
}
