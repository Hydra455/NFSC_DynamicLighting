#pragma once
#include "NativeSceneryShadows.h"
#include "DebrisShadowMesh.h"

namespace NativeDebrisShadows {
inline bool attempted=false,verified=false;
inline uint32_t sentinel=0,vtable=0;
inline unsigned observed=0,matched=0,triangles=0;
inline void Install(){
    if(attempted)return;attempted=true;
    auto* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));if(!base)return;
    auto* dos=reinterpret_cast<IMAGE_DOS_HEADER*>(base);if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return;
    auto* nt=reinterpret_cast<IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386)return;
    auto* sections=IMAGE_FIRST_SECTION(nt);BYTE* text=nullptr;size_t size=0;
    for(unsigned i=0;i<nt->FileHeader.NumberOfSections;++i)if(!memcmp(sections[i].Name,".text",5)){text=base+sections[i].VirtualAddress;size=sections[i].Misc.VirtualSize;break;}
    if(!text)return;
    const int ctor[]{0x33,0xff,0x8d,0x5e,0x20,0xc7,6,-1,-1,-1,-1,0x57,0x8b,0xcb,0x89,0x7c,0x24,0x20,0x89,0x7e,0x18,0xe8,-1,-1,-1,-1,0x89,0x7e,0x30,0x89,0x7e,0x40,0x89,0x7e,0x44,0x89,0x7e,0x48,0x89,0x7e,0x4c,0x89,0xbe,0x90,0,0,0,0x8b,0x0d,-1,-1,-1,-1,0x8d,0x46,0x10,0x89,1,0xa3,-1,-1,-1,-1,0x89,0x48,4,0xc7,0,-1,-1,-1,-1};
    int iter[]{0xa1,-1,-1,-1,-1,0x85,0xc0,0x53,0x56,0x57,0x74,5,0x8d,0x70,0xf0,0xeb,2,0x33,0xf6,0x8b,0x7c,0x24,0x10,0xbb,-1,-1,-1,-1,0x83,0xeb,0x10,0x90,0x3b,0xf3,0x74,0x18,0x57,0x8b,0xce,0xe8,-1,-1,-1,-1,0x8b,0x76,0x10};
    const int pose[]{0x8b,0x4e,0x30,0x8b,0x54,0x24,0x1c,0x8d,0x46,0x50,0x89,0x51,0x28,0x8b,0x4e,0x30,0x50,0xe8,-1,-1,-1,-1};
    auto* c=NativeFlares::FindUnique(text,size,ctor,sizeof(ctor)/sizeof(*ctor));auto* p=NativeFlares::FindUnique(text,size,pose,sizeof(pose)/sizeof(*pose));
    if(!c||!p)return;
    uint32_t head=0,tail=0,again=0,tailAgain=0,vt=0;
    memcpy(&vt,c+7,4);memcpy(&tail,c+49,4);memcpy(&tailAgain,c+59,4);memcpy(&head,c+68,4);
    for(unsigned n=0;n<4;++n)iter[1+n]=iter[24+n]=(head>>(8*n))&255;
    auto* i=NativeFlares::FindUnique(text,size,iter,sizeof(iter)/sizeof(*iter));if(!i)return;memcpy(&again,i+1,4);
    if(head!=again||tail!=head+4||tailAgain!=tail)return;memcpy(&again,i+24,4);if(again!=head)return;
    int32_t rel=0;memcpy(&rel,i+40,4);auto* update=i+44+rel;if(update<text||update>=text+size||p<update||p-update>0x300)return;
    bool writable=false,readonly=false;
    for(unsigned n=0;n<nt->FileHeader.NumberOfSections;++n){const auto start=reinterpret_cast<uintptr_t>(base)+sections[n].VirtualAddress;const auto bytes=sections[n].Misc.VirtualSize;
        if(bytes>=8&&head>=start&&head-start<=bytes-8&&(sections[n].Characteristics&IMAGE_SCN_MEM_WRITE))writable=true;
        if(bytes>=12&&vt>=start&&vt-start<=bytes-12&&!memcmp(sections[n].Name,".rdata",6))readonly=true;
    }
    if(writable&&readonly){sentinel=head;vtable=vt;verified=true;}
}
struct Actor{uint32_t address=0,key=0;float pose[16]{};};
inline bool Snapshot(std::vector<Actor>& out){
    Install();out.clear();if(!verified)return false;
    uint32_t head[2]{},after[2]{};if(!NativeSceneryShadows::Read(sentinel,head,sizeof(head)))return false;
    uint32_t node=head[0],previous=sentinel;unsigned count=0;
    while(node!=sentinel&&count++<1024){
        if(node<16)return false;const uint32_t object=node-16;
        unsigned char bytes[0xa0]{};if(!NativeSceneryShadows::Read(object,bytes,sizeof(bytes)))return false;
        auto u32=[&](unsigned off){uint32_t v=0;memcpy(&v,bytes+off,4);return v;};
        if(u32(0)!=vtable||u32(0x14)!=previous)return false;
        // Single-model branch only: compound connections use a different model constructor.
        if(u32(0x24)&&u32(0x30)&&u32(0x18)&&!(u32(0x1c)&&u32(0x34))){
            Actor actor;actor.address=object;actor.key=u32(0x18);memcpy(actor.pose,bytes+0x50,sizeof(actor.pose));
            uint32_t model=0,key=0,instance=0;BYTE visible=0;const uint32_t render=u32(0x30);float rendered[16]{};
            if(DebrisShadowMesh::Rigid(actor.pose)&&NativeSceneryShadows::Read(render+0x18,&model,4)&&model&&
               NativeSceneryShadows::Read(model+8,&key,4)&&key==actor.key&&NativeSceneryShadows::Read(render+0x90,&visible,1)&&visible==1&&
               NativeSceneryShadows::Read(render+0x38,&instance,4)&&NativeSceneryShadows::Read(instance?instance+0x60:render+0x40,rendered,sizeof(rendered))&&
               !memcmp(rendered,actor.pose,sizeof(rendered)))out.push_back(actor);
        }
        previous=node;node=u32(0x10);
    }
    if(node!=sentinel||previous!=head[1]||!NativeSceneryShadows::Read(sentinel,after,sizeof(after))||memcmp(head,after,sizeof(head)))return false;
    observed=static_cast<unsigned>(out.size());return true;
}
}
