#pragma once
#include <windows.h>
#include <array>
#include <cstring>
#include "RearLightMath.h"

namespace NativeRearLighting {
struct Light {
    uint32_t hash=0;uint8_t type=2,unknown[2]{},enabled=1;
    uint32_t unused=0,color=0;
    float pos[3]{},radius=0;
    uint8_t reserved[0x40]{};
};
static_assert(sizeof(Light)==0x60);
struct Sample {Light light;uintptr_t marker=0;float gain=0;};
inline constexpr unsigned Capacity=32;
inline std::array<Sample,Capacity> current{},previous{};
inline unsigned count=0,previousCount=0,captured=0,added=0;
inline bool enabled=true,installed=false;
inline bool runtimeAllowed=true;
inline float brakeGain=.65f,reverseGain=.85f,brakeRadius=5.f,reverseRadius=7.f;
using Query=int (__cdecl*)(void*,const float*);
inline Query original=nullptr;
inline void Observe(const void* flare,const void* matrix,uint32_t hash,float strength,int reflection,int type){
    if(!runtimeAllowed||!enabled||!installed||!flare||!matrix||reflection||type)return;
    int kind=RearLightMath::Marker(hash);float a=RearLightMath::Activation(kind,strength);
    if(a<=0.f)return;
    float local[3],m[16],p[3];memcpy(local,static_cast<const BYTE*>(flare)+0x10,sizeof(local));memcpy(m,matrix,sizeof(m));
    if(!RearLightMath::Position(local,m,p))return;
    float gain=a*(kind==3?reverseGain:brakeGain);if(gain<=0.f)return;
    uintptr_t key=reinterpret_cast<uintptr_t>(flare);
    unsigned index=count;
    for(unsigned i=0;i<count;++i)if(current[i].marker==key&&RearLightMath::Weight(current[i].light.pos,p,1.f)>0.f){index=i;break;}
    if(index==count){if(count==Capacity)return;++count;}
    auto& s=current[index];s.marker=key;s.gain=gain;s.light.hash=hash;
    s.light.color=kind==3?0x00e8f4ffu:0x001010ffu;
    s.light.radius=kind==3?reverseRadius:brakeRadius;memcpy(s.light.pos,p,sizeof(p));++captured;
}
inline void Present(){previous=current;previousCount=runtimeAllowed&&enabled?count:0;count=0;}
inline int __cdecl QueryLights(void* output,const float* pos){
    int n=original(output,pos);
    if(!runtimeAllowed||!enabled||!output||!pos||n<0||n>=15||!previousCount)return n;
    auto* bytes=static_cast<BYTE*>(output);
    // Leave all original candidates in their existing order and reserve native slots.
    int chosen[2]{-1,-1};float scores[2]{};
    for(unsigned i=0;i<previousCount;++i){
        auto& s=previous[i];float score=s.gain*RearLightMath::Weight(s.light.pos,pos,s.light.radius);
        if(score>scores[0]){scores[1]=scores[0];chosen[1]=chosen[0];scores[0]=score;chosen[0]=int(i);}
        else if(score>scores[1]){scores[1]=score;chosen[1]=int(i);}
    }
    for(int i=0;i<2&&n<15;++i){if(chosen[i]<0||scores[i]<.01f)break;
        auto* light=&previous[chosen[i]].light;
        memcpy(bytes+n*4,&light,4);memcpy(bytes+0x60+n*4,&scores[i],4);++n;++added;
    }
    return n;
}
}
