#pragma once
#include <d3d9.h>
#include <cstdint>
#include <cstring>
#include <vector>
#include "BuildingLighting.h"
#include "W2CLightMaskMath.h"

namespace W2CLightTextures {
struct Key { unsigned width,height; D3DFORMAT format; uint64_t sample,full; unsigned kind; };
inline constexpr Key keys[]{
    {256,256,D3DFMT_DXT5,0x44A2E4948D266DE4ull,0x38FD25B53ED6013Eull,1},
    {512,512,D3DFMT_DXT5,0xD39902AD6EB448C5ull,0x7B7911728B4816E0ull,2},
    {256,128,D3DFMT_A8R8G8B8,0x8899334920F6918Eull,0x7576FE0DF9E2E57Dull,3},
    {256,64,D3DFMT_DXT1,0x46E7C2A08F483AD1ull,0x3264A058BA4AFAA3ull,3},
    {128,128,D3DFMT_DXT5,0x86D532843B17E677ull,0x8D0DFB90D0BF6B0Dull,4}, // SFX_FLARE_LIGHT_01_D
    {128,128,D3DFMT_DXT5,0x9450702D60BA47B9ull,0x5625FA16BA67A1CBull,4}, // SFX_FLARE_LIGHT_02_D
    {128,128,D3DFMT_DXT5,0xB97F05B9E8CB3519ull,0xD216EE58DAC3B93Full,4}, // SFX_FLARE_LIGHT_02_D
    {512,128,D3DFMT_DXT3,0x1968FA9A88535F3Dull,0x43D71B6141B25E79ull,4}, // SFX_FLARE_TILEABLE_01_D
    {512,128,D3DFMT_DXT5,0x04F396EC44C8A4E8ull,0x4C83C0D6D4DD930Cull,4}  // SFX_FLARE_TILEABLE_01_D
};
inline constexpr GUID tag{0x691ff008,0x7cfb,0x4c32,{0x8e,0x23,0xba,0x43,0x39,0x60,0x81,0xa0}};
inline unsigned matched[5]{},draws[5]{},failures=0,projectionArgb=0,projectionDxt1=0;
struct Shape { unsigned cols,rows,block; };
inline Shape ShapeOf(const D3DSURFACE_DESC& d){
    if(d.Format==D3DFMT_A8R8G8B8)return {d.Width,d.Height,4};
    return {(d.Width+3)/4,(d.Height+3)/4,d.Format==D3DFMT_DXT1?8u:16u};
}
inline unsigned Classify(IDirect3DBaseTexture9* base){
    if(!base||base->GetType()!=D3DRTYPE_TEXTURE)return 0;
    auto* t=static_cast<IDirect3DTexture9*>(base);
    DWORD kind=0,size=sizeof(kind);
    if(SUCCEEDED(t->GetPrivateData(tag,&kind,&size))&&size==sizeof(kind))return kind;
    D3DSURFACE_DESC desc{};
    if(FAILED(t->GetLevelDesc(0,&desc)))return 0;
    bool possible=false;
    for(auto& k:keys)if(k.width==desc.Width&&k.height==desc.Height&&k.format==desc.Format)possible=true;
    if(possible&&!(desc.Usage&(D3DUSAGE_RENDERTARGET|D3DUSAGE_DYNAMIC))){
        D3DLOCKED_RECT lock{};
        if(FAILED(t->LockRect(0,&lock,nullptr,D3DLOCK_READONLY))){++failures;t->SetPrivateData(tag,&kind,sizeof(kind),0);return 0;}
        const auto shape=ShapeOf(desc);
        if(lock.pBits&&lock.Pitch>=static_cast<INT>(shape.cols*shape.block)){
            auto* p=static_cast<const BYTE*>(lock.pBits);
            uint64_t sample=14695981039346656037ull;
            for(unsigned j=0;j<16;++j){
                unsigned i=(shape.cols*shape.rows-1)*j/15;
                sample=BuildingLighting::HashBytes(sample,p+size_t(i/shape.cols)*lock.Pitch+(i%shape.cols)*shape.block,shape.block);
            }
            for(auto& k:keys)if(k.width==desc.Width&&k.height==desc.Height&&k.format==desc.Format&&k.sample==sample){
                uint64_t full=14695981039346656037ull;
                for(unsigned y=0;y<shape.rows;++y)full=BuildingLighting::HashBytes(full,p+size_t(y)*lock.Pitch,shape.cols*shape.block);
                if(k.full==full){kind=k.kind;++matched[kind];if(kind==3){if(desc.Format==D3DFMT_DXT1)++projectionDxt1;else ++projectionArgb;}break;}
            }
        }
        t->UnlockRect(0);
    }
    t->SetPrivateData(tag,&kind,sizeof(kind),0);
    return kind;
}
class Filter {
    struct Pair { IDirect3DBaseTexture9* source; IDirect3DTexture9* masked; };
    std::vector<Pair> cache;
    unsigned stages[16]{};
    unsigned active=0;
    IDirect3DTexture9* Replacement(IDirect3DDevice9* d,IDirect3DBaseTexture9* base,unsigned kind){
        for(auto& p:cache)if(p.source==base)return p.masked;
        if(cache.size()>=32)return nullptr;
        auto* src=static_cast<IDirect3DTexture9*>(base);
        D3DSURFACE_DESC top{};
        IDirect3DTexture9* dst=nullptr;
        if(FAILED(src->GetLevelDesc(0,&top))||FAILED(d->CreateTexture(top.Width,top.Height,src->GetLevelCount(),0,top.Format,D3DPOOL_MANAGED,&dst,nullptr)))return nullptr;
        bool ok=true;
        for(UINT level=0;ok&&level<src->GetLevelCount();++level){
            D3DSURFACE_DESC desc{};
            D3DLOCKED_RECT in{},out{};
            if(FAILED(src->GetLevelDesc(level,&desc))||FAILED(dst->LockRect(level,&out,nullptr,0))){ok=false;break;}
            bool read=kind==2&&SUCCEEDED(src->LockRect(level,&in,nullptr,D3DLOCK_READONLY));
            const auto s=ShapeOf(desc);
            ok=out.pBits&&out.Pitch>=static_cast<INT>(s.cols*s.block)&&
               (kind!=2||(read&&in.pBits&&in.Pitch>=static_cast<INT>(s.cols*s.block)));
            if(ok)for(unsigned y=0;y<s.rows;++y){
                auto* row=static_cast<BYTE*>(out.pBits)+size_t(y)*out.Pitch;
                MaskRow(kind,y,s.cols,s.rows,s.block,row,read?static_cast<const BYTE*>(in.pBits)+size_t(y)*in.Pitch:nullptr);
            }
            if(read)src->UnlockRect(level);
            dst->UnlockRect(level);
        }
        if(!ok){dst->Release();dst=nullptr;++failures;}
        base->AddRef();cache.push_back({base,dst});
        return dst;
    }
public:
    void Observe(DWORD stage,IDirect3DBaseTexture9* tex){
        if(stage>=16)return;
        stages[stage]=Classify(tex);
        if(stages[stage])active|=1u<<stage;else active&=~(1u<<stage);
    }
    void Reset(){
        for(auto& p:cache){if(p.masked)p.masked->Release();p.source->Release();}
        cache.clear();active=0;memset(stages,0,sizeof(stages));
    }
    struct Scope {
        IDirect3DDevice9* device;
        IDirect3DBaseTexture9* saved[16]{};
        unsigned changed=0;
        Scope(Filter& filter,IDirect3DDevice9* d,bool worldOff,bool headOff):device(d){
            if(!worldOff&&!headOff)return;
            unsigned bits=filter.active;
            for(unsigned i=0;bits&&i<16;++i){
                if(!(bits&(1u<<i)))continue;
                bits&=~(1u<<i);
                unsigned kind=filter.stages[i];
                if(kind==3?!headOff:!worldOff)continue;
                IDirect3DBaseTexture9* base=nullptr;
                if(FAILED(d->GetTexture(i,&base))||!base)continue;
                if(Classify(base)==kind){
                    auto* replacement=filter.Replacement(d,base,kind);
                    if(replacement&&SUCCEEDED(d->SetTexture(i,replacement))){saved[i]=base;changed|=1u<<i;++draws[kind];continue;}
                }
                base->Release();
            }
        }
        ~Scope(){for(unsigned i=0;changed&&i<16;++i)if(changed&(1u<<i)){device->SetTexture(i,saved[i]);saved[i]->Release();changed&=~(1u<<i);}}
        Scope(const Scope&)=delete;
        Scope& operator=(const Scope&)=delete;
    };
};
}
