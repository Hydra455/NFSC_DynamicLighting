#pragma once
#include <windows.h>
#include <atomic>
#include <cstring>
#include <cstdint>
#include <cmath>
#include "LampClock.h"
#include "NativeRearLighting.h"

namespace NativeFlares {
using Render= int (__cdecl*)(void*,void*,void*,float,int,int,float,float,unsigned,float);
inline Render originals[3]{};
inline std::atomic<float> headWeight{1.f},worldWeight{1.f};
inline std::atomic<uint32_t> worldMask{LampClock::DefaultWorldMask};
inline unsigned installed=0,headCalls=0,worldCalls=0;
inline unsigned types[32]{};
inline unsigned typeHashes[32]{};
inline volatile LONG* nativeHeadlightsOn=nullptr;
inline volatile LONG* nativeHeadlightsOff=nullptr;
inline bool ownsHeadlightsOff=false;
inline bool primaryViewVerified=false;
inline float primaryViewEye[3]{};
inline unsigned primaryEyeAge=3,primaryEyeSamples=0;
inline void ObservePrimaryView(void* view){
    if(!primaryViewVerified||!view||primaryEyeAge==0)return;
    const auto* v=static_cast<const BYTE*>(view);uint32_t id=0;memcpy(&id,v+8,4);
    if(id!=1)return; // EVIEW_PLAYER1
    const BYTE* camera=nullptr;memcpy(&camera,v+0x40,sizeof(camera));if(!camera)return;
    // +0x40 is the eye position used in the native flare distance calculation.
    // +0x50 is the normalized viewing direction, not a world-space point.
    float p[3];memcpy(p,camera+0x40,sizeof(p));
    for(float x:p)if(!std::isfinite(x)||std::abs(x)>30000.f)return;
    memcpy(primaryViewEye,p,sizeof(p));primaryEyeAge=0;++primaryEyeSamples;
}
inline void Present(){if(primaryEyeAge<3)++primaryEyeAge;}
inline void UpdateNativeHeadlights(float level){
    if(!nativeHeadlightsOff||!nativeHeadlightsOn)return;
    if(level<=0.f&&*nativeHeadlightsOn==0){
        if(!ownsHeadlightsOff&&InterlockedCompareExchange(nativeHeadlightsOff,1,0)==0)ownsHeadlightsOff=true;
    }else if(ownsHeadlightsOff){
        InterlockedCompareExchange(nativeHeadlightsOff,0,1);
        ownsHeadlightsOff=false;
    }
}
template<unsigned Site> int __cdecl RenderFlare(void* view,void* flare,void* matrix,float strength,int reflection,int type,float scale,float extra,unsigned flags,float last){
    if(!reflection&&type==0)ObservePrimaryView(view);
    float factor=1.f;
    if(flare){
        const auto* record=static_cast<const unsigned char*>(flare);
        unsigned kind=record[0x2c];
        uint32_t marker=0;memcpy(&marker,record+8,4);
        if(LampClock::HeadMarker(marker)){++headCalls;factor=headWeight.load(std::memory_order_relaxed);}
        else if constexpr(Site==2){
            NativeRearLighting::Observe(flare,matrix,marker,strength,reflection,type);
        }else{
            if(kind<32){++types[kind];typeHashes[kind]=marker;}
            if(LampClock::WorldType(kind,worldMask.load(std::memory_order_relaxed))){
                ++worldCalls;factor=worldWeight.load(std::memory_order_relaxed);
            }
        }
    }
    if(factor<=0.f)return 0;
    return originals[Site](view,flare,matrix,strength*factor,reflection,type,scale,extra,flags,last);
}
inline bool Match(const BYTE* data,const int* pattern,size_t count){
    for(size_t i=0;i<count;++i)if(pattern[i]>=0&&data[i]!=pattern[i])return false;
    return true;
}
inline BYTE* FindUnique(BYTE* text,size_t size,const int* pattern,size_t count){
    BYTE* result=nullptr;
    for(size_t i=0;i+count<=size;++i)if(Match(text+i,pattern,count)){
        if(result)return nullptr;
        result=text+i;
    }
    return result;
}
inline bool InstallSite(BYTE* text,size_t size,const int* pattern,size_t length,size_t callIndex,unsigned site,Render replacement){
    BYTE* call=nullptr;
    for(size_t i=0;i+length<=size;++i){
        if(!Match(text+i,pattern,length))continue;
        if(call)return false;
        call=text+i+callIndex;
    }
    if(!call||*call!=0xe8)return false;
    int32_t displacement=0;memcpy(&displacement,call+1,4);
    auto* target=call+5+displacement;
    const auto address=reinterpret_cast<uintptr_t>(target),base=reinterpret_cast<uintptr_t>(text);
    if(address<base||address-base>size-0xb0)return false;
    const BYTE start[]{0x55,0x8b,0xec,0x83,0xe4,0xf0,0x6a,0xff,0x68};
    const BYTE typeRead[]{0x0f,0xbe,0x46,0x2c};
    if(memcmp(target,start,sizeof(start))||memcmp(target+0xab,typeRead,sizeof(typeRead)))return false;
    const BYTE viewId[]{0x8b,0x50,0x08};
    const BYTE cameraRead[]{0x8b,0x58,0x40,0xdd,0xd8,0x8b,0x43,0x58,0x8b,0x75,0x0c,0x85,0xf6,0x8b,0x4b,0x54};
    const BYTE cameraX[]{0x8b,0x43,0x50};
    const BYTE eyeRead[]{0x8b,0x4b,0x48,0xd9,0x43,0x40,0xd9,0x43,0x44};
    if(address-base<=size-0xb0&&size-(address-base)>=0x4b8+sizeof(eyeRead)&&
        !memcmp(target+0x2c,viewId,sizeof(viewId))&&!memcmp(target+0x71,cameraRead,sizeof(cameraRead))&&
        !memcmp(target+0x85,cameraX,sizeof(cameraX))&&!memcmp(target+0x4b8,eyeRead,sizeof(eyeRead)))primaryViewVerified=true;
    if(originals[0]&&reinterpret_cast<BYTE*>(originals[0])!=target)return false;
    if(originals[1]&&reinterpret_cast<BYTE*>(originals[1])!=target)return false;
    DWORD old=0,unused=0;
    if(!VirtualProtect(call+1,4,PAGE_EXECUTE_READWRITE,&old))return false;
    originals[site]=reinterpret_cast<Render>(target);
    const uint32_t relative=static_cast<uint32_t>(reinterpret_cast<uintptr_t>(replacement)-reinterpret_cast<uintptr_t>(call+5));
    memcpy(call+1,&relative,4);
    FlushInstructionCache(GetCurrentProcess(),call,5);
    VirtualProtect(call+1,4,old,&unused);
    return true;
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
    if(!text||size<0xb0)return;
    // Two independently verified reads of the existing ForceHeadlightsOff flag:
    // native car texture selection and native car flare state construction.
    const int flags[]{0x83,0xec,8,0x56,0x8b,0x35,-1,-1,-1,-1,0x85,0xf6,0xb8,1,0,0,0,0x57,0x8b,0xd0,0x74,2,0xeb,0x0e,0x8b,0x35,-1,-1,-1,-1,0x85,0xf6,0x74,4,0x33,0xc0,0x33,0xd2};
    const int flags2[]{0x83,0xca,4,0xa1,-1,-1,-1,-1,0x85,0xc0,0x74,3,0x83,0xca,8,0xa1,-1,-1,-1,-1,0x85,0xc0,0x74,3,0x83,0xca,0x10};
    BYTE* first=FindUnique(text,size,flags,sizeof(flags)/sizeof(*flags));
    BYTE* second=FindUnique(text,size,flags2,sizeof(flags2)/sizeof(*flags2));
    if(first&&second){
        uint32_t on=0,off=0,other=0;
        memcpy(&on,first+6,4);memcpy(&off,first+26,4);memcpy(&other,second+4,4);
        if(off==other&&off==on+4&&on%4==0){
            for(unsigned i=0;i<nt->FileHeader.NumberOfSections;++i){
                if(!(section[i].Characteristics&IMAGE_SCN_MEM_WRITE)||memcmp(section[i].Name,".data",5))continue;
                const uintptr_t start=reinterpret_cast<uintptr_t>(base)+section[i].VirtualAddress;
                if(on>=start&&section[i].Misc.VirtualSize>=8&&on-start<=section[i].Misc.VirtualSize-8){
                    nativeHeadlightsOn=reinterpret_cast<volatile LONG*>(static_cast<uintptr_t>(on));
                    nativeHeadlightsOff=reinterpret_cast<volatile LONG*>(static_cast<uintptr_t>(off));
                }
            }
        }
    }
    const int world[]{0x8b,0x45,0x0c,0x68,0,0,0x80,0x3f,0x6a,0,0x6a,0,0x68,0,0,0x80,0x3f,0x50,0x6a,0,0x68,0,0,0x80,0x3f,0x68,-1,-1,-1,-1,0x56,0x53,0xe8,-1,-1,-1,-1,0x8b,0x36,0x83,0xc4,0x28,0x3b,0xf7,0x75,0xd2};
    const int pool[]{0x8b,0x44,0x24,0x14,0x68,0,0,0x80,0x3f,0x6a,0,0x6a,0,0x55,0x6a,1,0x6a,0,0x50,0x68,-1,-1,-1,-1,0x8d,0x4e,0xd4,0x51,0x57,0xe8,-1,-1,-1,-1,0x83,0xc4,0x28,0x8b,0x44,0x24,0x18};
    const int vehicle[]{0x8b,0x54,0x24,0x2c,0x52,0x57,0x56,0x53,0xe8,-1,-1,-1,-1,0x83,0xc4,0x28,0xff,0x44,0x24,0x4c,0x8b,0x44,0x24,0x40,0x8b,0x36};
    if(InstallSite(text,size,world,sizeof(world)/sizeof(*world),32,0,&RenderFlare<0>))installed|=1;
    if(InstallSite(text,size,pool,sizeof(pool)/sizeof(*pool),29,1,&RenderFlare<1>))installed|=2;
    if(InstallSite(text,size,vehicle,sizeof(vehicle)/sizeof(*vehicle),8,2,&RenderFlare<2>))installed|=4;
    if(installed&4){
        const int rearQuery[]{0x8b,0x4d,0x10,0x51,0x8d,0x54,0x24,0x54,0x52,0xe8,-1,-1,-1,-1,0x8b,0x74,0x24,0x20,0x8b,0xf8,0x8d,0x04,0x37,0x83,0xc4,0x08,0x83,0xf8,0x13};
        auto* match=FindUnique(text,size,rearQuery,sizeof(rearQuery)/sizeof(*rearQuery));
        if(!match)return;
        auto* call=match+9;int32_t disp=0;memcpy(&disp,call+1,4);auto* target=call+5+disp;
        auto a=reinterpret_cast<uintptr_t>(target),b=reinterpret_cast<uintptr_t>(text);
        const BYTE entry[]{0x55,0x8b,0xec,0x83,0xe4,0xf0,0x81,0xec,0xe4,0,0,0,0x8b,0x45,0x0c,0x33,0xc9,0x53,0x56,0x57,0x8b,0x7d,0x08,0x89,0x0f,0x89,0x4f,0x60};
        if(a<b||a-b>size-sizeof(entry)||memcmp(target,entry,sizeof(entry)))return;
        DWORD old=0,ignored=0;if(!VirtualProtect(call+1,4,PAGE_EXECUTE_READWRITE,&old))return;
        NativeRearLighting::original=reinterpret_cast<NativeRearLighting::Query>(target);
        const uint32_t relative=static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&NativeRearLighting::QueryLights)-reinterpret_cast<uintptr_t>(call+5));
        memcpy(call+1,&relative,4);FlushInstructionCache(GetCurrentProcess(),call,5);VirtualProtect(call+1,4,old,&ignored);
        NativeRearLighting::installed=true;
    }
}
}
