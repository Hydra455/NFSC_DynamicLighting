#pragma once
#include <algorithm>
#include <cmath>
namespace W2CVehicleFill {
// The verified car shader declares ten float4 harmonic coefficients.
// Blend only RGB toward a stable ambient term; leave packed W values alone.
inline bool Blend(float (&values)[40],float ambient,float amount){
    if(!std::isfinite(ambient)||!std::isfinite(amount)||amount<=0.f)return false;
    for(float x:values)if(!std::isfinite(x))return false;
    amount=std::clamp(amount,0.f,1.f);
    for(unsigned n=0;n<10;++n)for(unsigned c=0;c<3;++c){
        float target=n==0?ambient:0.f;
        values[n*4+c]+=(target-values[n*4+c])*amount;
    }
    return true;
}
}
