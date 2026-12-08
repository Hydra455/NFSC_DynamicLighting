#include <windows.h>
#include <d3d9.h>
#include <atomic>
#include <cstring>
#include <new>
#include "DaylightRenderer.h"
#include "DeviceForwarder.h"

namespace {
void InstallGraphicsTimeOption(){
    if(GetPrivateProfileIntW(L"Timecycle",L"GraphicsOption",1,CarbonLighting::iniPath.c_str())!=0)
        NativeTimeOption::Install(&CarbonLighting::ReadHour,&CarbonLighting::SaveHour);
}
}

class Direct3DForwarder final : public IDirect3D9 {
    IDirect3D9* real;
    std::atomic<ULONG> refs{1};
public:
    explicit Direct3DForwarder(IDirect3D9* d):real(d){}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override{
        if(!out)return E_POINTER;
        if(IsEqualIID(id,IID_IUnknown)||IsEqualIID(id,IID_IDirect3D9)){*out=this;AddRef();return S_OK;}
        return real->QueryInterface(id,out);
    }
    ULONG STDMETHODCALLTYPE AddRef() override{return ++refs;}
    ULONG STDMETHODCALLTYPE Release() override{ULONG n=--refs;if(!n){real->Release();delete this;}return n;}
#define FWD(ret,name,args,call) ret STDMETHODCALLTYPE name args override {return real->name call;}
    FWD(HRESULT,RegisterSoftwareDevice,(void* a),(a))
    FWD(UINT,GetAdapterCount,(),())
    FWD(HRESULT,GetAdapterIdentifier,(UINT a,DWORD b,D3DADAPTER_IDENTIFIER9* c),(a,b,c))
    FWD(UINT,GetAdapterModeCount,(UINT a,D3DFORMAT b),(a,b))
    FWD(HRESULT,EnumAdapterModes,(UINT a,D3DFORMAT b,UINT c,D3DDISPLAYMODE* d),(a,b,c,d))
    FWD(HRESULT,GetAdapterDisplayMode,(UINT a,D3DDISPLAYMODE* b),(a,b))
    FWD(HRESULT,CheckDeviceType,(UINT a,D3DDEVTYPE b,D3DFORMAT c,D3DFORMAT d,BOOL e),(a,b,c,d,e))
    FWD(HRESULT,CheckDeviceFormat,(UINT a,D3DDEVTYPE b,D3DFORMAT c,DWORD d,D3DRESOURCETYPE e,D3DFORMAT f),(a,b,c,d,e,f))
    FWD(HRESULT,CheckDeviceMultiSampleType,(UINT a,D3DDEVTYPE b,D3DFORMAT c,BOOL d,D3DMULTISAMPLE_TYPE e,DWORD* f),(a,b,c,d,e,f))
    FWD(HRESULT,CheckDepthStencilMatch,(UINT a,D3DDEVTYPE b,D3DFORMAT c,D3DFORMAT d,D3DFORMAT e),(a,b,c,d,e))
    FWD(HRESULT,CheckDeviceFormatConversion,(UINT a,D3DDEVTYPE b,D3DFORMAT c,D3DFORMAT d),(a,b,c,d))
    FWD(HRESULT,GetDeviceCaps,(UINT a,D3DDEVTYPE b,D3DCAPS9* c),(a,b,c))
    FWD(HMONITOR,GetAdapterMonitor,(UINT a),(a))
#undef FWD
    HRESULT STDMETHODCALLTYPE CreateDevice(UINT a,D3DDEVTYPE b,HWND c,DWORD d,D3DPRESENT_PARAMETERS* e,IDirect3DDevice9** f) override{
        HRESULT hr=real->CreateDevice(a,b,c,d,e,f);
        if(SUCCEEDED(hr)&&f&&*f){
            // W2C needs this before the front end can open Graphics, even
            // while its world-rendering hooks are waiting for gameplay.
            if(CarbonLighting::w2cProfile&&!NativeTimeOption::installed)
                InstallGraphicsTimeOption();
            if(auto* wrapper=new(std::nothrow) DeviceForwarder(*f))*f=wrapper;
        }
        return hr;
    }
};

