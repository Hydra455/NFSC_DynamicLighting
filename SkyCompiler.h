#pragma once
#include <windows.h>
#include <d3d9.h>
#include <string>
#include <sstream>
#include <vector>
#include <algorithm>
#include <cctype>
#include "SkyShader.h"

namespace SkyCompiler {
struct Buffer : IUnknown {
    virtual void* STDMETHODCALLTYPE GetBufferPointer()=0;
    virtual DWORD STDMETHODCALLTYPE GetBufferSize()=0;
};
using DisassembleFn=HRESULT (WINAPI*)(const DWORD*,BOOL,const char*,Buffer**);
using AssembleFn=HRESULT (WINAPI*)(const char*,UINT,const void*,void*,DWORD,Buffer**,Buffer**);
using CompileFn=HRESULT (WINAPI*)(const char*,UINT,const void*,void*,const char*,const char*,DWORD,Buffer**,Buffer**,void**);
inline std::string Text(Buffer* b){
    if(!b||!b->GetBufferPointer())return {};
    const auto* p=static_cast<const char*>(b->GetBufferPointer());
    size_t n=b->GetBufferSize();while(n&&p[n-1]==0)--n;
    return std::string(p,n);
}
inline std::string Assembly(const std::string& native){
    std::istringstream input(native);
    std::string line,body;unsigned rgb=0,alpha=0;bool profile=false;
    while(std::getline(input,line)){
        std::string lower=line;
        std::transform(lower.begin(),lower.end(),lower.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
        if(!profile){if(lower.find("ps_3_0")==std::string::npos)continue;profile=true;body+="ps_3_0\n";continue;}
        const auto first=lower.find_first_not_of(" \t\r");
        if(first==std::string::npos||lower.compare(first,2,"//")==0)continue;
        const auto target=lower.find("oc0");
        if(target!=std::string::npos){
            if(lower.compare(first,3,"mul")==0){line.replace(target,3,"r4");++rgb;}
            else if(lower.compare(first,3,"mov")==0){++alpha;continue;}
            else return {};
        }
        body+=line+"\n";
    }
    if(!profile||rgb!=1||alpha!=1)return {};
    body+=R"ASM(
add r5.xyz, v2, -c2
dp3 r5.w, r5, r5
rsq r5.w, r5.w
mul r5.xyz, r5, r5.w
mov_sat r6.x, r5.z
mov r8, c14
lrp r6.xyz, r6.x, c15, r8
dp3 r7.x, r5, c16
add r7.y, r7.x, -c16.w
mul_sat r7.y, r7.y, c17.x
mul r7.y, r7.y, c17.y
add r7.x, r7.x, -c17.z
mul_sat r7.x, r7.x, c17.w
mul r7.x, r7.x, r7.x
mad r7.x, r7.x, c18.w, r7.y
mad r6.xyz, r7.x, c18, r6
dp3 r7.z, r4, c19
mad r6.xyz, r7.z, c19.w, r6
mov_sat r10.z, r5.z
add r10.z, r10.z, c22.y
rcp r10.z, r10.z
mul r10.xy, r5, r10.z
mul r10.xy, r10, c22.x
texld r10, r10, s1
dp3 r10.x, r10, c19
add r10.x, r10.x, -c22.z
mul_sat r10.x, r10.x, c22.w
mul r10.x, r10.x, c23.x
lrp r6.xyz, r10.x, c4.w, r6
lrp_sat r8.xyz, c14.w, r6, r4
mov r8.w, c4.w
mov oC0, r8
)ASM";
    return body;
}
inline HRESULT AssembleNative(IDirect3DDevice9* d,const DWORD* code,IDirect3DPixelShader9** shader,std::string& diagnostic){
    HMODULE module=GetModuleHandleW(L"d3dx9_30.dll");
    if(!module)return E_NOINTERFACE;
    const auto disassemble=reinterpret_cast<DisassembleFn>(GetProcAddress(module,"D3DXDisassembleShader"));
    const auto assemble=reinterpret_cast<AssembleFn>(GetProcAddress(module,"D3DXAssembleShader"));
    if(!disassemble||!assemble)return E_NOINTERFACE;
    Buffer* listing=nullptr;
    HRESULT hr=disassemble(code,FALSE,nullptr,&listing);
    if(FAILED(hr)||!listing){if(listing)listing->Release();return hr;}
    const auto source=Assembly(Text(listing));listing->Release();
    if(source.empty()){diagnostic="Native disassembly output did not match expected tail";return E_FAIL;}
    Buffer* bytecode=nullptr,*errors=nullptr;
    hr=assemble(source.c_str(),static_cast<UINT>(source.size()),nullptr,nullptr,0,&bytecode,&errors);
    if(errors){diagnostic=Text(errors);errors->Release();}
    if(SUCCEEDED(hr)&&bytecode)hr=d->CreatePixelShader(static_cast<const DWORD*>(bytecode->GetBufferPointer()),shader);
    if(bytecode)bytecode->Release();
    return hr;
}
inline HRESULT CompileDay(IDirect3DDevice9* d,IDirect3DPixelShader9** shader,std::string& diagnostic){
    HMODULE module=GetModuleHandleW(L"d3dx9_30.dll");
    if(!module)return E_NOINTERFACE;
    const auto compile=reinterpret_cast<CompileFn>(GetProcAddress(module,"D3DXCompileShader"));
    if(!compile)return E_NOINTERFACE;
    static constexpr char source[]=R"HLSL(
float4 Eye : register(c2);
float4 Horizon : register(c14);
float4 Zenith : register(c15);
float4 SunDirection : register(c16);
float4 SunParameters : register(c17);
float4 SunColour : register(c18);
float4 Detail : register(c19);
float4 CloudParameters : register(c22);
float4 CloudStrength : register(c23);
sampler2D Clouds : register(s1);
float4 main(float3 position : TEXCOORD1, float2 uv : TEXCOORD0) : COLOR0 {
    float3 dir=normalize(position-Eye.xyz);
    float3 sky=lerp(Horizon.rgb,Zenith.rgb,saturate(dir.z));
    float s=dot(dir,SunDirection.xyz);
    float disc=saturate((s-SunDirection.w)*SunParameters.x)*SunParameters.y;
    float halo=saturate((s-SunParameters.z)*SunParameters.w);
    float cloud=dot(tex2D(Clouds,uv).rgb,Detail.rgb);
    sky+=SunColour.rgb*(disc+halo*halo*SunColour.w)+cloud*Detail.w*.35;
    float2 cloudUV=dir.xy*CloudParameters.x/(saturate(dir.z)+CloudParameters.y);
    float density=dot(tex2D(Clouds,cloudUV).rgb,Detail.rgb);
    sky=lerp(sky,1.0,saturate((density-CloudParameters.z)*CloudParameters.w)*CloudStrength.x);
    return float4(saturate(sky),Horizon.w);
}
)HLSL";
    Buffer* bytecode=nullptr,*errors=nullptr;
    HRESULT hr=compile(source,sizeof(source)-1,nullptr,nullptr,"main","ps_3_0",0,&bytecode,&errors,nullptr);
    if(errors){diagnostic=Text(errors);errors->Release();}
    if(SUCCEEDED(hr)&&bytecode)hr=d->CreatePixelShader(static_cast<const DWORD*>(bytecode->GetBufferPointer()),shader);
    if(bytecode)bytecode->Release();
    return hr;
}
}
