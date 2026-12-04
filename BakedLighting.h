#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>
#include <cstddef>
namespace BakedLighting {
inline constexpr unsigned Constant=66;
inline unsigned BrightnessRegister(uint64_t id){
    switch(id){
    case 0x5d5ade8d78123512ull:case 0x6d529a835424378ull:case 0x2ba23d5d011fe227ull:
    case 0xcee72fe64aaa653cull:case 0xf64192c6a3a51ca6ull:case 0x73e7f86c2329d930ull:return 10;
    case 0x3fb16f46396a8d0aull:case 0xbf7225589d5fa00eull:return 9;
    case 0x3bdc91a0330d743dull:case 0x3505f43461121dc7ull:return 4;
    case 0x96316a34fd596fabull:return 6;
    default:return 0;
    }
}
inline constexpr uint64_t Prelit=0xaf2bd44136e8a851ull;
inline bool RoadReflect(uint64_t id){
    return id==0xf47318ece7a9241aull||id==0xcfd7e18ea5e8f864ull||id==0xd03ad2bb92258209ull;
}
inline bool Supported(uint64_t id){return BrightnessRegister(id)!=0||id==Prelit||RoadReflect(id);}
inline float Blend(float original,float neutral,float weight){return original+(neutral-original)*std::clamp(weight,0.f,1.f);}
template<class Word> bool Extend(const Word* code,size_t count,uint64_t nativeId,std::vector<Word>& out){
    out.clear();
    if(!code||count<5||!Supported(nativeId)||code[count-1]!=0xffff)return false;
    const bool legacy=code[0]==0xfffe0101;
    const bool modern=code[0]==0xfffe0200||code[0]==0xfffe0300;
    if(!legacy&&!modern)return false;
    size_t body=1;
    while(body<count&&(code[body]&0xffffu)==0xfffeu)body+=1+((code[body]>>16)&0x7fff);
    if(body>=count-1)return false;
    out.push_back(code[0]);
    unsigned edits=0;
    const Word mul=static_cast<Word>(legacy?5:0x03000005),mad=static_cast<Word>(legacy?4:0x04000004),mov=static_cast<Word>(legacy?1:0x02000001);
    const Word add=static_cast<Word>(legacy?2:0x03000002);
    for(size_t i=body;i<count-1;){
        const auto dest=i+1<count?code[i+1]:0u;
        const bool prelit=nativeId==Prelit&&i+2<count&&code[i]==mov&&dest==0xd00f0000u&&code[i+2]==0x90e40001u;
        const bool color=i+3<count&&BrightnessRegister(nativeId)&&code[i]==mul&&
            (dest==0xd0070000u||dest==0xe0070001u||dest==0x80070008u)&&
            code[i+3]==(0xa0550000u|BrightnessRegister(nativeId));
        const bool road=i+3<count&&RoadReflect(nativeId)&&code[i]==add&&
            (dest==0xd0070000u||dest==0xe0070001u||dest==0x80070008u)&&
            code[i+2]==0x80e40000u&&code[i+3]==0x80e40000u;
        if(prelit){
            out.insert(out.end(),{mov,static_cast<Word>(0xd0080000u),static_cast<Word>(0x90ff0001u),mad,
                static_cast<Word>(0xd0070000u),static_cast<Word>(0x90e40001u),static_cast<Word>(0xa0000042u),static_cast<Word>(0xa0550042u)});
            i+=3;++edits;continue;
        }
        if(color||road){
            out.insert(out.end(),{code[i],static_cast<Word>(0x8007000au),code[i+2],code[i+3],mad,dest,
                static_cast<Word>(0x80e4000au),static_cast<Word>(0xa0000042u),static_cast<Word>(0xa0550042u)});
            i+=4;++edits;continue;
        }
        out.push_back(code[i++]);
    }
    if(edits!=1){out.clear();return false;}
    out.push_back(static_cast<Word>(0xffff));return true;
}
}