namespace {
using CreateFn=IDirect3D9* (WINAPI*)(UINT);
CreateFn original=nullptr;
IDirect3D9* WINAPI Create9(UINT sdk){
    ++CarbonLighting::creates;CarbonLighting::WriteStatus();
    IDirect3D9* d=original(sdk);
    if(!d)return nullptr;
    auto* wrapper=new(std::nothrow) Direct3DForwarder(d);
    return wrapper?static_cast<IDirect3D9*>(wrapper):d;
}
bool Install(){
    auto* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    if(!base)return false;
    const auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return false;
    const auto* nt=reinterpret_cast<const IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR32_MAGIC)return false;
    const auto imports=nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if(!imports.VirtualAddress||!imports.Size)return false;
    auto* entry=reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base+imports.VirtualAddress);
    for(size_t i=0;i<imports.Size/sizeof(*entry)&&entry[i].Name;++i){
        const auto& e=entry[i];
        if(_stricmp(reinterpret_cast<const char*>(base+e.Name),"d3d9.dll")||!e.FirstThunk)continue;
        const auto imageSize=nt->OptionalHeader.SizeOfImage;
        if(e.FirstThunk>=imageSize||e.OriginalFirstThunk>=imageSize)continue;
        auto* names=e.OriginalFirstThunk?reinterpret_cast<IMAGE_THUNK_DATA32*>(base+e.OriginalFirstThunk):nullptr;
        auto* slots=reinterpret_cast<IMAGE_THUNK_DATA32*>(base+e.FirstThunk);
        const auto d3d9=GetModuleHandleW(L"d3d9.dll");
        const auto factory=d3d9?GetProcAddress(d3d9,"Direct3DCreate9"):nullptr;
        size_t count=(imageSize-e.FirstThunk)/sizeof(*slots);
        if(names){
            const size_t namesCount=(imageSize-e.OriginalFirstThunk)/sizeof(*names);
            if(namesCount<count)count=namesCount;
        }
        for(size_t n=0;n<count&&slots[n].u1.Function;++n){
            bool match=factory&&slots[n].u1.Function==reinterpret_cast<uintptr_t>(factory);
            if(names&&names[n].u1.AddressOfData&&!IMAGE_SNAP_BY_ORDINAL32(names[n].u1.Ordinal)){
                const auto rva=names[n].u1.AddressOfData;
                if(rva<imageSize&&imageSize-rva>=sizeof(WORD)+sizeof("Direct3DCreate9")){
                    auto* imported=reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base+rva);
                    match=match||memcmp(imported->Name,"Direct3DCreate9",sizeof("Direct3DCreate9"))==0;
                }
            }
            if(!match)continue;
            DWORD protect=0,unused=0;
            if(!VirtualProtect(&slots[n].u1.Function,sizeof(DWORD),PAGE_READWRITE,&protect))return false;
            original=reinterpret_cast<CreateFn>(slots[n].u1.Function);
            slots[n].u1.Function=static_cast<DWORD>(reinterpret_cast<uintptr_t>(&Create9));
            VirtualProtect(&slots[n].u1.Function,sizeof(DWORD),protect,&unused);
            return original!=nullptr;
        }
    }
    return false;
}
}
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID){
    if(reason==DLL_PROCESS_ATTACH){
        DisableThreadLibraryCalls(module);
        wchar_t path[MAX_PATH]{};
        DWORD length=GetModuleFileNameW(module,path,MAX_PATH);
        if(!length||length>=MAX_PATH)return TRUE;
        std::wstring folder(path,length);
        folder.resize(folder.find_last_of(L"\\/")+1);
        CarbonLighting::iniPath=folder+L"NFSCDynamicLighting.ini";
        const bool w2c=GetPrivateProfileIntW(L"EnvironmentShadows",L"MapProfile",0,CarbonLighting::iniPath.c_str())==1;
        CarbonLighting::w2cProfile=w2c;
        EnvironmentShadows::matrixVehicleFallback=w2c;
        NativeRearLighting::runtimeAllowed=!w2c;
        CarbonLighting::w2cInstallNative=GetPrivateProfileIntW(L"W2C",L"NativeHooks",1,CarbonLighting::iniPath.c_str())!=0;
        CarbonLighting::w2cPassthrough=w2c&&GetPrivateProfileIntW(L"W2C",L"DiagnosticPassthrough",0,CarbonLighting::iniPath.c_str())!=0;
        EnvironmentShadows::trackPath=folder+(w2c?L"W2CWorldShadowMesh.bin":L"WorldShadowMesh.bin");
        CarbonLighting::statusPath=folder+L"NFSCDynamicLighting.status.txt";
        CarbonLighting::diagnostic=GetPrivateProfileIntW(L"Timecycle",L"DiagnosticStatus",0,CarbonLighting::iniPath.c_str())!=0;
        if(!CarbonLighting::w2cPassthrough)CarbonLighting::installed=Install();
        if(CarbonLighting::installed){NativeWorldClock::Install();NativeGameFlow::Install();
            if(!w2c){NativeFlares::Install();NativeSunShadows::Install();NativeStreetLighting::Install();NativeProjectedHeadlights::Install();
                InstallGraphicsTimeOption();
            }
        }
        CarbonLighting::WriteStatus();
    }
    return TRUE;
}
