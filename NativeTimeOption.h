#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <initializer_list>
#include "DaylightMath.h"
#include "NativeFlares.h"

namespace NativeTimeOption {
using AddOption=void (__thiscall*)(void*,int);
using Alloc=void* (__cdecl*)(unsigned);
using Constructor=void* (__thiscall*)(void*,const uint32_t*,int,uint32_t,uint32_t,bool);
using AddWidget=void (__thiscall*)(void*,uint32_t,void*);
using Print=int (__cdecl*)(void*,const char*,...);
using HashFormat=uint32_t (__cdecl*)(const char*,...);
using FindPackage=void* (__thiscall*)(void*,const void*);
using FindObject=void* (__thiscall*)(void*,uint32_t);
using Method=void (__thiscall*)(void*);
inline AddOption addOriginal=nullptr;
inline Alloc allocate=nullptr;
inline Constructor construct=nullptr;
inline AddWidget addWidget=nullptr;
inline Print print=nullptr;
inline HashFormat hashFormat=nullptr;
inline FindPackage findPackage=nullptr;
inline FindObject findObject=nullptr;
inline void** packageManager=nullptr;
inline Method originalShow=nullptr;
inline uintptr_t widgetTable[15]{};
inline float (*getHour)()=nullptr;
inline bool (*setHour)(float)=nullptr;
inline unsigned installed=0,rows=0,changes=0;
inline const char* PresetName(float hour){
    if(hour<5.f||hour>=20.f)return "Night";
    if(hour<8.f)return "Sunrise";
    if(hour<12.f)return "Morning";
    if(hour<=17.f)return "Afternoon";
    return "Sunset";
}
template<class T> T& Field(void* p,unsigned offset){return *reinterpret_cast<T*>(static_cast<BYTE*>(p)+offset);}
inline void UpdateText(void* self){
    if(!getHour||!print)return;
    auto label=Field<void*>(self,0x18);
    auto value=Field<void*>(self,0x1c);
    if(label)print(label,"%s","Time of Day");
    if(value){const float hour=DaylightMath::WrapHour(getHour());const unsigned minute=static_cast<unsigned>(hour*60.f)%1440u;
        print(value,"%s %02u:%02u",PresetName(hour),minute/60,minute%60);}
}
inline void __fastcall Refresh(void* self,void*){UpdateText(self);}
inline void __fastcall Show(void* self,void*){originalShow(self);UpdateText(self);}
inline void __fastcall React(void* self,void*,unsigned,unsigned event){
    if(!Field<BYTE>(self,0x64)||!getHour||!setHour)return;
    if(event!=0x9120409e&&event!=0xb5971bf1)return;
    if(setHour(DaylightMath::CyclePreset(getHour(),event==0xb5971bf1)))++changes;
    UpdateText(self);
}
inline void __fastcall Append(void* screen,void*,int id){
    addOriginal(screen,id);
    if(!screen||!packageManager||!*packageManager)return;
    auto& count=Field<int>(screen,0x164);
    if(count<0||count>=24)return;
    const uint32_t row=hashFormat("OPTION_%d",count+1);
    auto package=findPackage(*packageManager,Field<void*>(screen,0xc));
    if(!package||!findObject(package,row))return;
    auto data=allocate(0x80);
    if(!data)return;
    const uint32_t fallbackLabel=0x150a7305;
    auto widget=construct(data,&fallbackLabel,0x7f00,0x417b2604,0x70dfe5c2,true);
    if(!widget)return;
    Field<uintptr_t*>(widget,0)=widgetTable;
    ++count;
    addWidget(screen,row,widget);
    ++rows;
}
inline void Install(float (*read)(),bool (*write)(float)){
    if(installed||!read||!write)return;
    auto* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    if(!base)return;
    auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return;
    auto* nt=reinterpret_cast<const IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386)return;
    auto ptr=[&](uint32_t va,size_t length)->BYTE*{
        if(va<0x400000)return nullptr;
        const auto rva=va-0x400000;
        if(rva>=nt->OptionalHeader.SizeOfImage||length>nt->OptionalHeader.SizeOfImage-rva)return nullptr;
        return base+rva;
    };
    auto check=[&](uint32_t va,const std::initializer_list<BYTE>& bytes){
        const auto p=ptr(va,bytes.size());return p&&memcmp(p,bytes.begin(),bytes.size())==0;
    };
    if(!check(0x5c1d70,{0x6a,0xff,0x68,0x30,0xe1,0x99,0x00,0x64,0xa1})||
       !check(0x58bf50,{0x8b,0xc1,0x8b,0x4c,0x24,0x04,0xc7,0x00,0x20,0x13,0x9d,0x00})||
       !check(0x5bca70,{0x6a,0xff,0x68,0x64,0xdb,0x99,0x00,0x64,0xa1})||
       !check(0x5910e0,{0x64,0xa1,0,0,0,0,0x6a,0xff,0x68,0x28,0xc6,0x99,0x00})||
       !check(0x5711c0,{0x8b,0x4c,0x24,0x04,0x81,0xec,0,1,0,0})||
       !check(0x5983f0,{0x53,0x56,0x8b,0x74,0x24,0x0c,0x85,0xf6,0x8b,0xd9})||
       !check(0x5f3760,{0x6a,0xff,0x68,0xe8,0xf9,0x99,0,0x64,0xa1})||
       !check(0x6a1560,{0xff,0x25,0x54,0x12,0x9c,0x00}))return;
    auto* table=ptr(0x9d1c24,sizeof(widgetTable));
    const uint32_t expected[]{0x594ee0,0x58c080,0x592cd0,0x587d20,0x58bfc0,0x582890,0x5a41b0,0x576e50,0x58c040,0x576d30,0x576d90,0x5ab110,0x5828d0,0x576d80,0x576e60};
    if(!table||reinterpret_cast<uintptr_t>(base)!=0x400000||memcmp(table,expected,sizeof(expected)))return;
    memcpy(widgetTable,table,sizeof(widgetTable));
    getHour=read;setHour=write;
    addOriginal=reinterpret_cast<AddOption>(ptr(0x5c1d70,9));
    allocate=reinterpret_cast<Alloc>(ptr(0x6a1560,6));
    construct=reinterpret_cast<Constructor>(ptr(0x58bf50,12));
    addWidget=reinterpret_cast<AddWidget>(ptr(0x5bca70,9));
    print=reinterpret_cast<Print>(ptr(0x5910e0,13));
    hashFormat=reinterpret_cast<HashFormat>(ptr(0x5711c0,10));
    findPackage=reinterpret_cast<FindPackage>(ptr(0x5983f0,16));
    findObject=reinterpret_cast<FindObject>(ptr(0x5f3760,16));
    packageManager=reinterpret_cast<void**>(ptr(0xa97a78,4));
    if(!findPackage||!findObject||!packageManager)return;
    originalShow=reinterpret_cast<Method>(widgetTable[2]);
    widgetTable[1]=reinterpret_cast<uintptr_t>(&Refresh);
    widgetTable[2]=reinterpret_cast<uintptr_t>(&Show);
    widgetTable[4]=reinterpret_cast<uintptr_t>(&React);
    widgetTable[8]=reinterpret_cast<uintptr_t>(&Refresh);
    auto patch=[&](uint32_t site,int id){
        const auto p=ptr(site,18);
        if(!p||p[0]!=0x68||p[5]!=0x8b||p[6]!=0xce||p[7]!=0xe8||
           p[12]!=0x8b||p[13]!=0x06||p[14]!=0x8b||p[15]!=0xce||p[16]!=0xff||p[17]!=0x50)return;
        int32_t arg=0,rel=0;memcpy(&arg,p+1,4);memcpy(&rel,p+8,4);
        if(arg!=id||p+12+rel!=reinterpret_cast<BYTE*>(addOriginal))return;
        DWORD old=0,ignored=0;if(!VirtualProtect(p+8,4,PAGE_EXECUTE_READWRITE,&old))return;
        const uint32_t replacement=static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&Append)-reinterpret_cast<uintptr_t>(p+12));
        memcpy(p+8,&replacement,4);FlushInstructionCache(GetCurrentProcess(),p+7,5);
        VirtualProtect(p+8,4,old,&ignored);++installed;
    };
    patch(0x5c6921,0x13db);
    patch(0x5c6a31,0x13d9);
}
}
