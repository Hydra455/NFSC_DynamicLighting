#pragma once
#include "SolarLighting.h"

namespace EnvironmentShadowShader {
inline constexpr unsigned Constant=80;
inline SolarLighting::Shape Identify(uint64_t id){
    if(id==0x6d529a835424378ull)return SolarLighting::Shape::World;
    return SolarLighting::Identify(id);
}
template<class Word> bool ExtendKnown(const Word* code,size_t count,SolarLighting::Shape shape,bool caster,std::vector<Word>& out){
    out.clear();
    if(!code||count<4||code[0]!=0xfffe0300||code[count-1]!=0xffff)return false;
    if(shape!=SolarLighting::Shape::World&&shape!=SolarLighting::Shape::WorldNormal&&shape!=SolarLighting::Shape::WorldReflect&&shape!=SolarLighting::Shape::Vehicle)return false;
    if(caster&&shape==SolarLighting::Shape::Vehicle)return false;
    size_t i=1;
    while(i<count&&(code[i]&0xffffu)==0xfffeu)i+=1+((code[i]>>16)&0x7fffu);
    if(i>=count-1)return false;
    out.push_back(code[0]);
    bool declared=false;
    const unsigned output=shape==SolarLighting::Shape::Vehicle?11:9;
    for(;i<count-1;){
        const unsigned n=(code[i]>>24)&15,op=code[i]&0xffffu;
        if(!n||i+n>=count-1)return false;
        if(op==0x1f&&((code[i+2]&0xf000001fu)==(0xe0000000u|output)||code[i+1]==0x80080005u))return false;
        for(unsigned j=1;j<=n;++j)if((code[i+j]&0x70001800u)==0x20000000u&&
            (code[i+j]&0x7ffu)>=Constant&&(code[i+j]&0x7ffu)<Constant+4)return false;
        if(!declared&&op!=0x51&&op!=0x1f){
            // TEXCOORD8 is unused in both verified world layouts.
            out.insert(out.end(),{0x0200001fu,0x80080005u,0xe0070000u|output});
            declared=true;
        }
        out.insert(out.end(),code+i,code+i+n+1);
        i+=n+1;
    }
    if(!declared)return false;
    // Same native clip-space instructions for receivers; world position in r10.
    if(shape==SolarLighting::Shape::WorldReflect||shape==SolarLighting::Shape::Vehicle)out.insert(out.end(),{0x02000001u,0x8007000au,0x90e40000u});
    else for(unsigned j=0;j<3;++j)out.insert(out.end(),{0x03000009u,0x8000000au|(1u<<(16+j)),0x90e40000u,0xa0e40004u+j});
    out.insert(out.end(),{0x02000001u,0x8008000au,0xa0000053u});
    for(unsigned j=0;j<3;++j)out.insert(out.end(),{0x03000009u,0x8000000bu|(1u<<(16+j)),0x80e4000au,0xa0e40050u+j});
    out.insert(out.end(),{0x02000001u,0x8008000bu,0xa0000053u,0x02000001u,0xe0070000u|output,0x80e4000bu});
    if(caster)out.insert(out.end(),{0x02000001u,0xe00f0000u,0x80e4000bu});
    out.push_back(0xffffu);
    return true;
}
template<class Word> bool Extend(const Word* code,size_t count,bool caster,std::vector<Word>& out){
    return ExtendKnown(code,count,Identify(ShaderIdentity::InstructionHash(code,count)),caster,out);
}
}
