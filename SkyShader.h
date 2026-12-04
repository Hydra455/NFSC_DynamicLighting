#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <vector>
#include "ShaderIdentity.h"

namespace SkyShader {
// The Carbon sky PS3 shader uses v2 for world position and c2 for eye position.
// Only extend the verified instruction sequence; no global executable signature is used.
inline constexpr uint64_t NativeHash=0xa128f871f6e50c87ull;
inline constexpr uint64_t LowVertexHash=0xe27343e7bc060cabull;
inline constexpr uint64_t LowPixelHash=0x2c39b6817d93125cull;
inline constexpr unsigned FirstConstant=14, ConstantCount=10, LowConstantCount=6;
inline constexpr float Pi=3.14159265358979323846f;
inline std::array<float,3> Direction(float azimuth,float elevation){
    const float a=azimuth*Pi/180.f,e=elevation*Pi/180.f;
    return {std::cos(a)*std::cos(e),std::sin(a)*std::cos(e),std::sin(e)};
}
inline float SolarThreshold(float degrees){return std::cos(degrees*Pi/180.f);}
template<class Word> void AppendDay(std::vector<Word>& out,bool alphaFromNativeTexture=false,bool clouds=true){
    auto dest=[](unsigned r,unsigned mask,bool sat=false){return 0x80000000u|r|(mask<<16)|(sat?0x00100000u:0u);};
    auto temp=[](unsigned r,unsigned sw=0xe4){return 0x80000000u|r|(sw<<16);};
    auto constant=[](unsigned r,unsigned sw=0xe4,bool neg=false){return 0xa0000000u|r|(sw<<16)|(neg?0x01000000u:0u);};
    auto emit=[&](unsigned op,std::initializer_list<uint32_t> args){
        out.push_back(static_cast<Word>((args.size()<<24)|op));
        for(auto a:args)out.push_back(static_cast<Word>(a));
    };
    // Direction from native sky vertex, and horizon-to-zenith gradient.
    emit(2,{dest(5,7),0x90e40002u,constant(2,0xe4,true)});
    emit(8,{dest(5,8),temp(5),temp(5)});
    emit(7,{dest(5,8),temp(5,0xff)});
    emit(5,{dest(5,7),temp(5),temp(5,0xff)});
    emit(1,{dest(6,1,true),temp(5,0xaa)});
    emit(1,{dest(8,15),constant(14)});
    emit(18,{dest(6,7),temp(6,0),constant(15),temp(8)});
    // Sun disc and soft halo, evaluated in the same world direction as the sky.
    emit(8,{dest(7,1),temp(5),constant(16)});
    emit(2,{dest(7,2),temp(7,0),constant(16,0xff,true)});
    emit(5,{dest(7,2,true),temp(7,0x55),constant(17,0)});
    emit(5,{dest(7,2),temp(7,0x55),constant(17,0x55)});
    emit(2,{dest(7,1),temp(7,0),constant(17,0xaa,true)});
    emit(5,{dest(7,1,true),temp(7,0),constant(17,0xff)});
    emit(5,{dest(7,1),temp(7,0),temp(7,0)});
    emit(4,{dest(7,1),temp(7,0),constant(18,0xff),temp(7,0x55)});
    emit(4,{dest(6,7),temp(7,0),constant(18),temp(6)});
    // Retain a small amount of the original sky's luminance variation.
    emit(8,{dest(7,4),temp(4),constant(19)});
    emit(4,{dest(6,7),temp(7,0xaa),constant(19,0xff),temp(6)});
    if(!alphaFromNativeTexture&&clouds){
        emit(1,{dest(10,4,true),temp(5,0xaa)});
        emit(2,{dest(10,4),temp(10,0xaa),constant(22,0x55)});
        emit(6,{dest(10,4),temp(10,0xaa)});
        emit(5,{dest(10,3),temp(5),temp(10,0xaa)});
        emit(5,{dest(10,3),temp(10),constant(22,0)});
        emit(66,{dest(10,15),temp(10),0xa0e40801u});
        emit(8,{dest(10,1),temp(10),constant(19)});
        emit(2,{dest(10,1),temp(10,0),constant(22,0xaa,true)});
        emit(5,{dest(10,1,true),temp(10,0),constant(22,0xff)});
        emit(5,{dest(10,1),temp(10,0),constant(23,0)});
        emit(18,{dest(6,7),temp(10,0),constant(4,0xff),temp(6)});
    }
    // The blend is performed inside the sky pass, retaining native geometry,
    // depth and alpha. At night the replacement is never bound.
    emit(18,{dest(8,7,true),constant(14,0xff),temp(6),temp(4)});
    emit(1,{dest(8,8),alphaFromNativeTexture?temp(4,0xff):constant(4,0xff)});
    emit(1,{0x800f0800u,temp(8)});
    out.push_back(static_cast<Word>(0x0000ffff));
}
template<class Word> bool Extend(const Word* code,size_t count,std::vector<Word>& out,bool clouds=true){
    out.clear();
    constexpr uint32_t tail[]{0x03000005,0x80270800,0x80e40000,0x80ff0000,
                              0x02000001,0x80280800,0xa0ff0004,0x0000ffff};
    if(!code||count<8||code[0]!=0xffff0300||ShaderIdentity::InstructionHash(code,count)!=NativeHash||
       !std::equal(tail,tail+8,code+count-8))return false;
    size_t body=1;
    while(body<count&&(code[body]&0xffffu)==0xfffeu)body+=1+((code[body]>>16)&0x7fffu);
    if(body>=count-8)return false;
    out.push_back(code[0]);
    out.insert(out.end(),code+body,code+count-8);
    // Keep the original RGB multiply, but do not write to the output until
    // the final instruction. Do not retain obsolete constant-table metadata.
    out.insert(out.end(),{static_cast<Word>(0x03000005),static_cast<Word>(0x80270004),
                         static_cast<Word>(0x80e40000),static_cast<Word>(0x80ff0000)});
    AppendDay(out,false,clouds);
    return true;
}
// Low-detail sky has a separate vertex program and a generic texture-multiply pixel
// program. Match both before switching to this pair.
template<class Word> std::vector<Word> LowVertex(){
    return {
        0xfffe0300,
        0x05000051,0xa00f0005,0,0x3f800000,0x3f000000,0,
        0x0200001f,0x80000000,0x900f0000,
        0x0200001f,0x8000000a,0x900f0001,
        0x0200001f,0x80000005,0x900f0002,
        0x0200001f,0x80000000,0xe00f0000,
        0x0200001f,0x80000005,0xe00f0001,
        0x0200001f,0x80010005,0xe00f0002,
        0x0200001f,0x8000000a,0xe00f0003,
        0x0200001f,0x80020005,0xe0010004,
        0x03000009,0xe0010000,0x90e40000,0xa0e40000,
        0x03000009,0xe0020000,0x90e40000,0xa0e40001,
        0x03000009,0xe0040000,0x90e40000,0xa0e40002,
        0x03000009,0xe0080000,0x90e40000,0xa0e40003,
        0x02000001,0xe00f0001,0x90e40002,
        0x02000001,0xe00f0002,0x90e40000,
        0x04000004,0xe00f0003,0x90240001,0xa0150005,0xa0800005,
        0x03000002,0x80080000,0x90aa0000,0xa1550004,
        0x03000005,0x80180000,0x80ff0000,0xa0000004,
        0x02000001,0xe0010004,0x80ff0000,
        0x0000ffff
    };
}
template<class Word> std::vector<Word> LowPixel(){
    std::vector<Word> out{
        0xffff0300,
        0x0200001f,0x80000005,0x900f0001,
        0x0200001f,0x80010005,0x900f0002,
        0x0200001f,0x8000000a,0x900f0003,
        0x0200001f,0x80020005,0x90010004,
        0x0200001f,0x90000000,0xa00f0800,
        0x03000042,0x800f0004,0x90e40001,0xa0e40800,
        0x03000005,0x800f0004,0x80e40004,0x90e40003,
        0x03000002,0x80110000,0x90000004,0xa0ff0014,
        0x04000012,0x80070004,0x80000000,0x80e40004,0xa0e40014
    };
    AppendDay(out,true);return out;
}
inline bool EyeFromMatrix(const float* matrix,float (&eye)[4]){
    double a[4][8]{};
    for(unsigned i=0;i<4;++i)for(unsigned j=0;j<4;++j){
        if(!std::isfinite(matrix[i*4+j]))return false;
        a[i][j]=matrix[i*4+j];a[i][j+4]=i==j?1.:0.;
    }
    for(unsigned i=0;i<4;++i){
        unsigned pivot=i;
        for(unsigned j=i+1;j<4;++j)if(std::abs(a[j][i])>std::abs(a[pivot][i]))pivot=j;
        if(std::abs(a[pivot][i])<1e-10)return false;
        for(unsigned j=0;j<8;++j)std::swap(a[i][j],a[pivot][j]);
        const double divisor=a[i][i];for(double& v:a[i])v/=divisor;
        for(unsigned j=0;j<4;++j)if(j!=i){const double f=a[j][i];for(unsigned k=0;k<8;++k)a[j][k]-=f*a[i][k];}
    }
    if(std::abs(a[3][6])<1e-10)return false;
    for(unsigned j=0;j<3;++j){eye[j]=static_cast<float>(a[j][6]/a[3][6]);if(!std::isfinite(eye[j]))return false;}
    eye[3]=0.f;return true;
}
}
