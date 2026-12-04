#pragma once
#include <windows.h>
#include <vector>
#include <cstring>
#include "NativeFlares.h"
#include "TrackShadowMesh.h"

namespace NativeSceneryShadows {
inline bool attempted=false,verified=false;
inline uintptr_t tableSlot=0,countSlot=0;
inline unsigned matched=0,hidden=0,changes=0;
inline bool Read(uintptr_t address,void* out,size_t size){
    SIZE_T copied=0;return address&&ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(address),out,size,&copied)&&copied==size;
}
inline void Install(){
    if(attempted)return;attempted=true;
    auto* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));if(!base)return;
    auto* dos=reinterpret_cast<IMAGE_DOS_HEADER*>(base);if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return;
    auto* nt=reinterpret_cast<IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386)return;
    auto* sections=IMAGE_FIRST_SECTION(nt);BYTE* text=nullptr;size_t size=0;
    for(unsigned i=0;i<nt->FileHeader.NumberOfSections;++i)if(!memcmp(sections[i].Name,".text",5)){text=base+sections[i].VirtualAddress;size=sections[i].Misc.VirtualSize;break;}
    if(!text)return;
    // Carbon's 0x34108 loader stores the payload pointer and divides its size by six.
    const int loader[]{0x3d,8,0x41,3,0,0x53,0x56,0x57,0x75,0x38,0x8d,0x41,8,0xa3,-1,-1,-1,-1,0xb8,0xab,0xaa,0xaa,0xaa,0xf7,0x61,4,0xc1,0xea,2,0x89,0x15,-1,-1,-1,-1,0xe8,-1,-1,-1,-1};
    const auto* p=NativeFlares::FindUnique(text,size,loader,sizeof(loader)/sizeof(*loader));if(!p)return;
    uint32_t table=0,count=0;memcpy(&table,p+14,4);memcpy(&count,p+31,4);if(count!=table+4||table%4)return;
    const int reader[]{0x8b,0x44,0x24,4,0x8b,0x0d,-1,-1,-1,-1,0x8d,4,0x40,0x8d,4,0x41,0xc3};
    const auto* get=NativeFlares::FindUnique(text,size,reader,sizeof(reader)/sizeof(*reader));uint32_t slot=0;
    if(!get)return;memcpy(&slot,get+6,4);if(slot!=table)return;
    // Native scenery active-state test resolves the same six-byte record.
    const int active[]{0x8b,0x41,0x28,0x50,0xe8,-1,-1,-1,-1,0x83,0xc4,4,0x85,0xc0,0x74,0x0b,0x8a,0x40,4,0x24,0x18,0xf6,0xd8,0x1b,0xc0,0x40,0xc3};
    const auto* test=NativeFlares::FindUnique(text,size,active,sizeof(active)/sizeof(*active));if(!test)return;
    int32_t rel=0;memcpy(&rel,test+5,4);if(test+9+rel!=get)return;
    for(unsigned i=0;i<nt->FileHeader.NumberOfSections;++i){
        const auto start=reinterpret_cast<uintptr_t>(base)+sections[i].VirtualAddress;const auto bytes=sections[i].Misc.VirtualSize;
        if((sections[i].Characteristics&IMAGE_SCN_MEM_WRITE)&&bytes>=8&&table>=start&&table-start<=bytes-8){tableSlot=table;countSlot=count;verified=true;break;}
    }
}
inline bool Poll(const std::vector<TrackShadowMesh::OverrideRow>& expected,const std::vector<uint8_t>& used,std::vector<uint8_t>& disabled){
    Install();uint32_t table=0,count=0,after=0,afterCount=0;std::vector<uint8_t> next;
    matched=0;
    if(verified&&!expected.empty()&&Read(tableSlot,&table,4)&&Read(countSlot,&count,4)&&table&&count==expected.size()){
        std::vector<TrackShadowMesh::OverrideRow> current(count);
        if(Read(table,current.data(),current.size()*sizeof(current[0]))&&Read(tableSlot,&after,4)&&Read(countSlot,&afterCount,4)&&table==after&&count==afterCount&&
            TrackShadowMesh::OverrideMask(expected,current,next)){
            matched=count;for(size_t i=0;i<next.size();++i)if(i>=used.size()||!used[i])next[i]=0;
        }
    }
    hidden=0;for(auto v:next)hidden+=v!=0;
    if(next==disabled)return false;disabled.swap(next);++changes;return true;
}
}
