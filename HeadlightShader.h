#pragma once
#include <cstdint>
#include <vector>
#include <algorithm>
#include "ShaderIdentity.h"
namespace HeadlightShader {
inline constexpr unsigned Constant=30;
inline constexpr uint64_t Legacy=0x80294920aca4b546ull;
inline int Sampler(uint64_t hash){
    switch(hash){
    case 0x9aa7f839e5ec686bull:case 0x59ec907d1f7e9a8bull:return 2;
    case 0xf53979b77c636d07ull:case 0xd851e331bce6515eull:return 3;
    case 0x3865f39d53576bdaull:return 4;
    default:return -1;
    }
}
inline bool Supported(uint64_t hash){
    return hash==Legacy||Sampler(hash)>=0||hash==0x2baa54956750180cull||hash==0xf83e1b740487d31ull||
        hash==0xb54a763260eeecd4ull||hash==0xd1e2b007b8e35de9ull;
}
template<class Word> bool Extend(const Word* code,size_t count,std::vector<Word>& out){
    out.clear();
    if(!code||count<4||(code[0]!=0xffff0200&&code[0]!=0xffff0300)||code[count-1]!=0xffff)return false;
    const uint64_t id=ShaderIdentity::InstructionHash(code,count);
    if(!Supported(id)||id==Legacy)return false;
    const int sampler=Sampler(id);
    const uint32_t world2[]{0x04000004,0x80270001,0xa0000003,0x80ff0001,0x90e40000};
    const uint32_t world3[]{0x04000004,0x80270001,0xa000000a,0x80ff0001,0x90e40001};
    const uint32_t normal2[]{0x04000004,0x80270002,0x80ff0001,0xa0e4000b,0x90e40000};
    const uint32_t normal3[]{0x04000004,0x80270001,0x80ff0000,0xa0da000f,0x90e40001};
    const uint32_t* edge=id==0x2baa54956750180cull?world2:id==0xf83e1b740487d31ull?world3:
                         id==0xb54a763260eeecd4ull?normal2:id==0xd1e2b007b8e35de9ull?normal3:nullptr;
    out.push_back(code[0]);
    unsigned edits=0;
    auto multiply=[&](unsigned reg,unsigned mask,unsigned swizzle){
        out.push_back(static_cast<Word>(0x03000005));
        out.push_back(static_cast<Word>(0x80000000u|(mask<<16)|reg));
        out.push_back(static_cast<Word>(0x80000000u|(swizzle<<16)|reg));
        out.push_back(static_cast<Word>(0xa000001eu));++edits;
    };
    for(size_t i=1;i<count-1;){
        const auto token=code[i];const unsigned op=token&0xffff;
        if(op==0xfffe){const size_t n=(token>>16)&0x7fff;if(n>count-i-1)return false;i+=n+1;continue;}
        const size_t n=(token>>24)&15;
        if(i+n>=count-1)return false;
        if(edge&&n==4&&std::equal(edge,edge+5,code+i))multiply(id==0xd1e2b007b8e35de9ull?0:1,8,0xff);
        out.insert(out.end(),code+i,code+i+n+1);
        if(sampler>=0&&op==0x42&&n==3&&(code[i+3]&0xf000ffffu)==(0xa0000800u|static_cast<unsigned>(sampler))){
            multiply(code[i+1]&0x7ffu,(code[i+1]>>16)&15,0xe4);
        }
        i+=n+1;
    }
    if(!edits||(edge&&edits!=1))return false;
    out.push_back(static_cast<Word>(0xffff));return true;
}
}
