#pragma once
#include <windows.h>
#include <d3d9.h>
#include <cstdint>
#include <cstring>
#include "BuildingTextures.h"

namespace BuildingLighting {
inline constexpr GUID ClassificationKey{0x18c60f56,0x231e,0x4bdd,{0xb7,0x92,0x2d,0xbc,0xda,0x46,0x17,0xe9}};
inline unsigned matches=0,draws=0,rejected=0;
inline uint64_t HashBytes(uint64_t hash,const BYTE* data,unsigned count){
    for(unsigned i=0;i<count;++i)hash=(hash^data[i])*1099511628211ull;
    return hash;
}
inline bool WorldOverlay(const char* name){
    return !strcmp(name,"PAN_GLOW_01_D")||!strcmp(name,"PAN_SEARCHLIGHT_01_D")||
           !strcmp(name,"SFX_HWYSIGNSPOTLIGHTS_01_D")||!strcmp(name,"OBJ_LIGHT_SPOT_01_I");
}
inline unsigned Classify(IDirect3DDevice9* d,unsigned sampler,bool* worldOverlay=nullptr){
    if(worldOverlay)*worldOverlay=false;
    IDirect3DBaseTexture9* base=nullptr;
    if(FAILED(d->GetTexture(sampler,&base))||!base)return 0;
    if(base->GetType()!=D3DRTYPE_TEXTURE){base->Release();return 0;}
    auto* texture=static_cast<IDirect3DTexture9*>(base);
    DWORD mode=0,bytes=sizeof(mode);
    if(SUCCEEDED(texture->GetPrivateData(ClassificationKey,&mode,&bytes))&&bytes==sizeof(mode)){
        if(worldOverlay)*worldOverlay=(mode&0x100u)!=0;
        texture->Release();return mode&0xffu;
    }
    D3DSURFACE_DESC desc{};
    if(FAILED(texture->GetLevelDesc(0,&desc))){texture->Release();return 0;}
    bool possible=false;
    for(const auto& item:buildingTextures)if(item.width==desc.Width&&item.height==desc.Height&&item.format==desc.Format){possible=true;break;}
    if(possible&&(desc.Pool==D3DPOOL_MANAGED||desc.Pool==D3DPOOL_SYSTEMMEM)&&!(desc.Usage&(D3DUSAGE_RENDERTARGET|D3DUSAGE_DYNAMIC))){
        const unsigned block=desc.Format==D3DFMT_DXT1?8:16,cols=(desc.Width+3)/4,rows=(desc.Height+3)/4;
        D3DLOCKED_RECT lock{};
        if(FAILED(texture->LockRect(0,&lock,nullptr,D3DLOCK_READONLY))){texture->Release();return 0;}
        if(lock.pBits&&lock.Pitch>=static_cast<INT>(cols*block)){
            const auto* data=static_cast<const BYTE*>(lock.pBits);
            uint64_t sample=14695981039346656037ull;
            for(unsigned j=0;j<16;++j){
                const unsigned i=(cols*rows-1)*j/15;
                sample=HashBytes(sample,data+static_cast<size_t>(i/cols)*lock.Pitch+(i%cols)*block,block);
            }
            uint64_t full=0;bool hashed=false;
            for(const auto& item:buildingTextures){
                if(item.width!=desc.Width||item.height!=desc.Height||item.format!=desc.Format||item.sample!=sample)continue;
                if(!hashed){
                    full=14695981039346656037ull;
                    for(unsigned y=0;y<rows;++y)full=HashBytes(full,data+static_cast<size_t>(y)*lock.Pitch,cols*block);
                    hashed=true;
                }
                if(full==item.full){mode=item.mode|(WorldOverlay(item.name)?0x100u:0u);++matches;break;}
            }
        }
        texture->UnlockRect(0);
    }
    texture->SetPrivateData(ClassificationKey,&mode,sizeof(mode),0);
    if(worldOverlay)*worldOverlay=(mode&0x100u)!=0;
    texture->Release();return mode&0xffu;
}
}
