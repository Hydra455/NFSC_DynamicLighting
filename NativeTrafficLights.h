#pragma once
#include "NativeFlares.h"
namespace NativeTrafficLights {
using Tick=void (__thiscall*)(void*);
inline Tick original=nullptr;
inline bool installed=false;
inline unsigned updates=0,masked=0;
inline uint32_t DayFlags(uint32_t flags,bool off){return off?flags&~3u:flags;}
inline void __fastcall UpdateRenderInfo(void* car,void*){
    // This is the copy in CarRenderInfo, freshly populated from the vehicle's
    // original render state on each update. Do not edit the simulation flags.
    if(car){
        ++updates;
        const bool off=NativeFlares::headWeight.load(std::memory_order_relaxed)<=0.f&&
            (!NativeFlares::nativeHeadlightsOn||!*NativeFlares::nativeHeadlightsOn);
        auto* flags=reinterpret_cast<uint32_t*>(static_cast<BYTE*>(car)+0x30c0);
        const auto next=DayFlags(*flags,off);
        if(next!=*flags){*flags=next;++masked;}
    }
    original(car);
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
    if(!text||size<128)return;
    const int pattern[]{0x8b,0x97,0xa0,0,0,0,0x89,0x95,0xc0,0x30,0,0,
        0x8b,0x87,0xa4,0,0,0,0x89,0x85,0xc4,0x30,0,0,
        0x8a,0x8f,0xb4,0,0,0,0x88,0x8d,0x58,0x32,0,0,0x8b,0xcd,0xe8,-1,-1,-1,-1,
        0x0f,0xb6,0x97,0xb5,0,0,0};
    auto* match=NativeFlares::FindUnique(text,size,pattern,sizeof(pattern)/sizeof(*pattern));
    if(!match)return;
    auto* call=match+38;
    if(*call!=0xe8)return;
    int32_t d=0;memcpy(&d,call+1,4);auto* target=call+5+d;
    const auto a=reinterpret_cast<uintptr_t>(target),b=reinterpret_cast<uintptr_t>(text);
    const BYTE start[]{0x8a,0x81,0x58,0x32,0,0,0x84,0xc0,0x74,0x2e};
    if(a<b||a-b>size-sizeof(start)||memcmp(target,start,sizeof(start)))return;
    // Independent check: the native headlight query reads precisely bits 0/1.
    const int query[]{0x8b,0x41,0x40,0x85,0xc0,0x74,0x17,0x8b,0x80,0xc0,0x30,0,0,0xa8,1,0x74,0x0a,0xa8,2,0x74,6,0xb8,1,0,0,0,0xc3};
    if(!NativeFlares::FindUnique(text,size,query,sizeof(query)/sizeof(*query)))return;
    DWORD old=0,ignored=0;
    if(!VirtualProtect(call+1,4,PAGE_EXECUTE_READWRITE,&old))return;
    original=reinterpret_cast<Tick>(target);
    const uint32_t relative=static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&UpdateRenderInfo)-reinterpret_cast<uintptr_t>(call+5));
    memcpy(call+1,&relative,4);FlushInstructionCache(GetCurrentProcess(),call,5);VirtualProtect(call+1,4,old,&ignored);
    installed=true;
}
}
