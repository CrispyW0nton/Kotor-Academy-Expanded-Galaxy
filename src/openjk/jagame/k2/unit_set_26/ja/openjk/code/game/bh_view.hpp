#pragma once
#include "bh_gear.hpp"
namespace bhgear {
struct GearView {
    Gear selected=Gear::none, belt=Gear::none, left=Gear::none, right=Gear::none;
    Resources resources;
    unsigned learnedAndWorn=0;
    bool menu=false, thrust=false;
};
using ViewReader=bool(*)(int,GearView&);
inline ViewReader& viewReader(){static ViewReader reader=nullptr;return reader;}
inline bool readView(int entity,GearView& view){return viewReader() && viewReader()(entity,view);}
}
