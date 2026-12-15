#include "GameRules.hpp"
#include <cassert>
#include <cmath>
#include <iostream>

int main() {
    ff::SafeZone zone(40.0f, 12.0f, 5.0f, 2.0f);
    assert(std::fabs(zone.Radius()-40.0f) < 0.001f);
    assert(zone.Contains(0.0f,0.0f));
    assert(zone.Contains(39.0f,0.0f));
    assert(!zone.Contains(41.0f,0.0f));
    assert(zone.DamagePerSecond(0.0f,0.0f)==0.0f);
    assert(zone.DamagePerSecond(41.0f,0.0f)>0.0f);
    for(int i=0;i<5;++i) zone.Update(1.0f);
    assert(std::fabs(zone.Radius()-40.0f) < 0.001f);
    zone.Update(1.0f);
    assert(zone.Radius()<40.0f);
    for(int i=0;i<1000;++i) zone.Update(1.0f);
    assert(zone.Radius()>=12.0f && zone.Radius()<12.001f);
    std::cout << "Safe-zone rules: PASS\n";
    return 0;
}
