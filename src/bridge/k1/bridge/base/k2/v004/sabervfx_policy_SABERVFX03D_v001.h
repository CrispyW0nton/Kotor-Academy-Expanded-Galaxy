#pragma once
#include <cstdint>
namespace kja_sabervfx03d {
constexpr uint32_t request_flag = 0x02000000u, grain_flag = 0x04000000u, tag = 0x5ab40000u;
// PlayPositionalOneShot's volume byte reaches SetVolume; constructor default=127.
constexpr unsigned sound_volume(double gain) {
    return gain <= 0 ? 0 : gain >= 2 ? 254 : unsigned(gain * 127. + .5) < 1 ? 1 : unsigned(gain * 127. + .5);
}
enum Kind : unsigned { stock = 1, slow = 2, fast = 3, clash = 4, deflect = 5 };
constexpr bool tagged(uint32_t word) {
    return (word & 0xffff0000u) == tag;
}
constexpr unsigned light_life_ms = 80, light_capacity = 4;
constexpr unsigned light_spacing_ms = (light_life_ms + light_capacity - 1) / light_capacity;
constexpr bool spaced(uint64_t last, uint64_t now, unsigned gap) {
    return !last || (now >= last && now - last >= gap);
}
constexpr unsigned crossing(double previous, double speed) {
    return speed >= 6. && previous < 6. ? fast : speed >= 2. && previous < 2. ? slow : 0;
}
constexpr bool stock_clear(int age) {
    return age > 120;
}
// One admission per real attack episode, plus the independent 180 ms clock.
struct GrainGate {
    uint64_t last = 0;
    bool used = false;
    constexpr void attack() { used = false; }
    constexpr bool admit(unsigned kind, uint64_t now, int stock_age) {
        if (used || (kind != slow && kind != fast) || !stock_clear(stock_age) || !spaced(last, now, 180)) return false;
        used = true;
        last = now;
        return true;
    }
};
constexpr unsigned family(unsigned color) {
    return color == 1                  ? 3
           : color == 2 || color == 10 ? 6
           : color == 3                ? 2
           : color == 4 || color == 9  ? 1
           : color == 6                ? 4
           : color == 7                ? 7
           : color == 8                ? 5
                                       : 0;
}
constexpr const char* families[8] = {"blue", "green", "yellow", "red", "violet", "silver", "orange", "cyan"};
constexpr float rgb[8][3] = {{.15f, .45f, 1.f}, {.1f, 1.f, .2f},  {1.f, .9f, .1f},  {1.f, .08f, .04f},
                             {.65f, .15f, 1.f}, {.85f, .9f, 1.f}, {1.f, .4f, .05f}, {.2f, 1.f, 1.f}};
}
