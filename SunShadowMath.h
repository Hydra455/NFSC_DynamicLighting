#pragma once
#include <algorithm>
#include <cmath>
namespace SunShadowMath {
inline bool Position(const float* native,const float* sun,float weight,float* result){
    if(!native||!sun||!result||!std::isfinite(weight)||weight<=0.f)return false;
    float nativeLength=0.f,sunLength=0.f;
    for(unsigned i=0;i<3;++i){
        if(!std::isfinite(native[i])||!std::isfinite(sun[i]))return false;
        nativeLength+=native[i]*native[i];sunLength+=sun[i]*sun[i];
    }
    nativeLength=std::sqrt(nativeLength);sunLength=std::sqrt(sunLength);
    // The verified native celestial position uses a 100,000-world-unit radius.
    if(nativeLength<50000.f||nativeLength>150000.f||sunLength<.9f||sunLength>1.1f)return false;
    const float t=std::clamp(weight,0.f,1.f);
    float a[3]{},b[3]{};
    for(unsigned i=0;i<3;++i){a[i]=native[i]/nativeLength;b[i]=sun[i]/sunLength;}
    const float dot=std::clamp(a[0]*b[0]+a[1]*b[1]+a[2]*b[2],-1.f,1.f);
    if(dot<-.999f){
        // Opposite directions have no unique shortest arc. Rotate through the
        // upper hemisphere instead of allowing the sun position to collapse.
        const float ref[3]{0.f,0.f,1.f};
        const float axisDot=a[2];
        float tangent[3]{ref[0]-axisDot*a[0],ref[1]-axisDot*a[1],ref[2]-axisDot*a[2]};
        float l=std::sqrt(tangent[0]*tangent[0]+tangent[1]*tangent[1]+tangent[2]*tangent[2]);
        if(l<.001f){tangent[0]=1.f;tangent[1]=0.f;tangent[2]=0.f;l=1.f;}
        constexpr float pi=3.14159265358979323846f;
        // Two arcs through a stable perpendicular midpoint, so endpoint b
        // is exact even when the directions are nearly antiparallel.
        const float u=t<=.5f?t*2.f:(t-.5f)*2.f;
        const float c=std::cos(u*pi*.5f),s=std::sin(u*pi*.5f);
        for(unsigned i=0;i<3;++i)result[i]=nativeLength*(t<=.5f?a[i]*c+tangent[i]/l*s:tangent[i]/l*c+b[i]*s);
    }else if(dot>.999f){
        for(unsigned i=0;i<3;++i)result[i]=nativeLength*(a[i]+(b[i]-a[i])*t);
    }else{
        const float angle=std::acos(dot),denom=std::sin(angle);
        for(unsigned i=0;i<3;++i)result[i]=nativeLength*(a[i]*std::sin((1.f-t)*angle)+b[i]*std::sin(t*angle))/denom;
    }
    return true;
}
}
