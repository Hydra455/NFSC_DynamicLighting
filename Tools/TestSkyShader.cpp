#include "../SkyShader.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <cstring>
int main(int argc,char** argv){
    using namespace SkyShader;
    const auto zenith=Direction(0,90);
    assert(std::abs(zenith[2]-1.f)<.00001f);
    assert(SolarThreshold(.85f)>SolarThreshold(12.f));
    std::vector<uint32_t> unknown{0xffff0300,0xffff},out;
    assert(!Extend(unknown.data(),unknown.size(),out));
    const float matrix[]{1,0,0,-10,0,1,0,-20,0,0,1,-31,0,0,1,-30};
    float eye[4]{};
    assert(EyeFromMatrix(matrix,eye)&&eye[0]==10&&eye[1]==20&&eye[2]==30);
    const float singular[16]{};
    assert(!EyeFromMatrix(singular,eye));
    auto verify=[](const auto& code){
        size_t p=1;
        while(p<code.size()-1){
            const auto operands=(code[p]>>24)&15;
            assert(operands&&p+operands<code.size()-1);p+=1+operands;
        }
        assert(p==code.size()-1&&code.back()==0xffff);
    };
    verify(LowVertex<uint32_t>());verify(LowPixel<uint32_t>());
    if(argc!=2)return 0;
    std::ifstream file(argv[1],std::ios::binary);
    assert(file);
    std::vector<char> bytes((std::istreambuf_iterator<char>(file)),{});
    std::vector<uint32_t> words(bytes.size()/4);
    std::memcpy(words.data(),bytes.data(),words.size()*4);
    unsigned matched=0,lowVertex=0,lowPixel=0;
    for(size_t i=0;i+8<words.size();++i){
        if((words[i]!=0xffff0300&&words[i]!=0xffff0101&&words[i]!=0xfffe0101)||(words[i+1]&0xffff)!=0xfffe||words[i+2]!=0x42415443)continue;
        size_t end=i+1;
        for(;end<words.size()&&end-i<16384;++end)if(words[end]==0xffff)break;
        if(end>=words.size()||words[end]!=0xffff)continue;
        auto identity=ShaderIdentity::InstructionHash(words.data()+i,end-i+1);
        if(identity==LowVertexHash)++lowVertex;
        if(identity==LowPixelHash)++lowPixel;
        if(!Extend(words.data()+i,end-i+1,out))continue;
        ++matched;
        size_t body=i+1;
        while((words[body]&0xffff)==0xfffe)body+=1+((words[body]>>16)&0x7fff);
        const auto nativeRGB=1+(end+1-8-body);
        assert(out[nativeRGB+1]==0x80270004);
        assert(out[out.size()-3]==0x800f0800);
        assert(out.back()==0xffff);
        size_t p=nativeRGB+4;unsigned instructions=0;
        while(p<out.size()-1){
            const auto operands=(out[p]>>24)&15;
            assert(operands&&p+operands<out.size()-1);
            unsigned constantRegister=0xffffffffu;
            for(unsigned k=2;k<=operands;++k){
                const auto token=out[p+k];
                if((token&0x70001800u)!=0x20000000u)continue;
                const auto reg=token&0x7ffu;
                assert(constantRegister==0xffffffffu||constantRegister==reg);
                constantRegister=reg;
            }
            p+=1+operands;++instructions;
        }
        assert(p==out.size()-1&&instructions==32);
        verify(out);
        std::vector<uint32_t> legacy;
        assert(Extend(words.data()+i,end-i+1,legacy,false));
        verify(legacy);
        assert(legacy.size()<out.size());
        std::cout<<"Matched native sky; appended "<<instructions<<" instructions\n";
    }
    assert(matched==1);
    assert(lowVertex>=1&&lowPixel>=1);
    std::cout<<"Matched native low-detail sky vertex/pixel signatures\n";
}
