#pragma once
#include <cstdint>
#include <cstddef>
#include <vector>
#include <cmath>
#include <algorithm>
#include "ShaderIdentity.h"
namespace BuildingShader {
inline constexpr unsigned Constant=31;
inline constexpr uint64_t NativeWater=0x8820b86f712771deull;
inline float Strength(float daylight,float night,float day){
    return night+(day-night)*std::clamp(daylight,0.f,1.f);
}
inline float Skyline(float value,float weight,float scale,float fill){
    const float w=std::clamp(weight,0.f,1.f);
    return value*(1.f+(scale-1.f)*w)+fill*w;
}
template<class Word> bool Extend(const Word* code,size_t count,unsigned sampler,std::vector<Word>& out,unsigned style=0){
    out.clear();
    if(style==3){
        if(!code||count<5||ShaderIdentity::InstructionHash(code,count)!=NativeWater||
            code[count-4]!=0x02000001||code[count-3]!=0x800f0800||code[count-2]!=0x80e40000||code[count-1]!=0xffff)return false;
        out.assign(code,code+count-4);
        out.insert(out.end(),{0x04000004u,0x80070000u,0x80e40000u,0xa0ff001fu,0xa0e4001fu});
        out.insert(out.end(),code+count-4,code+count);
        return true;
    }
    if(code&&count>=4&&code[0]==0xffff0101&&sampler==0&&ShaderIdentity::InstructionHash(code,count)==0x234964188c93125cull){
        const uint32_t replacement[]{0xffff0200,0x0200001f,0x80000000,0x900f0000,
            0x0200001f,0x80000000,0xb0030000,0x0200001f,0x90000000,0xa00f0800,
            0x03000042,0x800f0000,0xb0e40000,0xa0e40800,
            0x03000005,0x800f0000,0x80e40000,0xa0e4001f,
            0x03000005,0x800f0000,0x80e40000,0x90e40000,
            0x03000002,0x800f0000,0x80e40000,0x80e40000,
            0x02000001,0x800f0800,0x80e40000,0xffff};
        out.assign(replacement,replacement+sizeof(replacement)/sizeof(*replacement));
        if(style){
            // Replace the texture multiplier only; preserve its original alpha.
            constexpr size_t offset=14;
            out.erase(out.begin()+offset,out.begin()+offset+4);
            out.insert(out.begin()+offset,{0x04000004u,0x80070000u,0x80e40000u,0xa0e4001fu,0xa0ff001fu});
            if(style==2)std::swap(out[offset+3],out[offset+4]);
        }
        return true;
    }
    if(!code||count<4||sampler>=16||(code[0]!=0xffff0200&&code[0]!=0xffff0300)||code[count-1]!=0xffff)return false;
    out.push_back(code[0]);
    unsigned edits=0;
    for(size_t i=1;i<count-1;){
        const unsigned op=code[i]&0xffffu;
        if(op==0xfffe){const size_t n=(code[i]>>16)&0x7fffu;if(i+n>=count-1)return false;i+=n+1;continue;}
        const unsigned n=(code[i]>>24)&15;
        if(!n){
            if(op!=0x1d&&op!=0x27&&op!=0x2a&&op!=0x2b)return false;
            out.push_back(code[i++]);continue;
        }
        if(i+n>=count-1||(code[i]&0x10000000u))return false;
        for(unsigned j=1;j<=n;++j)
            if((code[i+j]&0x70001800u)==0x20000000u&&(code[i+j]&0x7ffu)==Constant)return false;
        out.insert(out.end(),code+i,code+i+n+1);
        if(op==0x42&&n==3&&(code[i+3]&0xf000ffffu)==(0xa0000800u|sampler)){
            const auto dest=code[i+1];
            const unsigned mask=(dest>>16)&15;
            if((dest&0x70001800u)!=0||!mask)return false;
            const unsigned reg=dest&0x7ffu;
            if(style){
                if(!(mask&7)) {i+=n+1;continue;}
                out.insert(out.end(),{static_cast<Word>(0x04000004),
                    static_cast<Word>(0x80000000u|((mask&7)<<16)|reg),
                    static_cast<Word>(0x80e40000u|reg),static_cast<Word>(0xa0e4001fu),
                    static_cast<Word>(0xa0ff001fu)});
                if(style==2)std::swap(out[out.size()-2],out.back());
            }else out.insert(out.end(),{static_cast<Word>(0x03000005),
                static_cast<Word>(0x80000000u|(mask<<16)|reg),
                static_cast<Word>(0x80e40000u|reg),static_cast<Word>(0xa0e4001fu)});
            ++edits;
        }
        i+=n+1;
    }
    if(!edits)return false;
    out.push_back(static_cast<Word>(0xffff));return true;
}
}
