#include "../SunShadowMath.h"
#include "../DaylightMath.h"
#include <cassert>
#include <iostream>
int main(){
    const float native[]{100000.f,0.f,0.f,1.f},sun[]{0.f,1.f,0.f};
    float result[3]{};
    assert(!SunShadowMath::Position(native,sun,0.f,result));
    assert(SunShadowMath::Position(native,sun,.5f,result));
    assert(std::abs(result[0]-70710.68f)<.1f&&std::abs(result[1]-70710.68f)<.1f);
    assert(SunShadowMath::Position(native,sun,1.f,result));
    assert(std::abs(result[0])<.1f&&std::abs(result[1]-100000.f)<.1f);
    const float opposite[]{-1.f,0.f,0.f},invalid[]{0.f,0.f,0.f};
    assert(SunShadowMath::Position(native,opposite,.5f,result));
    assert(result[2]>99999.f);
    assert(SunShadowMath::Position(native,opposite,1.f,result));
    assert(std::abs(result[0]+100000.f)<.1f);
    assert(!SunShadowMath::Position(invalid,sun,1.f,result));
    float color[]{.8f,.2f,.4f,.9f};
    DaylightMath::ScaleVehicleRGB(color,.7f,1.f);
    assert(std::abs(color[0]-.56f)<.00001f&&std::abs(color[1]-.14f)<.00001f&&color[3]==.9f);
    std::cout<<"Verified shadow direction transitions and material RGB preservation\n";
}
