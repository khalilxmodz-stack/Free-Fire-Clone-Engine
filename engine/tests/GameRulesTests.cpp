#include "GameRules.hpp"
#include <cmath>
#include <iostream>

static bool Check(bool condition,const char* description) {
    if(!condition) std::cerr << "FAIL: " << description << "\n";
    return condition;
}

int main() {
    ff::SafeZone zone(40.0f,12.0f,5.0f,2.0f);
    bool ok=true;
    ok &= Check(std::fabs(zone.Radius()-40.0f)<0.001f,"initial radius");
    ok &= Check(zone.Contains(0.0f,0.0f),"center is inside zone");
    ok &= Check(zone.Contains(39.0f,0.0f),"point within radius");
    ok &= Check(!zone.Contains(41.0f,0.0f),"point outside radius");
    ok &= Check(zone.DamagePerSecond(0.0f,0.0f)==0.0f,"no damage inside zone");
    ok &= Check(zone.DamagePerSecond(41.0f,0.0f)>0.0f,"damage outside zone");

    for(int i=0;i<5;++i) zone.Update(1.0f);
    ok &= Check(std::fabs(zone.Radius()-40.0f)<0.001f,"zone waits for configured delay");
    zone.Update(1.0f);
    ok &= Check(zone.Radius()<40.0f,"zone starts shrinking after delay");
    for(int i=0;i<1000;++i) zone.Update(1.0f);
    ok &= Check(zone.Radius()>=12.0f && zone.Radius()<12.001f,"zone never shrinks below final radius");

    if(!ok) return 1;
    std::cout << "Safe-zone rules: PASS\n";
    return 0;
}
