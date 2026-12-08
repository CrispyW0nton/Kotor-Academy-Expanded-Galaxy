#pragma once
#include <algorithm>
#include <cmath>

namespace kja_dominion_camera {

struct Anchor {
    float offset[3]{};
    bool ready=false;

    // All row-32 members use the same camera origin, angles and tier distance.
    // Each member captures its own offset from that point after its own lift.
    static void point(const float player[3], float yaw, float pitch, float distance, float out[3]) {
        constexpr float radians=0.0174532925199433f;
        const float y=yaw*radians, p=pitch*radians;
        const float reach=std::clamp(distance,128.f,256.f);
        const float along=std::cos(p)*reach;
        out[0]=player[0]+std::cos(y)*along;
        out[1]=player[1]+std::sin(y)*along;
        out[2]=player[2]-std::sin(p)*reach;
    }

    void capture(const float head[3],const float player[3],float yaw,float pitch,float distance) {
        float reference[3];
        point(player,yaw,pitch,distance,reference);
        for(int k=0;k<3;++k)offset[k]=head[k]-reference[k];
        ready=true;
    }

    void aim(const float player[3],float yaw,float pitch,float distance,float out[3]) const {
        point(player,yaw,pitch,distance,out);
        for(int k=0;k<3;++k)out[k]+=offset[k];
    }
};

} // namespace kja_dominion_camera
