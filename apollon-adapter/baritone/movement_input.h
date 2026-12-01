#pragma once
#include <cmath>
#include <algorithm>
namespace eclient_baritone_input {
struct Axes { float strafe=0, forward=0; bool jump=false, active=false; };
// Same camera-relative convention used by Fly2's input calculation.
inline Axes toward(float dx, float dz, float yawDegrees, bool jump, float strength) {
    const float length=std::sqrt(dx*dx+dz*dz);
    if(!std::isfinite(length) || !std::isfinite(yawDegrees) || length<.001f)return {};
    const float yaw=yawDegrees*.017453292519943295f;
    const float x=dx/length,z=dz/length,mag=std::clamp(strength,0.f,1.f);
    return {(x*std::cos(yaw)+z*std::sin(yaw))*mag,
            (-x*std::sin(yaw)+z*std::cos(yaw))*mag,jump,true};
}
}
