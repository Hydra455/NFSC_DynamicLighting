#include "../BakedLighting.h"
#include "../SolarLighting.h"
#include "../BuildingShader.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <cstring>
#include <set>
int main(int argc,char** argv){
    using namespace BakedLighting;
    assert(Blend(.2f,1.f,0.f)==.2f);
    assert(std::abs(Blend(.2f,1.f,.5f)-.6f)<.00001f);
    assert(Blend(.2f,1.f,1.f)==1.f);
    if(argc!=2)return 0;
    std::ifstream input(argv[1],std::ios::binary);assert(input);
    std::vector<char> bytes((std::istreambuf_iterator<char>(input)),{});
    std::vector<uint32_t> words(bytes.size()/4);
    memcpy(words.data(),bytes.data(),words.size()*4);
    std::set<uint64_t> matched;unsigned combined=0,legacyPixel=0;
    for(size_t i=0;i+8<words.size();++i){
        if((words[i]!=0xfffe0300&&words[i]!=0xfffe0200&&words[i]!=0xfffe0101&&words[i]!=0xffff0101)||(words[i+1]&0xffff)!=0xfffe||words[i+2]!=0x42415443)continue;
        size_t end=i+1;while(end<words.size()&&end-i<16384&&words[end]!=0xffff)++end;
        if(end>=words.size()||words[end]!=0xffff)continue;
        size_t n=end-i+1;auto id=ShaderIdentity::InstructionHash(words.data()+i,n);
        std::vector<uint32_t> out,solar;
        if(id==0x234964188c93125cull){
            assert(BuildingShader::Extend(words.data()+i,n,0,out));assert(out[0]==0xffff0200);
            assert(BuildingShader::Extend(words.data()+i,n,0,out,true));
            assert(out[14]==0x04000004&&out[15]==0x80070000&&out[18]==0xa0ff001f);
            ++legacyPixel;
        }
        if(!Supported(id))continue;
        assert(Extend(words.data()+i,n,id,out));assert(out.back()==0xffff);
        assert(std::count(out.begin(),out.end(),0xa0000042u)==1);
        assert(std::count(out.begin(),out.end(),0xa0550042u)==1);
        if(SolarLighting::Extend(words.data()+i,n,solar)){
            assert(Extend(solar.data(),solar.size(),id,out));
            ++combined;
        }
        matched.insert(id);
    }
    assert(matched.size()==15&&combined>=3&&legacyPixel>=1);
    std::cout<<"Verified "<<matched.size()<<" baked world vertex layouts, "<<combined<<" combined solar layouts, "<<legacyPixel<<" legacy pixel layouts\n";
}
