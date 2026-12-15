#include "GameRules.hpp"
#include <algorithm>
#include <cmath>

namespace ff {
SafeZone::SafeZone(float startRadius, float finalRadius, float delaySeconds, float shrinkPerSecond)
    : radius_(std::max(0.1f,startRadius)),
      finalRadius_(std::max(0.1f,std::min(finalRadius,startRadius))),
      delaySeconds_(std::max(0.0f,delaySeconds)),
      shrinkPerSecond_(std::max(0.0f,shrinkPerSecond)) {}

void SafeZone::Update(float deltaSeconds) {
    const float dt=std::max(0.0f,std::min(deltaSeconds,1.0f));
    elapsed_ += dt;
    if (elapsed_ > delaySeconds_)
        radius_=std::max(finalRadius_,radius_-shrinkPerSecond_*dt);
}
bool SafeZone::Contains(float x,float z) const {
    const float dx=x-centerX_, dz=z-centerZ_;
    return dx*dx+dz*dz <= radius_*radius_;
}
float SafeZone::DamagePerSecond(float x,float z) const {
    return Contains(x,z) ? 0.0f : 5.0f;
}
}
