#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace RearLightMath {
inline int Marker(uint32_t hash){
    switch(hash){
    case 0x31a66786u: case 0xbf700a79u: return 1;
    case 0xa2a2fc7cu: return 2;
    case 0x7a5b2f25u: case 0x7adf7ef8u: return 3;
    default:return 0;
    }
}
inline float Activation(int kind,float strength){
    if(!std::isfinite(strength))return 0.f;
    return std::clamp(kind==1?(strength-.5f)*2.f:kind==2||kind==3?strength:0.f,0.f,1.f);
}
inline bool Position(const float* local,const float* m,float* p){
    for(int i=0;i<16;++i)if(!std::isfinite(m[i]))return false;
    if(std::abs(m[3])>.05f||std::abs(m[7])>.05f||std::abs(m[11])>.05f||std::abs(m[15]-1.f)>.05f)return false;
    for(int i=0;i<3;++i){
        if(!std::isfinite(local[i])||std::abs(local[i])>30.f)return false;
        float n=m[i*4]*m[i*4]+m[i*4+1]*m[i*4+1]+m[i*4+2]*m[i*4+2];
        if(n<.8f||n>1.2f)return false;
    }
    for(int i=0;i<3;++i){p[i]=m[12+i]+local[0]*m[i]+local[1]*m[4+i]+local[2]*m[8+i];if(!std::isfinite(p[i]))return false;}
    return true;
}
inline float Weight(const float* p,const float* q,float radius){
    float d=0.f;for(int i=0;i<3;++i){float x=p[i]-q[i];d+=x*x;}
    return std::isfinite(d)&&radius>0.f?std::clamp(1.f-d/(radius*radius),0.f,1.f):0.f;
}
}
