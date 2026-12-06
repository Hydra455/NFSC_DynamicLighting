#pragma once
#include <windows.h>
#include <atomic>
#include <cstring>
#include "NativeFlares.h"
#include "LampClock.h"

namespace NativeStreetLighting {
using Query=void (__cdecl*)(void*,void*,const void*,float,float,float);
inline Query original=nullptr;
inline std::atomic<float> level{1.f};
inline std::atomic<unsigned> suppressed{0},scaled{0};
inline bool installed=false;
inline bool dynamicInstalled=false;
inline Query dynamicOriginal=nullptr;
inline std::atomic<unsigned> headSuppressed{0},headScaled{0};
inline std::atomic<unsigned> staticCalls{0},dynamicCalls{0};
inline std::atomic<bool> observeQueries{false};
inline std::atomic<unsigned> staticTypes[256]{},dynamicTypes[256]{};
inline void __cdecl QueryDynamic(void* output,void* scratch,const void* light,float x,float y,float z){
    const float weight=NativeFlares::headWeight.load(std::memory_order_relaxed);
    if(weight<1.f&&light&&observeQueries.load(std::memory_order_relaxed)){++dynamicCalls;++dynamicTypes[static_cast<const BYTE*>(light)[4]];}
    if(weight>=1.f||!output||!scratch||!LampClock::DynamicHeadlight(static_cast<const BYTE*>(light))){
        dynamicOriginal(output,scratch,light,x,y,z);return;
    }
    if(weight<=0.f){++headSuppressed;return;}
    auto* state=static_cast<BYTE*>(scratch);auto* result=static_cast<BYTE*>(output);
    unsigned before=0,after=0;memcpy(&before,state+0xc8,4);
    dynamicOriginal(output,scratch,light,x,y,z);
    memcpy(&after,state+0xc8,4);
    if(before<24&&after==before+1){
        float factor=0.f;memcpy(&factor,result+0x60+before*4,4);
        factor*=weight;memcpy(result+0x60+before*4,&factor,4);++headScaled;
    }
}
inline void __cdecl QueryStatic(void* output,void* scratch,const void* light,float x,float y,float z){
    const float weight=level.load(std::memory_order_relaxed);
    if(weight<1.f&&light&&observeQueries.load(std::memory_order_relaxed)){++staticCalls;++staticTypes[static_cast<const BYTE*>(light)[4]];}
    if(weight>=1.f||!output||!scratch||!light||!LampClock::LocalStaticLight(static_cast<const BYTE*>(light)[4])){
        original(output,scratch,light,x,y,z);return;
    }
    if(weight<=0.f){++suppressed;return;}
    auto* state=static_cast<BYTE*>(scratch);
    auto* result=static_cast<BYTE*>(output);
    unsigned before=0,after=0;
    memcpy(&before,state+0xc8,4);
    original(output,scratch,light,x,y,z);
    memcpy(&after,state+0xc8,4);
    if(before<24&&after==before+1){
        float factor=0.f;memcpy(&factor,result+0x60+before*4,4);
        factor*=weight;memcpy(result+0x60+before*4,&factor,4);++scaled;
    }
}
inline void Install(){
    auto* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));if(!base)return;
    auto* dos=reinterpret_cast<IMAGE_DOS_HEADER*>(base);if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return;
    auto* nt=reinterpret_cast<IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386)return;
    auto* section=IMAGE_FIRST_SECTION(nt);
    BYTE* text=nullptr;size_t size=0;
    for(unsigned i=0;i<nt->FileHeader.NumberOfSections;++i)if(!memcmp(section[i].Name,".text",5)){
        text=base+section[i].VirtualAddress;size=section[i].Misc.VirtualSize;break;
    }
    if(!text)return;
    // Static spatial-tree light record: index * 0x60, unlike dynamic vehicle packs.
    const int pattern[]{0x8d,0x14,0x40,0xc1,0xe2,0x05,0x03,0xd1,0x8b,0x4d,0x08,0x52,0x8d,0x44,0x24,0x30,0x50,0x51,0xe8,-1,-1,-1,-1,0x83,0xc4,0x18,0x46,0x83,0xc3,0x02};
    auto* match=NativeFlares::FindUnique(text,size,pattern,sizeof(pattern)/sizeof(*pattern));
    if(!match)return;
    auto* call=match+18;int32_t displacement=0;memcpy(&displacement,call+1,4);
    auto* target=call+5+displacement;
    auto inside=[&](BYTE* p,size_t n){const auto a=reinterpret_cast<uintptr_t>(p),b=reinterpret_cast<uintptr_t>(text);return n<=size&&a>=b&&a-b<=size-n;};
    const BYTE entry[]{0x8b,0x4c,0x24,0x0c,0x8a,0x41,0x07,0x83,0xec,0x10,0x3c,0x01};
    const BYTE append[]{0x8b,0xb0,0xc8,0x00,0x00,0x00,0x83,0xfe,0x18};
    if(!inside(target,0x26d)||memcmp(target,entry,sizeof(entry))||memcmp(target+0x205,append,sizeof(append)))return;
    DWORD old=0,ignored=0;if(!VirtualProtect(call+1,4,PAGE_EXECUTE_READWRITE,&old))return;
    original=reinterpret_cast<Query>(target);
    const uint32_t relative=static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&QueryStatic)-reinterpret_cast<uintptr_t>(call+5));
    memcpy(call+1,&relative,4);FlushInstructionCache(GetCurrentProcess(),call,5);VirtualProtect(call+1,4,old,&ignored);
    installed=true;
    const int dynamicPattern[]{0x8d,0x46,0x08,0xeb,0x02,0x33,0xc0,0x8b,0x54,0x24,0x10,0x8b,0x4c,0x24,0x14,0x52,0x8b,0x54,0x24,0x1c,0x51,0x52,0x50,0x8d,0x44,0x24,0x30,0x50,0x57,0xe8,-1,-1,-1,-1,0x8b,0x36,0x83,0xc4,0x18};
    auto* dynamicMatch=NativeFlares::FindUnique(text,size,dynamicPattern,sizeof(dynamicPattern)/sizeof(*dynamicPattern));
    if(!dynamicMatch)return;
    auto* dynamicCall=dynamicMatch+29;int32_t dynamicDisp=0;memcpy(&dynamicDisp,dynamicCall+1,4);
    if(dynamicCall+5+dynamicDisp!=target)return;
    if(!VirtualProtect(dynamicCall+1,4,PAGE_EXECUTE_READWRITE,&old))return;
    dynamicOriginal=reinterpret_cast<Query>(target);
    const uint32_t dynamicRelative=static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&QueryDynamic)-reinterpret_cast<uintptr_t>(dynamicCall+5));
    memcpy(dynamicCall+1,&dynamicRelative,4);FlushInstructionCache(GetCurrentProcess(),dynamicCall,5);VirtualProtect(dynamicCall+1,4,old,&ignored);
    dynamicInstalled=true;
}
}
