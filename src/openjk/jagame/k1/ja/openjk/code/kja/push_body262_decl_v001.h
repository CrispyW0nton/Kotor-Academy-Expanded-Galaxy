#pragma once
#include <cstdint>

namespace body262 {
enum class PushBody { none, busy, landing, settled };
struct PushProof {
    PushBody state=PushBody::none;
    uint64_t effect=0;
};
}
