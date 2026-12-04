#pragma once
#include <cstdint>
#include <cstddef>

namespace ShaderIdentity {
template<class Word> uint64_t InstructionHash(const Word* code,size_t count){
    if(!code||count<2)return 0;
    size_t i=1;
    while(i<count&&(code[i]&0xffffu)==0xfffeu){
        const size_t words=(code[i]>>16)&0x7fffu;
        if(words>count-i-1)return 0;
        i+=words+1;
    }
    if(i>=count)return 0;
    uint64_t hash=14695981039346656037ull;
    hash^=code[0];hash*=1099511628211ull;
    for(;i<count;++i){hash^=code[i];hash*=1099511628211ull;}
    return hash;
}
}
