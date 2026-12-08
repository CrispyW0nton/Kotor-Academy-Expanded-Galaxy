#pragma once

// Shared by the compiled OpenJK frame tail and the detached trace replay.
namespace kja_mode159 {
template<class Publish, class Draw>
void finish(bool hiddenGameplay, Publish publish, Draw draw) {
    if (hiddenGameplay) {
        publish();
        draw(false);
    } else {
        draw(true);
        publish();
    }
}

inline bool hidden_gameplay(bool hidden, bool mapped, bool cinematic, bool screenshot, bool centerEye) {
    return hidden && mapped && !cinematic && !screenshot && centerEye;
}
} // namespace kja_mode159
