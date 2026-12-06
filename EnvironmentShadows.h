#pragma once
#include <windows.h>
#include <d3d9.h>
#include <fstream>
#include <filesystem>
#include <unordered_map>
#include <type_traits>
#include "TrackShadowMesh.h"
#include "EnvironmentShadowShader.h"
#include "TrackShadowPixel.h"
#include "SkyCompiler.h"
#include "NativeFlares.h"
#include "MovingShadowMath.h"
#include "NativeSceneryShadows.h"
#include "NativeDebrisShadows.h"

namespace EnvironmentShadows {
inline unsigned recorded=0,maps=0,receivers=0,rejected=0,cached=0,selected=0,inlineReceivers=0,mapTriangles=0,depthPrepassReceivers=0,targetRejects=0,mapFailures=0;
inline unsigned inlinePixelCreated=0,inlinePixelRejected=0,inlineVertexRejected=0,inlineStateRejected=0,inlineDrawRejected=0,mapViewRejected=0,mapEmpty=0,mapDeviceRejected=0;
inline HRESULT inlinePixelResult=0;
inline std::string inlinePixelCompilerMessage;
inline unsigned nativeCameraMaps=0,matrixCameraMaps=0;
inline unsigned vehicleReceivers=0,vehicleViewRejected=0,vehicleViewSamples=0;
inline unsigned matrixVehicleViews=0;
inline unsigned movingCaptured=0,movingReplayed=0,movingRejected=0,movingTriangles=0;
inline float lastMatrixEye[3]{},lastMapEye[3]{};
inline std::wstring trackPath;
inline bool matrixVehicleFallback=false;
template<class T> void Release(T*& p){if(p){p->Release();p=nullptr;}}
struct Options {
    bool enabled=false;
    float strength=.42f,extent=100.f,bias=.0008f;
    unsigned size=1536,draws=96,triangles=60000;
    bool foliage=true;
    bool vehicleCasters=true;
    bool sceneryState=true;
    bool debrisCasters=true;
    unsigned debrisTriangles=3000;
    unsigned vehicleTriangles=8000,vehicleDraws=96;
};
struct IndexedDraw {INT base=0;UINT min=0,num=0,start=0;};
struct Receiver {
    SolarLighting::Shape shape=SolarLighting::Shape::None;
    float world[16]{},wvp[16]{};
    IDirect3DBaseTexture9* alpha=nullptr;
    DWORD ref=0,func=D3DCMP_GREATEREQUAL,u=D3DTADDRESS_WRAP,v=D3DTADDRESS_WRAP;
    bool depthWrite=true;
    ~Receiver(){Release(alpha);}
};
class Renderer {
    std::vector<TrackShadowMesh::Tile> tiles;
    std::vector<TrackShadowMesh::Block> tileBlocks;
    std::vector<TrackShadowMesh::OverrideRow> sceneryRows;
    std::vector<uint8_t> sceneryUsed,sceneryDisabled;
    bool sceneryDirty=false;
    DebrisShadowMesh::Models debrisModels;
    struct DebrisTrack{uint32_t key=0,owner=65535;EnvironmentShadowMath::Vec pos{};};
    std::unordered_map<uint32_t,DebrisTrack> debrisTracks;
    std::vector<float> debrisVertices;
    unsigned lastDebrisTriangles=0;
    unsigned PrepareDebris(const Options& options,const EnvironmentShadowMath::Vec& eye,unsigned vehicleBudget){
        debrisVertices.clear();NativeDebrisShadows::matched=NativeDebrisShadows::triangles=0;
        std::vector<NativeDebrisShadows::Actor> actors;
        if(!options.debrisCasters||!options.sceneryState||!NativeSceneryShadows::matched||debrisModels.empty()||!NativeDebrisShadows::Snapshot(actors)){debrisTracks.clear();return 0;}
        const unsigned cap=std::min(options.debrisTriangles,(options.triangles-vehicleBudget)/8);
        std::sort(actors.begin(),actors.end(),[&](const auto& a,const auto& b){return EnvironmentShadowMath::DistanceSquared(eye,{a.pose[12],a.pose[13],a.pose[14]})<EnvironmentShadowMath::DistanceSquared(eye,{b.pose[12],b.pose[13],b.pose[14]});});
        std::unordered_map<uint32_t,DebrisTrack> next;
        unsigned total=0;
        for(const auto& actor:actors){
            const auto model=debrisModels.find(actor.key);if(model==debrisModels.end())continue;
            const EnvironmentShadowMath::Vec pos{actor.pose[12],actor.pose[13],actor.pose[14]};
            unsigned owner=65535;auto tracked=debrisTracks.find(actor.address);
            if(tracked!=debrisTracks.end()&&tracked->second.key==actor.key&&tracked->second.owner<sceneryDisabled.size()&&sceneryDisabled[tracked->second.owner]&&
               EnvironmentShadowMath::DistanceSquared(pos,tracked->second.pos)<400.f)owner=tracked->second.owner;
            else owner=DebrisShadowMesh::Match(model->second,pos,sceneryDisabled);
            if(owner==65535)continue;
            next.emplace(actor.address,DebrisTrack{actor.key,owner,pos});++NativeDebrisShadows::matched;
            const unsigned n=static_cast<unsigned>(model->second.xyz.size()/9);
            if(EnvironmentShadowMath::DistanceSquared(eye,pos)>options.extent*options.extent*4.f||!MovingShadowMath::Fits(total,n,cap))continue;
            DebrisShadowMesh::Expand(model->second,actor.pose,debrisVertices);total+=n;
        }
        debrisTracks.swap(next);NativeDebrisShadows::triangles=total;return total;
    }
    std::vector<unsigned> selectedTiles;
    std::vector<float> vertexData;
    SolarLighting::Matrix inverseVP{};
    SolarLighting::Matrix vehicleInverseVP{};
    EnvironmentShadowMath::Vec vehicleEye{};
    unsigned vehicleViewAge=3;
    bool vehicleViewFromMap=false;
    EnvironmentShadowMath::Vec camera{};
    IDirect3DSurface9* target=nullptr;
    IDirect3DTexture9* map=nullptr;
    IDirect3DSurface9* mapSurface=nullptr,*depth=nullptr;
    IDirect3DVertexBuffer9* worldVB=nullptr;
    IDirect3DVertexDeclaration9* worldDecl=nullptr;
    IDirect3DVertexShader9* casterVS=nullptr;
    IDirect3DPixelShader9* casterPS=nullptr,*receiverPS=nullptr;
    IDirect3DStateBlock9* savedState=nullptr;
    struct VertexEntry{IDirect3DVertexShader9* original=nullptr,*shader=nullptr;SolarLighting::Shape shape=SolarLighting::Shape::None;};
    struct PixelEntry{IDirect3DPixelShader9* original=nullptr,*shader=nullptr;};
    std::vector<VertexEntry> vertices;
    std::vector<PixelEntry> pixels;
    struct MovingDraw {
        IDirect3DVertexBuffer9* vb=nullptr;IDirect3DIndexBuffer9* ib=nullptr;IDirect3DVertexDeclaration9* decl=nullptr;
        UINT offset=0,stride=0,count=0;D3DPRIMITIVETYPE type=D3DPT_TRIANGLELIST;
        IndexedDraw args{};float world[16]{};
        void Clear(){Release(vb);Release(ib);Release(decl);}
    };
    std::vector<MovingDraw> movingNow,movingPrevious;
    unsigned movingNowTriangles=0;
    static void ClearMoving(std::vector<MovingDraw>& draws){for(auto& x:draws)x.Clear();draws.clear();}
    void CaptureMoving(IDirect3DDevice9* d,const Receiver& r,D3DPRIMITIVETYPE type,UINT count,const IndexedDraw& args,const Options& options){
        if(!options.vehicleCasters||r.shape!=SolarLighting::Shape::Vehicle||r.alpha||r.func==0||!args.num||
           movingNow.size()>=options.vehicleDraws||!MovingShadowMath::Fits(movingNowTriangles,count,MovingShadowMath::Capacity(options.triangles,options.vehicleTriangles)))return;
        const EnvironmentShadowMath::Vec pos{r.world[3],r.world[7],r.world[11]};
        if(EnvironmentShadowMath::DistanceSquared(pos,vehicleEye)>options.extent*options.extent*4.f)return;
        MovingDraw x;UINT freq=0;D3DVERTEXBUFFER_DESC vb{};D3DINDEXBUFFER_DESC ib{};
        bool ok=SUCCEEDED(d->GetStreamSourceFreq(0,&freq))&&freq==1&&SUCCEEDED(d->GetStreamSource(0,&x.vb,&x.offset,&x.stride))&&x.vb&&x.stride>=12&&
            SUCCEEDED(d->GetIndices(&x.ib))&&x.ib&&SUCCEEDED(d->GetVertexDeclaration(&x.decl))&&x.decl&&
            SUCCEEDED(x.vb->GetDesc(&vb))&&SUCCEEDED(x.ib->GetDesc(&ib))&&!(vb.Usage&D3DUSAGE_DYNAMIC)&&!(ib.Usage&D3DUSAGE_DYNAMIC);
        if(ok){
            D3DVERTEXELEMENT9 elements[MAXD3DDECLLENGTH+1]{};UINT n=MAXD3DDECLLENGTH+1;bool position=false;
            ok=SUCCEEDED(x.decl->GetDeclaration(elements,&n));
            if(ok)for(UINT j=0;j<n&&elements[j].Stream!=0xff;++j){const auto& e=elements[j];
                if(e.Stream!=0){ok=false;break;}
                if(e.Usage==D3DDECLUSAGE_POSITION&&e.UsageIndex==0&&e.Method==D3DDECLMETHOD_DEFAULT&&
                   (e.Type==D3DDECLTYPE_FLOAT3||e.Type==D3DDECLTYPE_FLOAT4)&&e.Offset+(e.Type==D3DDECLTYPE_FLOAT3?12u:16u)<=x.stride)position=true;
            }
            const unsigned indexSize=ib.Format==D3DFMT_INDEX16?2:ib.Format==D3DFMT_INDEX32?4:0;
            ok=ok&&position&&MovingShadowMath::IndexedRange(args.base,args.min,args.num,args.start,count,type==D3DPT_TRIANGLELIST,x.stride,x.offset,vb.Size,ib.Size,indexSize);
        }
        if(!ok){x.Clear();++movingRejected;return;}
        x.type=type;x.count=count;x.args=args;memcpy(x.world,r.world,sizeof(x.world));
        for(const auto& old:movingNow)if(old.vb==x.vb&&old.ib==x.ib&&old.decl==x.decl&&old.offset==x.offset&&old.stride==x.stride&&old.type==x.type&&old.count==x.count&&
            old.args.base==args.base&&old.args.start==args.start&&old.args.min==args.min&&old.args.num==args.num&&!memcmp(old.world,x.world,sizeof(x.world))){x.Clear();return;}
        movingNow.push_back(x);movingNowTriangles+=count;++movingCaptured;
    }
    unsigned MovingBudget(const Options& options)const{
        if(!options.vehicleCasters)return 0;
        unsigned total=0,draws=0;
        const unsigned cap=MovingShadowMath::Capacity(options.triangles,options.vehicleTriangles);
        for(const auto& x:movingPrevious){if(draws>=options.vehicleDraws)break;if(MovingShadowMath::Fits(total,x.count,cap)){total+=x.count;++draws;}}
        return total;
    }
    void ReplayMoving(IDirect3DDevice9* d,const Options& options,unsigned budget){
        movingTriangles=0;unsigned draws=0;
        for(const auto& x:movingPrevious){
            if(draws>=options.vehicleDraws)break;if(!MovingShadowMath::Fits(movingTriangles,x.count,budget))continue;
            const EnvironmentShadowMath::Vec pos{x.world[3],x.world[7],x.world[11]};
            if(EnvironmentShadowMath::DistanceSquared(pos,camera)>options.extent*options.extent*4.f)continue;
            float local[12]{};EnvironmentShadowMath::LocalLight(light,x.world,local);
            if(FAILED(d->SetVertexDeclaration(x.decl))||FAILED(d->SetStreamSource(0,x.vb,x.offset,x.stride))||
               FAILED(d->SetIndices(x.ib))||FAILED(d->SetVertexShaderConstantF(0,local,3))){++movingRejected;continue;}
            ++draws;
            if(SUCCEEDED(d->DrawIndexedPrimitive(x.type,x.args.base,x.args.min,x.args.num,x.args.start,x.count))){movingTriangles+=x.count;++movingReplayed;}
            else ++movingRejected;
        }
    }
    bool loadAttempted=false,attempted=false,generated=false,frameStarted=false,mapValid=false,targetEligible=false;
    unsigned textureSize=0,vertexCapacity=0,triangleCount=0,overlayDraws=0,overlayTriangles=0,mapBudget=0,mapAttempts=0;
    float light[16]{},shadowWeight=0.f;
    bool SaveState(IDirect3DDevice9* d){
        if(!savedState&&FAILED(d->CreateStateBlock(D3DSBT_ALL,&savedState)))return false;
        return savedState&&SUCCEEDED(savedState->Capture());
    }
    template<class Shader> bool Compile(IDirect3DDevice9* d,const char* source,const char* profile,Shader** out){
        const auto h=GetModuleHandleW(L"d3dx9_30.dll");
        const auto fn=h?reinterpret_cast<SkyCompiler::CompileFn>(GetProcAddress(h,"D3DXCompileShader")):nullptr;
        if(!fn)return false;
        SkyCompiler::Buffer* code=nullptr,*errors=nullptr;
        HRESULT hr=fn(source,static_cast<UINT>(strlen(source)),nullptr,nullptr,"main",profile,0,&code,&errors,nullptr);
        if(SUCCEEDED(hr)&&code){
            if constexpr(std::is_same_v<Shader,IDirect3DVertexShader9>)hr=d->CreateVertexShader(static_cast<const DWORD*>(code->GetBufferPointer()),out);
            else hr=d->CreatePixelShader(static_cast<const DWORD*>(code->GetBufferPointer()),out);
        }
        Release(code);Release(errors);return SUCCEEDED(hr)&&*out;
    }
    bool LoadTrack(){
        if(loadAttempted)return !tiles.empty();
        loadAttempted=true;
        try{
            std::ifstream file(std::filesystem::path(trackPath),std::ios::binary);
            if(file&&TrackShadowMesh::Load(file,tiles,&sceneryRows)){
                cached=static_cast<unsigned>(tiles.size());tileBlocks=TrackShadowMesh::BuildBlocks(tiles);
                sceneryUsed.assign(sceneryRows.size(),0);
                for(const auto& t:tiles){recorded+=t.triangles;for(auto owner:t.owners)if(owner<sceneryUsed.size())sceneryUsed[owner]=1;}
                try{if(!sceneryRows.empty()){const std::filesystem::path trackFile(trackPath);
                    const auto debrisName=trackFile.filename()==L"W2CWorldShadowMesh.bin"?L"W2CDebrisShadowMesh.bin":L"DebrisShadowMesh.bin";
                    std::ifstream debris(trackFile.parent_path()/debrisName,std::ios::binary);
                    if(debris)DebrisShadowMesh::Load(debris,debrisModels,sceneryRows.size());}}catch(...){debrisModels.clear();}
                return true;
            }
        }catch(...){tiles.clear();}
        return false;
    }
    bool Prepare(IDirect3DDevice9* d,unsigned size){
        if(!LoadTrack())return false;
        // Older hardware may require power-of-two render-target textures.
        if(size==1536){D3DCAPS9 caps{};if(FAILED(d->GetDeviceCaps(&caps))||(caps.TextureCaps&D3DPTEXTURECAPS_POW2))size=1024;}
        if(map&&mapSurface&&depth&&casterVS&&casterPS&&worldDecl&&textureSize==size)return true;
        if(attempted)return false;
        attempted=true;textureSize=size;
        D3DCAPS9 caps{};
        if(FAILED(d->GetDeviceCaps(&caps))||caps.VertexShaderVersion<D3DVS_VERSION(3,0)||caps.PixelShaderVersion<D3DPS_VERSION(3,0))return false;
        const char* castVertex=R"HLSL(
float4 L0:register(c0);float4 L1:register(c1);float4 L2:register(c2);
struct Output{float4 pos:POSITION0;float depth:TEXCOORD0;};
Output main(float3 xyz:POSITION0){Output o;float4 p=float4(xyz,1);
o.pos=float4(dot(p,L0),dot(p,L1),dot(p,L2),1);o.depth=o.pos.z;return o;}
)HLSL";
        const char* castPixel=R"HLSL(float4 main(float d:TEXCOORD0):COLOR0{return float4(d,d,d,1);})HLSL";
        const char* receivePixel=R"HLSL(
sampler2D Shadow:register(s0);sampler2D Cutout:register(s1);float4 Params:register(c0);float4 Alpha:register(c1);
float4 main(float2 uv:TEXCOORD0,float3 p:TEXCOORD8):COLOR0{
if(Alpha.x>0.5)clip(tex2D(Cutout,uv).a-Alpha.y);
p.xy=float2(p.x*.5+.5,-p.y*.5+.5)+Params.z*.5;
float edge=saturate(min(min(p.x,p.y),min(1-p.x,1-p.y))*16);
edge*=saturate(min(p.z,1-p.z)*20);
float z=p.z-Params.y;
float2 fracUV=frac(p.xy/Params.z-.5);
float2 origin=(floor(p.xy/Params.z-.5)+.5)*Params.z;
float a=step(tex2D(Shadow,origin).r,z);
float b=step(tex2D(Shadow,origin+float2(Params.z,0)).r,z);
float c=step(tex2D(Shadow,origin+float2(0,Params.z)).r,z);
float e=step(tex2D(Shadow,origin+Params.zz).r,z);
return float4(0,0,0,lerp(lerp(a,b,fracUV.x),lerp(c,e,fracUV.x),fracUV.y)*Params.x*edge);}
)HLSL";
        if(!Compile(d,castVertex,"vs_3_0",&casterVS)||!Compile(d,castPixel,"ps_3_0",&casterPS))return false;
        Compile(d,receivePixel,"ps_3_0",&receiverPS);
        const D3DVERTEXELEMENT9 decl[]{{0,0,D3DDECLTYPE_FLOAT3,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_POSITION,0},D3DDECL_END()};
        if(FAILED(d->CreateVertexDeclaration(decl,&worldDecl)))return false;
        if(FAILED(d->CreateTexture(size,size,1,D3DUSAGE_RENDERTARGET,D3DFMT_R32F,D3DPOOL_DEFAULT,&map,nullptr))||
           FAILED(map->GetSurfaceLevel(0,&mapSurface)))return false;
        if(FAILED(d->CreateDepthStencilSurface(size,size,D3DFMT_D24X8,D3DMULTISAMPLE_NONE,0,TRUE,&depth,nullptr))&&
           FAILED(d->CreateDepthStencilSurface(size,size,D3DFMT_D16,D3DMULTISAMPLE_NONE,0,TRUE,&depth,nullptr)))return false;
        return true;
    }
    bool PrepareGeometry(IDirect3DDevice9* d,std::vector<unsigned> next){
        if(!sceneryDirty&&next==selectedTiles&&(worldVB||!triangleCount))return true;
        if(next.empty()){triangleCount=0;selectedTiles.clear();return false;}
        vertexData.clear();
        unsigned count=0;for(auto id:next)count+=tiles[id].triangles;
        vertexData.reserve(static_cast<size_t>(count)*9);
        for(auto id:next)TrackShadowMesh::Expand(tiles[id],vertexData,sceneryDisabled);
        count=static_cast<unsigned>(vertexData.size()/9);
        if(!count){selectedTiles=std::move(next);triangleCount=mapTriangles=0;selected=static_cast<unsigned>(selectedTiles.size());sceneryDirty=false;return true;}
        const UINT bytes=static_cast<UINT>(vertexData.size()*sizeof(float));
        if(!worldVB||vertexCapacity<bytes){
            Release(worldVB);vertexCapacity=0;
            if(FAILED(d->CreateVertexBuffer(bytes,D3DUSAGE_WRITEONLY|D3DUSAGE_DYNAMIC,0,D3DPOOL_DEFAULT,&worldVB,nullptr)))return false;
            vertexCapacity=bytes;
        }
        void* p=nullptr;
        if(FAILED(worldVB->Lock(0,bytes,&p,D3DLOCK_DISCARD))||!p)return false;
        memcpy(p,vertexData.data(),bytes);worldVB->Unlock();
        selectedTiles=std::move(next);triangleCount=count;selected=static_cast<unsigned>(selectedTiles.size());mapTriangles=count;sceneryDirty=false;return true;
    }
    bool MainTarget(IDirect3DDevice9* d){
        IDirect3DSurface9* active=nullptr,*back=nullptr;
        if(FAILED(d->GetRenderTarget(0,&active))||!active)return false;
        if(target==active){active->Release();return targetEligible;}
        Release(target);target=active;
        D3DSURFACE_DESC a{},b{};
        bool ok=SUCCEEDED(active->GetDesc(&a))&&SUCCEEDED(d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back))&&back&&
            SUCCEEDED(back->GetDesc(&b))&&a.Width==b.Width&&a.Height==b.Height&&a.Width>=640&&a.Height>=360;
        D3DVIEWPORT9 vp{};
        ok=ok&&SUCCEEDED(d->GetViewport(&vp))&&vp.Width>=a.Width*9/10&&vp.Height>=a.Height*9/10;
        IDirect3DCubeTexture9* cube=nullptr;
        if(SUCCEEDED(active->GetContainer(IID_IDirect3DCubeTexture9,reinterpret_cast<void**>(&cube)))&&cube){cube->Release();ok=false;}
        Release(back);
        targetEligible=ok;if(!ok)++targetRejects;
        return ok;
    }
    bool Capture(IDirect3DDevice9* d,Receiver& r,SolarLighting::Shape shape,int sampler,bool foliage){
        DWORD blend=0,alpha=0,z=0,write=0;
        if(FAILED(d->GetRenderState(D3DRS_ALPHABLENDENABLE,&blend))||blend||
           FAILED(d->GetRenderState(D3DRS_ALPHATESTENABLE,&alpha))||
           FAILED(d->GetRenderState(D3DRS_ZENABLE,&z))||!z||FAILED(d->GetRenderState(D3DRS_ZWRITEENABLE,&write)))return false;
        r.depthWrite=write!=0;if(!r.depthWrite)++depthPrepassReceivers;
        r.shape=shape;r.world[15]=1.f;
        if(FAILED(d->GetVertexShaderConstantF(shape==SolarLighting::Shape::Vehicle?10:0,r.wvp,4)))return false;
        if(shape==SolarLighting::Shape::Vehicle){
            const auto* p=NativeFlares::primaryViewEye;
            const bool nativeView=NativeFlares::primaryEyeAge<3&&EnvironmentShadowMath::DistanceSquared(vehicleEye,{p[0],p[1],p[2]})<=100.f;
            const bool mapView=matrixVehicleFallback&&vehicleViewFromMap&&generated&&mapValid&&vehicleViewAge==0&&EnvironmentShadowMath::DistanceSquared(vehicleEye,camera)<=100.f;
            if(vehicleViewAge>=2||(!nativeView&&!mapView)||
               !EnvironmentShadowMath::VehicleWorld(vehicleInverseVP,r.wvp,r.world)) {++vehicleViewRejected;return false;}
            const EnvironmentShadowMath::Vec position{r.world[3],r.world[7],r.world[11]};
            if(EnvironmentShadowMath::DistanceSquared(position,vehicleEye)>500.f*500.f){++vehicleViewRejected;return false;}
        }else if(shape==SolarLighting::Shape::WorldReflect){
            // This verified layout uses world-space vertices. When a map is
            // ready, compare recovered eye positions rather than view rotation.
            if(generated&&NativeFlares::primaryEyeAge>=3){SolarLighting::Matrix inv{};EnvironmentShadowMath::Vec eye{};
                if(!SolarLighting::Invert(r.wvp,inv)||!EnvironmentShadowMath::PerspectiveCamera(inv,eye)||
                    EnvironmentShadowMath::DistanceSquared(eye,camera)>400.f)return false;}
            r.world[0]=r.world[5]=r.world[10]=1.f;
        }else if(FAILED(d->GetVertexShaderConstantF(4,r.world,shape==SolarLighting::Shape::World?4:3)))return false;
        if(shape!=SolarLighting::Shape::Vehicle&&vehicleViewAge!=0){
            SolarLighting::Matrix candidate{};EnvironmentShadowMath::Vec eye{};
            if(SolarLighting::InverseFromWorld(r.wvp,r.world,candidate)&&EnvironmentShadowMath::PerspectiveCamera(candidate,eye)){
                const auto* p=NativeFlares::primaryViewEye;
                if(NativeFlares::primaryEyeAge<3&&EnvironmentShadowMath::DistanceSquared(eye,{p[0],p[1],p[2]})<100.f){
                    vehicleInverseVP=candidate;vehicleEye=eye;vehicleViewAge=0;vehicleViewFromMap=false;++vehicleViewSamples;
                }
            }
        }
        if(alpha&&foliage&&sampler>=0){
            if(SUCCEEDED(d->GetTexture(sampler,&r.alpha))&&r.alpha&&r.alpha->GetType()==D3DRTYPE_TEXTURE&&
               SUCCEEDED(d->GetRenderState(D3DRS_ALPHAREF,&r.ref))&&SUCCEEDED(d->GetRenderState(D3DRS_ALPHAFUNC,&r.func))&&
               (r.func==D3DCMP_GREATER||r.func==D3DCMP_GREATEREQUAL)){
                d->GetSamplerState(sampler,D3DSAMP_ADDRESSU,&r.u);d->GetSamplerState(sampler,D3DSAMP_ADDRESSV,&r.v);
            }else Release(r.alpha);
        }
        if(alpha&&!r.alpha)r.func=0; // inline lighting preserves native alpha; overlay must skip.
        return true;
    }
    bool MakeMap(IDirect3DDevice9* d,const Receiver& r,const float* sun,const Options& options){
        if(!Prepare(d,options.size)){++mapDeviceRejected;return false;}
        if(options.sceneryState){if(NativeSceneryShadows::Poll(sceneryRows,sceneryUsed,sceneryDisabled)){mapValid=false;sceneryDirty=true;}}
        else if(!sceneryDisabled.empty()){sceneryDisabled.clear();mapValid=false;sceneryDirty=true;}
        EnvironmentShadowMath::Vec matrixEye{};
        const bool matrixValid=SolarLighting::InverseFromWorld(r.wvp,r.world,inverseVP)&&EnvironmentShadowMath::PerspectiveCamera(inverseVP,matrixEye);
        if(matrixValid)memcpy(lastMatrixEye,matrixEye.data(),sizeof(lastMatrixEye));
        float next[16]{};
        const auto stableSun=EnvironmentShadowMath::StableSun({sun[0],sun[1],sun[2]},textureSize);
        std::vector<unsigned> nextTiles;bool native=false;
        const unsigned movingBudget=MovingBudget(options);unsigned debrisBudget=0;
        auto select=[&](const EnvironmentShadowMath::Vec& eye){
            if(!EnvironmentShadowMath::LightMatrix(eye,stableSun,options.extent,textureSize,next))return false;
            debrisBudget=PrepareDebris(options,eye,movingBudget);
            nextTiles=TrackShadowMesh::Select(tiles,eye,next,options.triangles-movingBudget-debrisBudget,selectedTiles,&tileBlocks);
            if(nextTiles.empty())return false;
            camera=eye;return true;
        };
        if(NativeFlares::primaryEyeAge<3){const auto* p=NativeFlares::primaryViewEye;native=select({p[0],p[1],p[2]});}
        if(!native&&(!matrixValid||!select(matrixEye))){if(!matrixValid)++mapViewRejected;else ++mapEmpty;return false;}
        // W2C may replace the native flare renderer, so its camera callback is unavailable.
        // Use the same current-frame world-space camera that selected actual map geometry.
        if(matrixVehicleFallback&&!native&&matrixValid){
            vehicleInverseVP=inverseVP;vehicleEye=matrixEye;vehicleViewAge=0;vehicleViewFromMap=true;
            ++vehicleViewSamples;++matrixVehicleViews;
        }
        memcpy(lastMapEye,camera.data(),sizeof(lastMapEye));
        if(mapValid&&!movingBudget&&!movingTriangles&&!debrisBudget&&!lastDebrisTriangles&&mapBudget==options.triangles&&!memcmp(next,light,sizeof(light)))return true;
        mapValid=false;memcpy(light,next,sizeof(light));
        if(!PrepareGeometry(d,std::move(nextTiles))){++mapDeviceRejected;return false;}
        IDirect3DSurface9* extra=nullptr;
        if(SUCCEEDED(d->GetRenderTarget(1,&extra))&&extra){extra->Release();++mapDeviceRejected;return false;}
        IDirect3DSurface9* oldDepth=nullptr,*oldTarget=nullptr;
        D3DVIEWPORT9 oldViewport{};
        if(!SaveState(d)){++mapDeviceRejected;return false;}
        bool ok=SUCCEEDED(d->GetRenderTarget(0,&oldTarget))&&oldTarget&&
            SUCCEEDED(d->GetDepthStencilSurface(&oldDepth))&&oldDepth&&SUCCEEDED(d->GetViewport(&oldViewport));
        if(ok){
            d->SetDepthStencilSurface(nullptr);
            ok=SUCCEEDED(d->SetRenderTarget(0,mapSurface))&&SUCCEEDED(d->SetDepthStencilSurface(depth));
            const D3DVIEWPORT9 vp{0,0,textureSize,textureSize,0.f,1.f};
            ok=ok&&SUCCEEDED(d->SetViewport(&vp))&&SUCCEEDED(d->Clear(0,nullptr,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0xffffffff,1.f,0));
            if(ok){
                d->SetVertexShader(casterVS);d->SetPixelShader(casterPS);d->SetVertexDeclaration(worldDecl);
                d->SetStreamSourceFreq(0,1);d->SetStreamSource(0,worldVB,0,12);d->SetIndices(nullptr);d->SetVertexShaderConstantF(0,light,3);
                d->SetRenderState(D3DRS_ZENABLE,TRUE);d->SetRenderState(D3DRS_ZWRITEENABLE,TRUE);d->SetRenderState(D3DRS_ZFUNC,D3DCMP_LESSEQUAL);
                d->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);
                d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);d->SetRenderState(D3DRS_STENCILENABLE,FALSE);
                d->SetRenderState(D3DRS_CLIPPLANEENABLE,0);d->SetRenderState(D3DRS_FILLMODE,D3DFILL_SOLID);
                d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);d->SetRenderState(D3DRS_COLORWRITEENABLE,15);
                d->SetRenderState(D3DRS_SRGBWRITEENABLE,FALSE);d->SetRenderState(D3DRS_CLIPPING,TRUE);
                d->SetRenderState(D3DRS_DEPTHBIAS,0);d->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS,0);
                ok=!triangleCount||SUCCEEDED(d->DrawPrimitive(D3DPT_TRIANGLELIST,0,triangleCount));
                if(ok&&debrisBudget){const HRESULT hr=d->DrawPrimitiveUP(D3DPT_TRIANGLELIST,debrisBudget,debrisVertices.data(),12);if(FAILED(hr))NativeDebrisShadows::triangles=0;}
                if(ok)ReplayMoving(d,options,movingBudget);
            }
            d->SetDepthStencilSurface(nullptr);d->SetRenderTarget(0,oldTarget);d->SetDepthStencilSurface(oldDepth);
            d->SetViewport(&oldViewport);savedState->Apply();
        }
        Release(oldDepth);Release(oldTarget);
        if(ok){++maps;if(native)++nativeCameraMaps;else ++matrixCameraMaps;mapValid=true;mapBudget=options.triangles-movingBudget-debrisBudget;lastDebrisTriangles=debrisBudget;}else ++mapDeviceRejected;
        return ok;
    }
    IDirect3DVertexShader9* Vertex(IDirect3DDevice9* d,IDirect3DVertexShader9* source,SolarLighting::Shape shape){
        for(auto& p:vertices)if(p.original==source&&p.shape==shape)return p.shader;
        if(vertices.size()>=256)return nullptr;
        IDirect3DVertexShader9* result=nullptr;
        UINT size=0;
        if(SUCCEEDED(source->GetFunction(nullptr,&size))&&size>=8&&size<=262144&&size%4==0){
            std::vector<DWORD> code(size/4),out;
            if(SUCCEEDED(source->GetFunction(code.data(),&size))&&size%4==0&&size/4<=code.size()&&
               EnvironmentShadowShader::ExtendKnown(code.data(),size/4,shape,false,out))
                d->CreateVertexShader(out.data(),&result);
        }
        if(!result)++inlineVertexRejected;source->AddRef();vertices.push_back({source,result,shape});return result;
    }
    IDirect3DPixelShader9* Pixel(IDirect3DDevice9* d,IDirect3DPixelShader9* source){
        for(auto& p:pixels)if(p.original==source)return p.shader;
        if(pixels.size()>=256)return nullptr;
        IDirect3DPixelShader9* result=nullptr;
        UINT size=0;
        if(SUCCEEDED(source->GetFunction(nullptr,&size))&&size>=8&&size<=262144&&size%4==0){
            std::vector<DWORD> code(size/4),extended;
            if(SUCCEEDED(source->GetFunction(code.data(),&size))&&size%4==0&&size/4<=code.size()&&TrackShadowPixel::Extend(code.data(),size/4,extended)){
                inlinePixelResult=d->CreatePixelShader(extended.data(),&result);
                if(!result){
                    const auto module=GetModuleHandleW(L"d3dx9_30.dll");
                    const auto dis=module?reinterpret_cast<SkyCompiler::DisassembleFn>(GetProcAddress(module,"D3DXDisassembleShader")):nullptr;
                    const auto as=module?reinterpret_cast<SkyCompiler::AssembleFn>(GetProcAddress(module,"D3DXAssembleShader")):nullptr;
                    SkyCompiler::Buffer *listing=nullptr,*bytecode=nullptr,*errors=nullptr;
                    if(dis&&as&&SUCCEEDED(dis(code.data(),FALSE,nullptr,&listing))&&listing){
                        const auto assembly=TrackShadowPixel::Assembly(SkyCompiler::Text(listing));
                        if(!assembly.empty()){
                            HRESULT hr=as(assembly.c_str(),static_cast<UINT>(assembly.size()),nullptr,nullptr,0,&bytecode,&errors);
                            if(errors)inlinePixelCompilerMessage=SkyCompiler::Text(errors);
                            if(SUCCEEDED(hr)&&bytecode)inlinePixelResult=d->CreatePixelShader(static_cast<const DWORD*>(bytecode->GetBufferPointer()),&result);
                        }
                    }
                    Release(listing);Release(bytecode);Release(errors);
                }
            }
        }
        if(result)++inlinePixelCreated;else ++inlinePixelRejected;
        source->AddRef();pixels.push_back({source,result});return result;
    }
    void ShadowSampler(IDirect3DDevice9* d,unsigned s){
        d->SetTexture(s,map);
        d->SetSamplerState(s,D3DSAMP_MINFILTER,D3DTEXF_POINT);d->SetSamplerState(s,D3DSAMP_MAGFILTER,D3DTEXF_POINT);
        d->SetSamplerState(s,D3DSAMP_MIPFILTER,D3DTEXF_NONE);d->SetSamplerState(s,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP);
        d->SetSamplerState(s,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);d->SetSamplerState(s,D3DSAMP_SRGBTEXTURE,FALSE);
    }
    bool Constants(IDirect3DDevice9* d,const Receiver& r){
        const float one[]{1.f,0.f,0.f,0.f};
        float local[12]{};const float* transform=light;
        if(r.shape==SolarLighting::Shape::Vehicle){EnvironmentShadowMath::LocalLight(light,r.world,local);transform=local;}
        return SUCCEEDED(d->SetVertexShaderConstantF(EnvironmentShadowShader::Constant,transform,3))&&
               SUCCEEDED(d->SetVertexShaderConstantF(EnvironmentShadowShader::Constant+3,one,1));
    }
    template<class Call> HRESULT Inline(IDirect3DDevice9* d,const Receiver& r,const Options& options,bool& applied,Call&& call){
        IDirect3DVertexShader9* originalVS=nullptr;IDirect3DPixelShader9* originalPS=nullptr;
        d->GetVertexShader(&originalVS);d->GetPixelShader(&originalPS);
        auto* vs=originalVS?Vertex(d,originalVS,r.shape):nullptr;
        auto* ps=originalPS?Pixel(d,originalPS):nullptr;
        if(!vs||!ps){Release(originalVS);Release(originalPS);return call();}
        float savedVS[16]{},savedPS[16]{};
        IDirect3DBaseTexture9* oldTexture=nullptr;
        constexpr D3DSAMPLERSTATETYPE states[]{D3DSAMP_MINFILTER,D3DSAMP_MAGFILTER,D3DSAMP_MIPFILTER,D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV,D3DSAMP_SRGBTEXTURE};
        DWORD old[6]{};
        bool ok=SUCCEEDED(d->GetVertexShaderConstantF(80,savedVS,4))&&SUCCEEDED(d->GetPixelShaderConstantF(200,savedPS,4))&&SUCCEEDED(d->GetTexture(15,&oldTexture));
        for(unsigned j=0;j<6&&ok;++j)ok=SUCCEEDED(d->GetSamplerState(15,states[j],&old[j]));
        if(!ok){++inlineStateRejected;Release(oldTexture);Release(originalVS);Release(originalPS);return call();}
        const float inv=1.f/textureSize;
        const float values[]{.5f,-.5f,.5f+inv*.5f,.5f+inv*.5f,shadowWeight*options.strength,options.bias,options.bias*2.f,0.f,inv,-inv*.5f,65536.f,0.f,1.f,16.f,.25f,0.f};
        ok=Constants(d,r)&&SUCCEEDED(d->SetPixelShaderConstantF(200,values,4))&&SUCCEEDED(d->SetVertexShader(vs))&&SUCCEEDED(d->SetPixelShader(ps));
        if(ok)ShadowSampler(d,15);
        if(!ok){++inlineStateRejected;d->SetVertexShader(originalVS);d->SetPixelShader(originalPS);}
        const HRESULT result=call();
        d->SetVertexShader(originalVS);d->SetPixelShader(originalPS);
        d->SetVertexShaderConstantF(80,savedVS,4);d->SetPixelShaderConstantF(200,savedPS,4);d->SetTexture(15,oldTexture);
        for(unsigned j=0;j<6;++j)d->SetSamplerState(15,states[j],old[j]);
        Release(oldTexture);Release(originalVS);Release(originalPS);
        if(ok&&SUCCEEDED(result)){applied=true;++inlineReceivers;++receivers;if(r.shape==SolarLighting::Shape::Vehicle)++vehicleReceivers;}
        else if(ok){++inlineDrawRejected;return call();}
        return result;
    }
    template<class Call> void Overlay(IDirect3DDevice9* d,const Receiver& r,const Options& options,Call&& call){
        if(r.func==0||!receiverPS)return;
        IDirect3DVertexShader9* original=nullptr;
        if(FAILED(d->GetVertexShader(&original))||!original)return;
        auto* vs=Vertex(d,original,r.shape);Release(original);
        if(!vs||!SaveState(d))return;
        const float params[]{shadowWeight*options.strength,options.bias,1.f/static_cast<float>(textureSize),0.f};
        bool ok=SUCCEEDED(d->SetVertexShader(vs))&&SUCCEEDED(d->SetPixelShader(receiverPS))&&Constants(d,r)&&SUCCEEDED(d->SetPixelShaderConstantF(0,params,1));
        if(ok){
            const float alpha[]{r.alpha?1.f:0.f,(static_cast<float>(r.ref)+(r.func==D3DCMP_GREATER?.5f:0.f))/255.f,0.f,0.f};
            d->SetPixelShaderConstantF(1,alpha,1);ShadowSampler(d,0);d->SetTexture(1,r.alpha);
            if(r.alpha){d->SetSamplerState(1,D3DSAMP_ADDRESSU,r.u);d->SetSamplerState(1,D3DSAMP_ADDRESSV,r.v);}
            d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);d->SetRenderState(D3DRS_ZWRITEENABLE,FALSE);d->SetRenderState(D3DRS_ZFUNC,D3DCMP_EQUAL);
            d->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
            d->SetRenderState(D3DRS_BLENDOP,D3DBLENDOP_ADD);d->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE,FALSE);
            d->SetRenderState(D3DRS_COLORWRITEENABLE,7);d->SetRenderState(D3DRS_STENCILENABLE,FALSE);
            if(SUCCEEDED(call())){++receivers;if(r.shape==SolarLighting::Shape::Vehicle)++vehicleReceivers;}
        }
        savedState->Apply();
    }
