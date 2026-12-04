#pragma once
#include <windows.h>
#include <atomic>
#include <cstring>
#include "SunShadowMath.h"
#include "NativeFlares.h"
namespace NativeSunShadows {
// Scoped only to DrawAmbientShadow's celestial-position transformation.
// The original cdecl wrapper calls D3DXVec3Transform(out, position, matrix).
using Transform=void* (__cdecl*)(void*,const void*,const float*);
inline Transform original=nullptr;
inline std::atomic<float> weight{0.f},sunX{0.f},sunY{0.f},sunZ{1.f};
inline std::atomic<unsigned> calls{0},adjusted{0};
inline bool installed=false;
inline void Update(const float* sun,float amount){
    if(sun){sunX.store(sun[0],std::memory_order_relaxed);sunY.store(sun[1],std::memory_order_relaxed);sunZ.store(sun[2],std::memory_order_relaxed);}
    weight.store(amount,std::memory_order_relaxed);
}
inline void* __cdecl CelestialTransform(void* out,const void* matrix,const float* position){
    ++calls;
    const float t=weight.load(std::memory_order_relaxed);
    if(t>0.f){
        const float sun[]{sunX.load(std::memory_order_relaxed),sunY.load(std::memory_order_relaxed),sunZ.load(std::memory_order_relaxed)};
        alignas(16) float next[4]{};
        if(SunShadowMath::Position(position,sun,t,next)){
            ++adjusted;
            return original(out,matrix,next);
        }
    }
    return original(out,matrix,position);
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
    const int pattern[]{0xd9,0x80,0x68,1,0,0,0xd9,0x80,0x58,1,0,0,0xd9,0x80,0x54,1,0,0,0x8b,0x45,0x18,
        0xd9,0x9c,0x24,0xc8,0,0,0,0x89,0x8c,0x24,0xc4,0,0,0,0x50,0xd9,0x9c,0x24,0xd0,0,0,0,
        0x8d,0x8c,0x24,0xb8,0,0,0,0xd9,0x05,-1,-1,-1,-1,0x51,0xd8,0xe1,0xd8,0x0d,-1,-1,-1,-1,
        0xd9,0x5c,0x24,0x1c,0xdd,0xd8,0xe8,-1,-1,-1,-1,0x8d,0x94,0x24,0xbc,0,0,0,0x52,0x8b,0xc2,0x50,0xe8,-1,-1,-1,-1};
    auto* match=NativeFlares::FindUnique(text,size,pattern,sizeof(pattern)/sizeof(*pattern));
    if(!match)return;
    auto* call=match+71;
    if(*call!=0xe8)return;
    auto resolve=[](BYTE* p){int32_t d=0;memcpy(&d,p+1,4);return p+5+d;};
    auto within=[&](BYTE* p,size_t bytes){const auto a=reinterpret_cast<uintptr_t>(p),b=reinterpret_cast<uintptr_t>(text);return bytes<=size&&a>=b&&a-b<=size-bytes;};
    auto* target=resolve(call);
    if(!within(target,5)||*target!=0xe9)return;
    auto* wrapper=resolve(target);
    const BYTE wrapperBytes[]{0x8b,0x44,0x24,8,0x8b,0x4c,0x24,0x0c,0x8b,0x54,0x24,4,0x50,0x51,0x52,0xe8};
    if(!within(wrapper,21)||memcmp(wrapper,wrapperBytes,sizeof(wrapperBytes))||wrapper[20]!=0xc3)return;
    // Verify that the external callee is the game's actual D3DXVec3Transform.
    auto* thunk=resolve(wrapper+15);
    if(!within(thunk,6)||thunk[0]!=0xff||thunk[1]!=0x25)return;
    uintptr_t slot=0;memcpy(&slot,thunk+2,4);
    const auto image=reinterpret_cast<uintptr_t>(base);
    if(slot<image||slot-image>nt->OptionalHeader.SizeOfImage-4)return;
    HMODULE d3dx=GetModuleHandleW(L"d3dx9_30.dll");
    const auto proc=d3dx?GetProcAddress(d3dx,"D3DXVec3Transform"):nullptr;
    if(!proc||*reinterpret_cast<uintptr_t*>(slot)!=reinterpret_cast<uintptr_t>(proc))return;
    DWORD old=0,ignored=0;
    if(!VirtualProtect(call+1,4,PAGE_EXECUTE_READWRITE,&old))return;
    original=reinterpret_cast<Transform>(target);
    const uint32_t relative=static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&CelestialTransform)-reinterpret_cast<uintptr_t>(call+5));
    memcpy(call+1,&relative,4);FlushInstructionCache(GetCurrentProcess(),call,5);VirtualProtect(call+1,4,old,&ignored);
    installed=true;
}
}
