#pragma once
#include <cstdint>

namespace slamheld242 {
constexpr uint32_t FloorSample = 0x32484d53u;
enum Phase : unsigned {
    Start = 30,
    Release = 31,
    Cancel = 32,
    Floor = 33,
    Impact = 34,
    LiftPose = 35,
    HoldPose = 36,
    FlailPose = 37,
    DropPose = 38,
    DownPose = 39,
    GetUpPose = 40
};

constexpr bool row(unsigned spell) {
    return spell == 310 || spell == 311;
}
constexpr unsigned ticket(uint32_t cast) {
    return cast ? 1 + cast % 100 : 0;
}
constexpr unsigned marker(uint32_t cast, unsigned spell) {
    return ticket(cast) * 64 + 49 + (spell == 311);
}
constexpr bool marker_value(unsigned value) {
    return value / 64 > 0 && value / 64 <= 100 && (value % 64 == 49 || value % 64 == 50);
}

struct Cast {
    enum Step { Idle, AwaitMarker, Held, Released, Contact, Settled };
    Step step = Idle;
    bool released = false;

    void accepted() {
        step = AwaitMarker;
        released = false;
    }
    void interrupt() { *this = {}; }
    void up() {
        if (step == AwaitMarker || step == Held) released = true;
    }

    bool start() {
        if (step != AwaitMarker) return false;
        step = Held;
        return true;
    }

    bool drop() {
        if (step != Held || !released) return false;
        step = Released;
        return true;
    }

    bool floor() {
        if (step != Released) return false;
        step = Contact;
        return true;
    }

    bool settle() {
        if (step != Contact) return false;
        step = Settled;
        return true;
    }
};

constexpr bool support(bool startsolid, bool allsolid, float fraction, float up, bool solid) {
    return !startsolid && !allsolid && fraction >= 0.f && fraction < 1.f && up >= .65f && solid;
}
}