public:
    ~Renderer(){Reset();}
    void Reset(){
        Release(savedState);Release(target);Release(mapSurface);Release(map);Release(depth);
        Release(worldVB);Release(worldDecl);Release(casterVS);Release(casterPS);Release(receiverPS);
        for(auto& v:vertices){Release(v.original);Release(v.shader);}vertices.clear();
        for(auto& p:pixels){Release(p.original);Release(p.shader);}pixels.clear();
        ClearMoving(movingNow);ClearMoving(movingPrevious);movingNowTriangles=0;movingTriangles=0;
        debrisTracks.clear();debrisVertices.clear();lastDebrisTriangles=0;
        selectedTiles.clear();vertexData.clear();attempted=generated=frameStarted=mapValid=false;textureSize=vertexCapacity=triangleCount=overlayDraws=overlayTriangles=mapAttempts=0;vehicleViewAge=3;vehicleViewFromMap=false;
    }
    void UnloadTrack(){
        Reset();
        decltype(tiles){}.swap(tiles);decltype(tileBlocks){}.swap(tileBlocks);
        decltype(sceneryRows){}.swap(sceneryRows);decltype(sceneryUsed){}.swap(sceneryUsed);
        decltype(sceneryDisabled){}.swap(sceneryDisabled);decltype(debrisModels){}.swap(debrisModels);
        decltype(vertexData){}.swap(vertexData);sceneryDirty=false;loadAttempted=false;
        recorded=cached=selected=mapTriangles=0;NativeSceneryShadows::matched=NativeSceneryShadows::hidden=0;
    }
    void Present(){Release(target);ClearMoving(movingPrevious);movingPrevious.swap(movingNow);movingNowTriangles=0;generated=frameStarted=false;overlayDraws=overlayTriangles=mapAttempts=0;if(vehicleViewAge<3)++vehicleViewAge;}
    template<class Call,class Shaded> HRESULT Draw(IDirect3DDevice9* d,SolarLighting::Shape shape,D3DPRIMITIVETYPE type,UINT count,
        float weight,const float* sun,const Options& options,int sampler,Call&& original,Shaded&& shaded,const IndexedDraw* indexed=nullptr){
        if(!options.enabled||weight<=0.f||!sun||sun[2]<=.025f||shape==SolarLighting::Shape::None||
            (type!=D3DPT_TRIANGLELIST&&type!=D3DPT_TRIANGLESTRIP)||!count||!MainTarget(d))return shaded(original);
        Receiver r;
        if(!Capture(d,r,shape,sampler,options.foliage)){++rejected;return shaded(original);}
        if(indexed)CaptureMoving(d,r,type,count,*indexed,options);
        if(!generated&&mapAttempts<4){
            ++mapAttempts;frameStarted=true;shadowWeight=weight;
            generated=MakeMap(d,r,sun,options);if(!generated)++mapFailures;
        }
        if(!generated)return shaded(original);
        bool applied=false;
        const HRESULT hr=shaded([&](){return Inline(d,r,options,applied,original);});
        if(SUCCEEDED(hr)&&!applied&&overlayDraws<options.draws&&count<=options.triangles-overlayTriangles){
            Overlay(d,r,options,original);++overlayDraws;overlayTriangles+=count;
        }
        return hr;
    }
};
}
