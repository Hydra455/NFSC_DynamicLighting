#include "../RearLightMath.h"
#include <cassert>
#include <cstdio>
int main(){
    using namespace RearLightMath;
    assert(Marker(0x31a66786)==1&&Marker(0xbf700a79)==1);
    assert(Marker(0xa2a2fc7c)==2&&Marker(0x7a5b2f25)==3&&Marker(0x7adf7ef8)==3);
    assert(Marker(0x9db90133)==0&&Marker(0x1e4150b4)==0);
    assert(Activation(1,.5f)==0.f&&Activation(1,.75f)==.5f&&Activation(1,1.f)==1.f);
    assert(Activation(2,1.f)==1.f&&Activation(3,0.f)==0.f&&Activation(3,1.f)==1.f);
    float m[16]{0,1,0,0,-1,0,0,0,0,0,1,0,100,200,30,1},l[3]{2,3,1},p[3]{};
    assert(Position(l,m,p)&&p[0]==97&&p[1]==202&&p[2]==31);
    m[15]=0;assert(!Position(l,m,p));
    float q[3]{100,202,31};assert(std::abs(Weight(p,q,5.f)-.64f)<.0001f);
    assert(Weight(p,q,2.f)==0.f&&Weight(p,p,5.f)==1.f);
    puts("Rear marker, activation, transform and falloff checks passed");
}
