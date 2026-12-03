#pragma once
namespace kja_playfix_scene {

constexpr bool repair_approach(bool detached_visit, bool settled) {
    return !detached_visit || settled;
}

}
