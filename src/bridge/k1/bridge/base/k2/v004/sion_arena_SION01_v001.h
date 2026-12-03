#pragma once
// Arena-only decision. Min1HP prevents death; this hook never resurrects a dead object.
namespace kja_sion01 {
enum class Floor { none, start, reviving };
inline Floor floor(bool arena, bool opted_in, bool busy, int hp) {
    if(!arena || !opted_in || hp <= 0) return Floor::none;
    if(busy) return Floor::reviving;
    return hp == 1 ? Floor::start : Floor::none;
}
template<class Release, class Revive>
bool handoff(Floor f, Release release, Revive revive) {
    if(f == Floor::none) return false;
    release(); // restore the native body BEFORE the retail action queue is created
    if(f == Floor::start) revive();
    return true;
}
}
