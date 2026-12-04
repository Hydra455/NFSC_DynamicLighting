#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <vector>
#include "ShaderIdentity.h"

namespace SolarLighting {
enum class Shape {None,World,WorldNormal,WorldReflect,Vehicle};
inline Shape Identify(uint64_t hash){
    switch(hash){
    case 0x5d5ade8d78123512ull:return Shape::World;
    case 0x3fb16f46396a8d0aull:return Shape::WorldNormal;
    case 0xd03ad2bb92258209ull:return Shape::WorldReflect;
    case 0xff7c152fc9885287ull:
    case 0x932ffa44fe333b29ull:
    case 0x514ebdc7b2ac90f3ull:return Shape::Vehicle;
    default:return Shape::None;
    }
}
inline constexpr unsigned Constant=64;
inline constexpr uint64_t SkyVertex=0x54852d2a8af37761ull;
using Matrix=std::array<double,16>;
inline bool Invert(const float* source,Matrix& inverse){
    double a[4][8]{};
    for(unsigned i=0;i<4;++i)for(unsigned j=0;j<4;++j){
        if(!std::isfinite(source[i*4+j]))return false;
        a[i][j]=source[i*4+j];a[i][j+4]=i==j?1.:0.;
    }
    for(unsigned i=0;i<4;++i){
        unsigned pivot=i;
        for(unsigned j=i+1;j<4;++j)if(std::abs(a[j][i])>std::abs(a[pivot][i]))pivot=j;
        if(std::abs(a[pivot][i])<1e-10)return false;
        for(unsigned j=0;j<8;++j)std::swap(a[i][j],a[pivot][j]);
        const double divisor=a[i][i];for(double& v:a[i])v/=divisor;
        for(unsigned j=0;j<4;++j)if(j!=i){const double f=a[j][i];for(unsigned k=0;k<8;++k)a[j][k]-=f*a[i][k];}
    }
    for(unsigned i=0;i<4;++i)for(unsigned j=0;j<4;++j)inverse[i*4+j]=a[i][j+4];
    return true;
}
inline bool LocalSun(const Matrix& inverseVP,const float* carWVP,const float* direction,float* local){
    double world[16]{};
    for(unsigned i=0;i<4;++i)for(unsigned j=0;j<4;++j)
        for(unsigned k=0;k<4;++k)world[i*4+j]+=inverseVP[i*4+k]*carWVP[k*4+j];
    for(double x:world)if(!std::isfinite(x))return false;
    if(std::abs(world[12])>.02||std::abs(world[13])>.02||std::abs(world[14])>.02||std::abs(world[15]-1.)>.02)return false;
    // Refuse a different camera/projection or a non-rigid transform.
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j){
        double d=0.;for(unsigned k=0;k<3;++k)d+=world[k*4+i]*world[k*4+j];
        if(std::abs(d-(i==j?1.:0.))>.04)return false;
    }
    for(unsigned i=0;i<3;++i)local[i]=static_cast<float>(world[i]*direction[0]+world[4+i]*direction[1]+world[8+i]*direction[2]);
    return true;
}
inline bool InverseFromWorld(const float* wvp,const float* world,Matrix& inverseVP){
    if(std::abs(world[12])>.02f||std::abs(world[13])>.02f||std::abs(world[14])>.02f||std::abs(world[15]-1.f)>.02f)return false;
    Matrix inv{};
    if(!Invert(wvp,inv))return false;
    for(unsigned i=0;i<4;++i)for(unsigned j=0;j<4;++j){
        double v=0.;
        for(unsigned k=0;k<4;++k)v+=world[i*4+k]*inv[k*4+j];
        if(!std::isfinite(v))return false;
        inverseVP[i*4+j]=v;
    }
    return true;
}
inline float Factor(float dot,float gain,float shaded,float weight){
    return 1.f+weight*(shaded-1.f+gain*std::clamp(dot,0.f,1.f));
}
template<class Word> bool Extend(const Word* code,size_t count,std::vector<Word>& out){
    out.clear();
    if(!code||count<4||code[0]!=0xfffe0300||code[count-1]!=0xffff)return false;
    const auto shape=Identify(ShaderIdentity::InstructionHash(code,count));
    if(shape==Shape::None)return false;
    out.push_back(code[0]);
    size_t i=1;unsigned rgb=0,alpha=0;
    while(i<count-1){
        const auto token=code[i];
        if((token&0xffff)==0xfffe){const size_t n=(token>>16)&0x7fff;if(n>count-i-1)return false;i+=n+1;continue;}
        const size_t n=(token>>24)&15;
        if(!n||i+n>=count-1)return false;
        const auto start=out.size();
        out.insert(out.end(),code+i,code+i+n+1);
        if((token&0xffff)!=31&&(code[i+1]&0xffffu)==1&&(code[i+1]&0xf0000000u)==0xe0000000u){
            const auto mask=(code[i+1]>>16)&15;
            if(mask&7)++rgb;
            if(mask&8)++alpha;
            out[start+1]=(code[i+1]&0x00ff0000u)|0x80000008u;
        }
        i+=n+1;
    }
    if(rgb!=1||alpha!=1)return false;
    auto emit=[&](unsigned op,std::initializer_list<uint32_t> args){
        out.push_back(static_cast<Word>((args.size()<<24)|op));
        for(auto a:args)out.push_back(static_cast<Word>(a));
    };
    const unsigned normal=shape==Shape::World?3:1;
    if(shape==Shape::World||shape==Shape::WorldNormal){
        for(unsigned j=0;j<3;++j)emit(8,{0x80000009u|(1u<<(16+j)),0x90e40000u|normal,0xa0e40004u+j});
    }else emit(1,{0x80070009u,0x90e40000u|normal});
    emit(8,{0x80080009,0x80e40009,0x80e40009});
    emit(7,{0x80080009,0x80ff0009});
    emit(5,{0x80070009,0x80e40009,0x80ff0009});
    emit(8,{0x80110009,0x80e40009,0xa0e40040});
    // c65.x = gain, c65.y = shaded factor; same scalar for RGB.
    emit(4,{0x80010009,0x80000009,0xa0000041,0xa0550041});
    emit(5,{0x80070008,0x80e40008,0x80000009});
    emit(1,{0xe00f0001,0x80e40008});
    out.push_back(static_cast<Word>(0xffff));
    return true;
}
}
