#pragma once
#include <stddef.h>
#include <string.h>
namespace k1outfit_name {
constexpr size_t max_name = 4096;
inline size_t format(const char* input, char (&out)[max_name + 8]) {
    if (!input) return 0;
    const size_t n = strnlen(input, max_name + 1);
    if (!n || n > max_name) return 0;
    for (size_t i = 0; i < n; ++i)
        if (static_cast<unsigned char>(input[i]) < 32) return 0;
    memcpy(out, input, n);
    memcpy(out + n, " Outfit", 8);
    return n + 7;
}
}
