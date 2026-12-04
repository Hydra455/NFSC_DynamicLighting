#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
namespace LampClock {
inline constexpr uint32_t DefaultWorldMask=0x5fc1e000u;
inline constexpr uint32_t HeadLeft=0x9db90133u,HeadRight=0xd09091c6u,HeadCentre=0x7a5bcf69u;
inline bool HeadMarker(uint32_t hash){return hash==HeadLeft||hash==HeadRight||hash==HeadCentre;}
inline bool LocalStaticLight(unsigned type){return type==2||type==3||type==5;}
// Carbon names the first dynamic vehicle light "<car>:HEADLIGHT".
inline bool DynamicHeadlight(const unsigned char* record){
    if(!record||record[4]!=5||record[5]!=2)return false;
    const char* name=reinterpret_cast<const char*>(record+0x3e);
    size_t n=0;while(n<34&&name[n])++n;
    constexpr char suffix[]=":HEADLIGHT";
    constexpr size_t length=sizeof(suffix)-1;
    return n<34&&n>length&&std::memcmp(name+n-length,suffix,length)==0;
}
inline bool WorldType(unsigned type,uint32_t mask){
    return type>=13&&type<32&&type!=21&&(mask&(uint32_t(1)<<type))!=0;
}
inline float Intensity(float day,float dayRemaining){
    return 1.f-std::clamp(day,0.f,1.f)*(1.f-std::clamp(dayRemaining,0.f,1.f));
}
}
