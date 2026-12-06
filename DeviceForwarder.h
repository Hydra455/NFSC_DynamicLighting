#pragma once
#include <atomic>
#include <type_traits>
#include <d3d9.h>

class DeviceForwarder final : public IDirect3DDevice9 {
    IDirect3DDevice9* real;
    std::atomic<ULONG> refs{1};
    DaylightRenderer daylight;
public:
    explicit DeviceForwarder(IDirect3DDevice9* device) : real(device) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override {
        if (!out) return E_POINTER;
        if (IsEqualIID(id,IID_IUnknown) || IsEqualIID(id,IID_IDirect3DDevice9)) { *out=static_cast<IDirect3DDevice9*>(this); AddRef(); return S_OK; }
        return real->QueryInterface(id,out);
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG n=--refs;
        if (!n) { real->Release(); delete this; }
        return n;
    }
#define FWD(ret,name,args,call) ret STDMETHODCALLTYPE name args override { return real->name call; }
#define HR(name,args,call) FWD(HRESULT,name,args,call)
    HR(TestCooperativeLevel,(),())
    FWD(UINT,GetAvailableTextureMem,(),())
    HR(EvictManagedResources,(),())
    HR(GetDirect3D,(IDirect3D9** a),(a))
    HR(GetDeviceCaps,(D3DCAPS9* a),(a))
    HR(GetDisplayMode,(UINT a,D3DDISPLAYMODE* b),(a,b))
    HR(GetCreationParameters,(D3DDEVICE_CREATION_PARAMETERS* a),(a))
    HR(SetCursorProperties,(UINT a,UINT b,IDirect3DSurface9* c),(a,b,c))
    FWD(void,SetCursorPosition,(int a,int b,DWORD c),(a,b,c))
    FWD(BOOL,ShowCursor,(BOOL a),(a))
    HR(CreateAdditionalSwapChain,(D3DPRESENT_PARAMETERS* a,IDirect3DSwapChain9** b),(a,b))
    HR(GetSwapChain,(UINT a,IDirect3DSwapChain9** b),(a,b))
    FWD(UINT,GetNumberOfSwapChains,(),())
    HRESULT STDMETHODCALLTYPE Reset(D3DPRESENT_PARAMETERS* a) override { daylight.ResetSky(); return real->Reset(a); }
    HRESULT STDMETHODCALLTYPE Present(const RECT* a,const RECT* b,HWND c,const RGNDATA* d) override { daylight.Tick(); daylight.OnPresent(); return real->Present(a,b,c,d); }
    HR(GetBackBuffer,(UINT a,UINT b,D3DBACKBUFFER_TYPE c,IDirect3DSurface9** d),(a,b,c,d))
    HR(GetRasterStatus,(UINT a,D3DRASTER_STATUS* b),(a,b))
    HR(SetDialogBoxMode,(BOOL a),(a))
    FWD(void,SetGammaRamp,(UINT a,DWORD b,const D3DGAMMARAMP* c),(a,b,c))
    FWD(void,GetGammaRamp,(UINT a,D3DGAMMARAMP* b),(a,b))
    HR(CreateTexture,(UINT a,UINT b,UINT c,DWORD d,D3DFORMAT e,D3DPOOL f,IDirect3DTexture9** g,HANDLE* h),(a,b,c,d,e,f,g,h))
    HR(CreateVolumeTexture,(UINT a,UINT b,UINT c,UINT d,DWORD e,D3DFORMAT f,D3DPOOL g,IDirect3DVolumeTexture9** h,HANDLE* i),(a,b,c,d,e,f,g,h,i))
    HR(CreateCubeTexture,(UINT a,UINT b,DWORD c,D3DFORMAT d,D3DPOOL e,IDirect3DCubeTexture9** f,HANDLE* g),(a,b,c,d,e,f,g))
    HR(CreateVertexBuffer,(UINT a,DWORD b,DWORD c,D3DPOOL d,IDirect3DVertexBuffer9** e,HANDLE* f),(a,b,c,d,e,f))
    HR(CreateIndexBuffer,(UINT a,DWORD b,D3DFORMAT c,D3DPOOL d,IDirect3DIndexBuffer9** e,HANDLE* f),(a,b,c,d,e,f))
    HR(CreateRenderTarget,(UINT a,UINT b,D3DFORMAT c,D3DMULTISAMPLE_TYPE d,DWORD e,BOOL f,IDirect3DSurface9** g,HANDLE* h),(a,b,c,d,e,f,g,h))
    HR(CreateDepthStencilSurface,(UINT a,UINT b,D3DFORMAT c,D3DMULTISAMPLE_TYPE d,DWORD e,BOOL f,IDirect3DSurface9** g,HANDLE* h),(a,b,c,d,e,f,g,h))
    HR(UpdateSurface,(IDirect3DSurface9* a,const RECT* b,IDirect3DSurface9* c,const POINT* d),(a,b,c,d))
    HR(UpdateTexture,(IDirect3DBaseTexture9* a,IDirect3DBaseTexture9* b),(a,b))
    HR(GetRenderTargetData,(IDirect3DSurface9* a,IDirect3DSurface9* b),(a,b))
    HR(GetFrontBufferData,(UINT a,IDirect3DSurface9* b),(a,b))
    HR(StretchRect,(IDirect3DSurface9* a,const RECT* b,IDirect3DSurface9* c,const RECT* d,D3DTEXTUREFILTERTYPE e),(a,b,c,d,e))
    HR(ColorFill,(IDirect3DSurface9* a,const RECT* b,D3DCOLOR c),(a,b,c))
    HR(CreateOffscreenPlainSurface,(UINT a,UINT b,D3DFORMAT c,D3DPOOL d,IDirect3DSurface9** e,HANDLE* f),(a,b,c,d,e,f))
    HRESULT STDMETHODCALLTYPE SetRenderTarget(DWORD a,IDirect3DSurface9* b) override { HRESULT hr=real->SetRenderTarget(a,b);if(SUCCEEDED(hr)&&a==0)daylight.OnTarget(b);return hr; }
    HR(GetRenderTarget,(DWORD a,IDirect3DSurface9** b),(a,b))
    HR(SetDepthStencilSurface,(IDirect3DSurface9* a),(a))
    HR(GetDepthStencilSurface,(IDirect3DSurface9** a),(a))
    HRESULT STDMETHODCALLTYPE BeginScene() override { daylight.Tick(); return real->BeginScene(); }
    HR(EndScene,(),())
    HR(Clear,(DWORD a,const D3DRECT* b,DWORD c,D3DCOLOR d,float e,DWORD f),(a,b,c,d,e,f))
    HR(SetTransform,(D3DTRANSFORMSTATETYPE a,const D3DMATRIX* b),(a,b))
    HR(GetTransform,(D3DTRANSFORMSTATETYPE a,D3DMATRIX* b),(a,b))
    HR(MultiplyTransform,(D3DTRANSFORMSTATETYPE a,const D3DMATRIX* b),(a,b))
    HR(SetViewport,(const D3DVIEWPORT9* a),(a))
    HR(GetViewport,(D3DVIEWPORT9* a),(a))
    HR(SetMaterial,(const D3DMATERIAL9* a),(a))
    HR(GetMaterial,(D3DMATERIAL9* a),(a))
    HR(SetLight,(DWORD a,const D3DLIGHT9* b),(a,b))
    HR(GetLight,(DWORD a,D3DLIGHT9* b),(a,b))
    HR(LightEnable,(DWORD a,BOOL b),(a,b))
    HR(GetLightEnable,(DWORD a,BOOL* b),(a,b))
    HR(SetClipPlane,(DWORD a,const float* b),(a,b))
    HR(GetClipPlane,(DWORD a,float* b),(a,b))
    HR(SetRenderState,(D3DRENDERSTATETYPE a,DWORD b),(a,b))
    HR(GetRenderState,(D3DRENDERSTATETYPE a,DWORD* b),(a,b))
    HR(CreateStateBlock,(D3DSTATEBLOCKTYPE a,IDirect3DStateBlock9** b),(a,b))
    HR(BeginStateBlock,(),())
    HR(EndStateBlock,(IDirect3DStateBlock9** a),(a))
    HR(SetClipStatus,(const D3DCLIPSTATUS9* a),(a))
    HR(GetClipStatus,(D3DCLIPSTATUS9* a),(a))
    HR(GetTexture,(DWORD a,IDirect3DBaseTexture9** b),(a,b))
    HRESULT STDMETHODCALLTYPE SetTexture(DWORD a,IDirect3DBaseTexture9* b) override {auto hr=real->SetTexture(a,b);if(SUCCEEDED(hr))daylight.OnTexture(a,b);return hr;}
    HR(GetTextureStageState,(DWORD a,D3DTEXTURESTAGESTATETYPE b,DWORD* c),(a,b,c))
    HR(SetTextureStageState,(DWORD a,D3DTEXTURESTAGESTATETYPE b,DWORD c),(a,b,c))
    HR(GetSamplerState,(DWORD a,D3DSAMPLERSTATETYPE b,DWORD* c),(a,b,c))
    HR(SetSamplerState,(DWORD a,D3DSAMPLERSTATETYPE b,DWORD c),(a,b,c))
    HR(ValidateDevice,(DWORD* a),(a))
    HR(SetPaletteEntries,(UINT a,const PALETTEENTRY* b),(a,b))
    HR(GetPaletteEntries,(UINT a,PALETTEENTRY* b),(a,b))
    HR(SetCurrentTexturePalette,(UINT a),(a))
    HR(GetCurrentTexturePalette,(UINT* a),(a))
    HR(SetScissorRect,(const RECT* a),(a))
    HR(GetScissorRect,(RECT* a),(a))
    HR(SetSoftwareVertexProcessing,(BOOL a),(a))
    FWD(BOOL,GetSoftwareVertexProcessing,(),())
    HR(SetNPatchMode,(float a),(a))
    FWD(float,GetNPatchMode,(),())
    HRESULT STDMETHODCALLTYPE DrawPrimitive(D3DPRIMITIVETYPE a,UINT b,UINT c) override { return daylight.DrawWorldPrimitive(real,a,c,[&]{return real->DrawPrimitive(a,b,c);}); }
    HRESULT STDMETHODCALLTYPE DrawIndexedPrimitive(D3DPRIMITIVETYPE a,INT b,UINT c,UINT d,UINT e,UINT f) override { return daylight.DrawIndexed(real,a,b,c,d,e,f); }
    HRESULT STDMETHODCALLTYPE DrawPrimitiveUP(D3DPRIMITIVETYPE a,UINT b,const void* c,UINT d) override { return daylight.Draw(real,[&]{return real->DrawPrimitiveUP(a,b,c,d);}); }
    HRESULT STDMETHODCALLTYPE DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE a,UINT b,UINT c,UINT d,const void* e,D3DFORMAT f,const void* g,UINT h) override { return daylight.Draw(real,[&]{return real->DrawIndexedPrimitiveUP(a,b,c,d,e,f,g,h);}); }
    HR(ProcessVertices,(UINT a,UINT b,UINT c,IDirect3DVertexBuffer9* d,IDirect3DVertexDeclaration9* e,DWORD f),(a,b,c,d,e,f))
    HR(CreateVertexDeclaration,(const D3DVERTEXELEMENT9* a,IDirect3DVertexDeclaration9** b),(a,b))
    HR(SetVertexDeclaration,(IDirect3DVertexDeclaration9* a),(a))
    HR(GetVertexDeclaration,(IDirect3DVertexDeclaration9** a),(a))
    HR(SetFVF,(DWORD a),(a))
    HR(GetFVF,(DWORD* a),(a))
    HR(CreateVertexShader,(const DWORD* a,IDirect3DVertexShader9** b),(a,b))
    HR(SetVertexShader,(IDirect3DVertexShader9* a),(a))
    HR(GetVertexShader,(IDirect3DVertexShader9** a),(a))
    HR(SetVertexShaderConstantF,(UINT a,const float* b,UINT c),(a,b,c))
    HR(GetVertexShaderConstantF,(UINT a,float* b,UINT c),(a,b,c))
    HR(SetVertexShaderConstantI,(UINT a,const int* b,UINT c),(a,b,c))
    HR(GetVertexShaderConstantI,(UINT a,int* b,UINT c),(a,b,c))
    HR(SetVertexShaderConstantB,(UINT a,const BOOL* b,UINT c),(a,b,c))
    HR(GetVertexShaderConstantB,(UINT a,BOOL* b,UINT c),(a,b,c))
    HR(SetStreamSource,(UINT a,IDirect3DVertexBuffer9* b,UINT c,UINT d),(a,b,c,d))
    HR(GetStreamSource,(UINT a,IDirect3DVertexBuffer9** b,UINT* c,UINT* d),(a,b,c,d))
    HR(SetStreamSourceFreq,(UINT a,UINT b),(a,b))
    HR(GetStreamSourceFreq,(UINT a,UINT* b),(a,b))
    HR(SetIndices,(IDirect3DIndexBuffer9* a),(a))
    HR(GetIndices,(IDirect3DIndexBuffer9** a),(a))
    HR(CreatePixelShader,(const DWORD* a,IDirect3DPixelShader9** b),(a,b))
    HR(SetPixelShader,(IDirect3DPixelShader9* a),(a))
    HR(GetPixelShader,(IDirect3DPixelShader9** a),(a))
    HR(SetPixelShaderConstantF,(UINT a,const float* b,UINT c),(a,b,c))
    HR(GetPixelShaderConstantF,(UINT a,float* b,UINT c),(a,b,c))
    HR(SetPixelShaderConstantI,(UINT a,const int* b,UINT c),(a,b,c))
    HR(GetPixelShaderConstantI,(UINT a,int* b,UINT c),(a,b,c))
    HR(SetPixelShaderConstantB,(UINT a,const BOOL* b,UINT c),(a,b,c))
    HR(GetPixelShaderConstantB,(UINT a,BOOL* b,UINT c),(a,b,c))
    HR(DrawRectPatch,(UINT a,const float* b,const D3DRECTPATCH_INFO* c),(a,b,c))
    HR(DrawTriPatch,(UINT a,const float* b,const D3DTRIPATCH_INFO* c),(a,b,c))
    HR(DeletePatch,(UINT a),(a))
    HR(CreateQuery,(D3DQUERYTYPE a,IDirect3DQuery9** b),(a,b))
#undef HR
#undef FWD
};
static_assert(!std::is_abstract_v<DeviceForwarder>, "Incomplete Direct3D device interface");
