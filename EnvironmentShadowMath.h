#pragma once
#include <array>
#include <cmath>
#include <algorithm>
#include "SolarLighting.h"

namespace EnvironmentShadowMath {
using Vec=std::array<float,3>;
inline float Dot(const Vec& a,const Vec& b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
inline Vec Cross(const Vec& a,const Vec& b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
inline bool Normalize(Vec& a){
    const float l=std::sqrt(Dot(a,a));if(!std::isfinite(l)||l<.0001f)return false;
    for(auto& c:a)c/=l;return true;
}
inline Vec StableSun(Vec sun,unsigned resolution){
    if(!resolution||!Normalize(sun))return sun;
    const float step=1.f/static_cast<float>(resolution);
    const float azimuth=std::round(std::atan2(sun[1],sun[0])/step)*step;
    const float elevation=std::clamp(std::round(std::asin(std::clamp(sun[2],-1.f,1.f))/step)*step,-1.5707963f,1.5707963f);
    const float horizontal=std::cos(elevation);
    return {horizontal*std::cos(azimuth),horizontal*std::sin(azimuth),std::sin(elevation)};
}
inline float DistanceSquared(const Vec& a,const Vec& b){
    Vec d{a[0]-b[0],a[1]-b[1],a[2]-b[2]};return Dot(d,d);
}
inline float Priority(const Vec& center,const Vec& object,float radius,bool retained){
    const float distance=std::max(0.f,std::sqrt(DistanceSquared(center,object))-radius);
    return distance*(retained?.80f:1.f);
}
inline float RetentionDistance(float extent){return extent*2.5f;}
inline bool Camera(const SolarLighting::Matrix& inv,Vec& center){
    const double w=inv[15];
    if(!std::isfinite(w)||std::abs(w)<1e-8)return false;
    for(unsigned j=0;j<3;++j){
        const double v=inv[4*j+3]/w;
        if(!std::isfinite(v)||std::abs(v)>1000000.)return false;
        center[j]=static_cast<float>(v);
    }
    return true;
}
// For a perspective view the camera is the homogeneous world point obtained
// by unprojecting clip direction (0,0,1,0), not a point on the near plane.
inline bool PerspectiveCamera(const SolarLighting::Matrix& inv,Vec& center){
    const double w=inv[14];if(!std::isfinite(w)||std::abs(w)<1e-10)return false;
    for(unsigned j=0;j<3;++j){const double v=inv[4*j+2]/w;if(!std::isfinite(v)||std::abs(v)>30000.)return false;center[j]=static_cast<float>(v);}
    return true;
}
inline bool VehicleWorld(const SolarLighting::Matrix& inverseVP,const float* wvp,float* world){
    for(unsigned i=0;i<4;++i)for(unsigned j=0;j<4;++j){double value=0.;for(unsigned k=0;k<4;++k)value+=inverseVP[i*4+k]*wvp[k*4+j];
        if(!std::isfinite(value))return false;world[i*4+j]=static_cast<float>(value);}
    if(std::abs(world[12])>.02f||std::abs(world[13])>.02f||std::abs(world[14])>.02f||std::abs(world[15]-1.f)>.02f)return false;
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j){float d=0;for(unsigned k=0;k<3;++k)d+=world[k*4+i]*world[k*4+j];if(std::abs(d-(i==j?1.f:0.f))>.04f)return false;}
    return true;
}
inline void LocalLight(const float* light,const float* world,float* result){
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<4;++j){float v=0;for(unsigned k=0;k<4;++k)v+=light[i*4+k]*world[k*4+j];result[i*4+j]=v;}
}
inline bool LightMatrix(const Vec& center,Vec sun,float extent,unsigned size,float (&m)[16]){
    if(!Normalize(sun)||sun[2]<=.025f||extent<=0.f||!size)return false;
    Vec forward{-sun[0],-sun[1],-sun[2]};
    Vec right=Cross(Vec{0.f,0.f,1.f},forward);
    if(!Normalize(right))right={1.f,0.f,0.f};
    Vec up=Cross(forward,right);if(!Normalize(up))return false;
    const float texel=2.f*extent/size;
    const float x=std::round(Dot(center,right)/texel)*texel;
    const float y=std::round(Dot(center,up)/texel)*texel;
    const float z=Dot(center,forward),depth=extent*3.f;
    for(unsigned j=0;j<3;++j){m[j]=right[j]/extent;m[4+j]=up[j]/extent;m[8+j]=forward[j]/depth;m[12+j]=0.f;}
    m[3]=-x/extent;m[7]=-y/extent;m[11]=.5f-z/depth;m[15]=1.f;
    for(auto c:m)if(!std::isfinite(c))return false;
    return true;
}
}
