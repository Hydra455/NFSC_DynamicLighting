#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include "DaylightMath.h"
#include "NativeFlares.h"

namespace NativeWorldClock {
inline const volatile uint32_t* ticks=nullptr;
inline bool installed=false;
struct Sampler {
    uint32_t previous=0;
    bool ready=false;
    uint32_t Sample(){
        if(!ticks){ready=false;return 0;}
        const uint32_t now=*ticks;
        const uint32_t delta=ready?DaylightMath::WorldDelta(previous,now):0u;
        previous=now;ready=true;
        return delta;
    }
};
inline void Install(){
    auto* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));if(!base)return;
    auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return;
    auto* nt=reinterpret_cast<const IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386)return;
    const auto size=nt->OptionalHeader.SizeOfImage;
    constexpr uint32_t site=0x2a265a, counter=0x662f04;
    const BYTE signature[]{0x8b,0x0d,0x04,0x2f,0xa6,0x00,0x89,0x04,0x24,0xdb,0x04,0x24,0x03,0xc8,0x89,0x0d,0x04,0x2f,0xa6,0x00,0xa3,0xf4,0x96,0xa9,0x00,0xd8,0x0d,0x14,0xbc,0x9c,0x00,0x89,0x0d,0x00,0x2f,0xa6,0x00};
    if(reinterpret_cast<uintptr_t>(base)!=0x400000||size<counter+4||size<site+sizeof(signature)||
       memcmp(base+site,signature,sizeof(signature)))return;
    float period=0.f;memcpy(&period,base+0x5cbc14,4);
    if(std::abs(period-1.f/60.f)>.000001f)return;
    ticks=reinterpret_cast<const volatile uint32_t*>(base+counter);installed=true;
}
}
