#include "../LampClock.h"
#include "../HeadlightShader.h"
#include <cassert>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
int main(int argc,char** argv){
    using namespace LampClock;
    assert(Intensity(0,0)==1&&Intensity(1,0)==0&&Intensity(.5f,0)==.5f);
    assert(std::abs(Intensity(.5f,.2f)-.6f)<.00001f);
    assert(HeadMarker(HeadLeft)&&HeadMarker(HeadRight)&&HeadMarker(HeadCentre));
    assert(!HeadMarker(0x31a66786u)&&!HeadMarker(0xbf700a79u)&&!HeadMarker(0x7adf7ef8u));
    unsigned char record[0x60]{};record[4]=5;record[5]=2;
    std::memcpy(record+0x3e,"BRERA:HEADLIGHT",16);
    assert(DynamicHeadlight(record));
    record[4]=3;assert(!DynamicHeadlight(record));record[4]=5;
    std::memcpy(record+0x3e,"BRERA:TAILLIGHT",16);assert(!DynamicHeadlight(record));
    std::memset(record+0x3e,'A',34);assert(!DynamicHeadlight(record));
    assert(!WorldType(0,0xffffffffu)&&!WorldType(21,0xffffffffu)&&!WorldType(32,0xffffffffu));
    assert(WorldType(13,DefaultWorldMask)&&WorldType(30,DefaultWorldMask)&&!WorldType(19,DefaultWorldMask)&&!WorldType(31,DefaultWorldMask));
    if(argc!=2)return 0;
    std::ifstream file(argv[1],std::ios::binary);assert(file);
    std::vector<char> bytes((std::istreambuf_iterator<char>(file)),{});
    std::vector<uint32_t> words(bytes.size()/4);memcpy(words.data(),bytes.data(),words.size()*4);
    std::set<uint64_t> found;
    std::vector<uint32_t> out;
    for(size_t i=0;i+8<words.size();++i){
        if((words[i]!=0xffff0200&&words[i]!=0xffff0300)||(words[i+1]&0xffff)!=0xfffe||words[i+2]!=0x42415443)continue;
        size_t end=i+1;for(;end<words.size()&&end-i<16384;++end)if(words[end]==0xffff)break;
        if(end>=words.size()||words[end]!=0xffff)continue;
        const auto id=ShaderIdentity::InstructionHash(words.data()+i,end-i+1);
        if(!HeadlightShader::Supported(id))continue;
        assert(HeadlightShader::Extend(words.data()+i,end-i+1,out));found.insert(id);
        size_t p=1;unsigned newConstants=0;
        while(p<out.size()-1){
            const auto operands=(out[p]>>24)&15;assert(p+operands<out.size()-1);
            if((out[p]&0xffff)==5&&operands==3&&out[p+3]==0xa000001eu)++newConstants;
            p+=1+operands;
        }
        assert(p==out.size()-1&&newConstants>=1);
    }
    assert(found.size()==9);
    std::cout<<"Verified "<<found.size()<<" projected-headlight shader variants\n";
}
