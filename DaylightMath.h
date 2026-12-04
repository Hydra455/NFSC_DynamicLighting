#pragma once
#include <algorithm>
#include <cmath>
#include <array>
#include <cstdint>

namespace DaylightMath {
inline constexpr float PresetHours[]{0.f,6.5f,9.f,15.f,18.5f};
inline float PresetHour(unsigned index){return index<5?PresetHours[index]:0.f;}
inline float CyclePreset(float hour,bool next){
    if(!std::isfinite(hour))hour=0.f;
    hour=std::fmod(hour,24.f);
    if(hour<0.f)hour+=24.f;
    if(next){
        for(float preset:PresetHours)if(preset>hour)return preset;
        return PresetHours[0];
    }
    for(int i=4;i>=0;--i)if(PresetHours[i]<hour)return PresetHours[i];
    return PresetHours[4];
}
inline float Factor(float hour) {
    if(!std::isfinite(hour))return 0.f;
    hour=std::clamp(hour,0.f,24.f);
    if(hour<5.f||hour>=20.f)return 0.f;
    if(hour<8.f)return (hour-5.f)/3.f;
    if(hour<=17.f)return 1.f;
    return (20.f-hour)/3.f;
}
inline float Mix(float native,float day,float weight) {
    return native+(day-native)*std::clamp(weight,0.f,1.f);
}
inline void ScaleVehicleRGB(float (&rgba)[4],float strength,float weight){
    const float scale=Mix(1.f,std::clamp(strength,0.f,2.f),weight);
    for(unsigned i=0;i<3;++i)rgba[i]*=scale;
}
inline void DayVehicleRGB(float (&rgba)[4],float strength,float lift,float weight){
    const float peak=std::max({rgba[0],rgba[1],rgba[2]});
    if(!std::isfinite(peak)||peak<=0.f||weight<=0.f)return;
    const float curved=peak<1.f?Mix(peak,std::sqrt(peak),std::clamp(lift,0.f,1.f)):peak;
    const float scale=Mix(1.f,std::min(3.f,curved/peak*std::clamp(strength,0.f,2.f)),weight);
    for(unsigned i=0;i<3;++i)rgba[i]*=scale;
}
inline void GameplayAmbient(float (&rgba)[4],float target,float weight){
    if(target<=0.f||weight<=0.f)return;
    const float peak=std::max({rgba[0],rgba[1],rgba[2]});
    const float lift=std::clamp(target-peak,0.f,target)*std::clamp(weight,0.f,1.f);
    for(unsigned i=0;i<3;++i)rgba[i]+=lift;
}
inline float WrapHour(float hour){
    if(!std::isfinite(hour))return 0.f;
    hour=std::fmod(hour,24.f);return hour<0.f?hour+24.f:hour;
}
inline uint32_t WorldDelta(uint32_t previous,uint32_t now){
    const uint32_t delta=now-previous;
    return delta<=120?delta:0u;
}
inline constexpr double WorldTicksPerHour=60.*3600.;
struct Clock {
    double hour=12.,configured=12.;
    unsigned revision=0;
    bool ready=false;
    bool Update(float request,unsigned edit,bool automatic,float rate,uint32_t ticks){
        const bool changed=!ready||configured!=request||revision!=edit;
        if(changed){hour=WrapHour(request);configured=request;revision=edit;ready=true;}
        else if(automatic&&rate>0.f&&ticks&&std::isfinite(rate)){
            hour=std::fmod(hour+static_cast<double>(ticks)*rate/WorldTicksPerHour,24.);
            if(24.-hour<1.e-9)hour=0.;
        }
        return changed;
    }
};
inline float Approach(float current,float target,float seconds,float dt){
    if(seconds<=0.f)return target;
    float step=std::max(0.f,dt)/seconds;
    return current+std::clamp(target-current,-step,step);
}
using Weights=std::array<float,5>;
inline Weights Blend(const Weights& a,const Weights& b,float t){
    Weights result{};
    for(unsigned i=0;i<5;++i)result[i]=Mix(a[i],b[i],t);
    return result;
}
inline Weights ProfileWeights(float hour){
    if(!std::isfinite(hour))hour=0.f;
    hour=std::fmod(hour,24.f);
    if(hour<0.f)hour+=24.f;
    constexpr float hours[]{5.f,6.5f,9.f,15.f,18.5f,20.f};
    constexpr unsigned indices[]{0,1,2,3,4,0};
    Weights w{};
    if(hour<=hours[0]||hour>=hours[5]){w[0]=1.f;return w;}
    for(unsigned i=0;i<5;++i)if(hour<=hours[i+1]){
        const float t=(hour-hours[i])/(hours[i+1]-hours[i]);
        w[indices[i]]=1.f-t;w[indices[i+1]]=t;return w;
    }
    w[0]=1.f;return w;
}
struct Transition {
    Weights from{1.f,0.f,0.f,0.f,0.f},current=from,target=from;
    float elapsed=0.f;
    void Reset(const Weights& w){from=current=target=w;elapsed=0.f;}
    void Update(const Weights& w,float seconds,float dt){
        if(w!=target){from=current;target=w;elapsed=0.f;}
        elapsed+=std::max(0.f,dt);
        current=Blend(from,target,seconds<=0.f?1.f:elapsed/seconds);
    }
    void Follow(const Weights& w,float seconds,float dt,bool jump){
        if(jump){from=current;elapsed=0.f;}
        target=w;elapsed+=std::max(0.f,dt);
        current=Blend(from,target,seconds<=0.f?1.f:elapsed/seconds);
    }
};
}
