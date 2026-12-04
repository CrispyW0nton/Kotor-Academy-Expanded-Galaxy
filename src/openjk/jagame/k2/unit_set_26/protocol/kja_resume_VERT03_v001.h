// Pure JA execution policy. No wire layout or version changes.
#pragma once
namespace kja_resume {
struct Mode {bool live,follow,frozen;};
inline Mode execution(bool live,bool follow,bool moving,bool hold,bool main_fresh){
    if(!main_fresh)return {false,false,true};
    if(moving){follow=false;live=true;}
    // Following creates the acknowledgement. A stale/refused sidecar cannot
    // prohibit it while the fresh native main block still owns the player.
    if(hold&&!follow)live=false;
    return {live,follow,follow||!live};
}
}
