#pragma once
#include "NativeFlares.h"

namespace NativeGameFlow {
inline const volatile uint32_t* state=nullptr;
inline bool Gameplay(){return state&&*state==6;}
inline uint32_t CurrentState(){return state?*state:0xffffffffu;}
inline void Install(){
    auto* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));if(!base)return;
    auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return;
    auto* nt=reinterpret_cast<const IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386)return;
    auto* sections=IMAGE_FIRST_SECTION(nt);
    BYTE* text=nullptr;size_t size=0;
    for(unsigned i=0;i<nt->FileHeader.NumberOfSections;++i)if(!memcmp(sections[i].Name,".text",5)){
        text=base+sections[i].VirtualAddress;size=sections[i].Misc.VirtualSize;break;
    }
    if(!text)return;
    const int getter[]{0x8b,0x0d,-1,-1,-1,-1,0x33,0xc0,0x83,0xf9,6,0x0f,0x94,0xc0,0xc3};
    const int enter[]{0x83,0xc4,4,0x85,0xc0,0xc7,0x05,-1,-1,-1,-1,6,0,0,0,0x74,0x1b,0x8d,0x49,0};
    auto* a=NativeFlares::FindUnique(text,size,getter,sizeof(getter)/sizeof(*getter));
    auto* b=NativeFlares::FindUnique(text,size,enter,sizeof(enter)/sizeof(*enter));
    if(!a||!b)return;
    uint32_t x=0,y=0;memcpy(&x,a+2,4);memcpy(&y,b+7,4);
    const auto origin=reinterpret_cast<uintptr_t>(base);
    if(x!=y||x%4||x<origin||x-origin>nt->OptionalHeader.SizeOfImage-4)return;
    const auto rva=x-origin;
    for(unsigned i=0;i<nt->FileHeader.NumberOfSections;++i){
        const auto& s=sections[i];
        if((s.Characteristics&IMAGE_SCN_MEM_WRITE)&&rva>=s.VirtualAddress&&s.Misc.VirtualSize>=4&&rva-s.VirtualAddress<=s.Misc.VirtualSize-4){
            state=reinterpret_cast<const volatile uint32_t*>(static_cast<uintptr_t>(x));return;
        }
    }
}
}
