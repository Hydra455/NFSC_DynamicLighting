#pragma once
#include "NativeFlares.h"

namespace NativeProjectedHeadlights {
using IsOn=unsigned char (__thiscall*)(void*);
inline IsOn original=nullptr;
inline bool installed=false;
inline unsigned suppressed=0;
inline unsigned char __fastcall ProjectedIsOn(void* vehicle,void*){
    // Only the world projection slot selection is gated, never vehicle lamp state.
    if(NativeFlares::headWeight.load(std::memory_order_relaxed)<=0.f){++suppressed;return 0;}
    return original(vehicle);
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
    const int pattern[]{0x8b,0x3b,0x83,0x7f,0x24,0x02,0x7c,0x67,0x8a,0x4f,0x60,0x84,0xc9,0x75,0x60,0x8b,0xcf,0xe8,-1,-1,-1,-1,0x84,0xc0,0x74,0x4b,0x8b,0xcf,0xe8,-1,-1,-1,-1,0x85,0xc0};
    const int query[]{0x8b,0x41,0x40,0x85,0xc0,0x74,0x17,0x8b,0x80,0xc0,0x30,0,0,0xa8,1,0x74,0x0a,0xa8,2,0x74,6,0xb8,1,0,0,0,0xc3};
    auto* match=NativeFlares::FindUnique(text,size,pattern,sizeof(pattern)/sizeof(*pattern));
    auto* expected=NativeFlares::FindUnique(text,size,query,sizeof(query)/sizeof(*query));
    if(!match||!expected)return;
    auto* call=match+17;int32_t displacement=0;memcpy(&displacement,call+1,4);
    if(call+5+displacement!=expected)return;
    const BYTE clear[]{0x8b,0x54,0x9c,0x18,0x33,0xc0,0xb9,0x10,0,0,0,0x8d,0x7c,0x24,0x20,0xf3,0xab};
    if(size-static_cast<size_t>(match-text)<0xd0+sizeof(clear)||memcmp(match+0xd0,clear,sizeof(clear)))return;
    DWORD old=0,ignored=0;if(!VirtualProtect(call+1,4,PAGE_EXECUTE_READWRITE,&old))return;
    original=reinterpret_cast<IsOn>(expected);
    const uint32_t relative=static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&ProjectedIsOn)-reinterpret_cast<uintptr_t>(call+5));
    memcpy(call+1,&relative,4);FlushInstructionCache(GetCurrentProcess(),call,5);VirtualProtect(call+1,4,old,&ignored);
    installed=true;
}
}
