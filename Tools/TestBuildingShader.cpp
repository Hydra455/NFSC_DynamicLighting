#include "../BuildingShader.h"
#include "../HeadlightShader.h"
#include <cassert>
#include <iostream>
#include <fstream>
#include <iterator>
#include <cstring>
#include <set>
int main(int argc,char** argv){
    using namespace BuildingShader;
    assert(Strength(0,1.2f,.4f)==1.2f);
    assert(std::abs(Strength(.5f,1.2f,.4f)-.8f)<.00001f);
    assert(std::abs(Strength(1,1.2f,.4f)-.4f)<.00001f);
    std::vector<uint32_t> native{0xffff0300,0x03000042,0x800f0000,0x90e40000,0xa0e40800,0x02000001,0x800f0800,0x80e40000,0xffff};
    std::vector<uint32_t> out;
    assert(Extend(native.data(),native.size(),0,out));
    assert(out.size()==native.size()+4);
    assert(out[6]==0x800f0000&&out[8]==0xa0e4001f);
    assert(Extend(native.data(),native.size(),0,out,true));
    assert(out.size()==native.size()+5);
    assert(out[5]==0x04000004&&out[6]==0x80070000&&out[9]==0xa0ff001f);
    assert(Extend(native.data(),native.size(),0,out,2));
    assert(out[5]==0x04000004&&out[6]==0x80070000&&out[8]==0xa0ff001f&&out[9]==0xa0e4001f);
    assert(Skyline(.8f,0.f,.46f,.16f)==.8f);
    assert(Skyline(.1f,1.f,.46f,.16f)>.1f);
    assert(Skyline(.9f,1.f,.46f,.16f)<.9f);
    assert(!Extend(native.data(),native.size(),1,out));
    native[7]=0xa0e4001f;
    assert(!Extend(native.data(),native.size(),0,out));
    if(argc!=2)return 0;
    std::ifstream input(argv[1],std::ios::binary);
    assert(input);
    std::vector<char> bytes((std::istreambuf_iterator<char>(input)),{});
    std::vector<uint32_t> words(bytes.size()/4);
    memcpy(words.data(),bytes.data(),words.size()*4);
    unsigned matched=0;
    unsigned water=0;
    std::set<uint64_t> roadCombined;
    for(size_t i=0;i+8<words.size();++i){
        if((words[i]!=0xffff0200&&words[i]!=0xffff0300)||(words[i+1]&0xffff)!=0xfffe||words[i+2]!=0x42415443)continue;
        size_t end=i+1;
        while(end<words.size()&&end-i<16384&&words[end]!=0xffff)++end;
        if(end>=words.size()||words[end]!=0xffff)continue;
        const auto id=ShaderIdentity::InstructionHash(words.data()+i,end-i+1);
        if(id==NativeWater){
            assert(Extend(words.data()+i,end-i+1,0,out,3));
            assert(out[out.size()-8]==0x80070000&&out[out.size()-6]==0xa0ff001f&&out[out.size()-5]==0xa0e4001f);
            ++water;
        }
        if(id==0xf53979b77c636d07ull||id==0xd851e331bce6515eull||id==0x3865f39d53576bdaull){
            std::vector<uint32_t> head,combined;
            assert(HeadlightShader::Extend(words.data()+i,end-i+1,head));
            assert(Extend(head.data(),head.size(),0,combined));
            roadCombined.insert(id);
        }
        if(!Extend(words.data()+i,end-i+1,0,out))continue;
        ++matched;
        for(size_t p=1;p<out.size()-1;){
            const auto n=(out[p]>>24)&15;
            assert((n||(out[p]&0xffff)==0x1d||(out[p]&0xffff)==0x27||(out[p]&0xffff)==0x2a||(out[p]&0xffff)==0x2b)&&p+n<out.size()-1);
            if((out[p]&0xffff)==5&&n==3&&out[p+3]==0xa0e4001f)assert(((out[p+1]>>16)&15)!=0);
            p+=n+1;
        }
        std::vector<uint32_t> skyline;
        if(Extend(words.data()+i,end-i+1,0,skyline,true)){
            for(size_t p=1;p<skyline.size()-1;){
                const auto n=(skyline[p]>>24)&15;
                if((skyline[p]&0xffff)==4&&n==4&&skyline[p+4]==0xa0ff001f)
                    assert(((skyline[p+1]>>16)&8)==0);
                p+=n+1;
            }
        }
    }
    assert(matched>0);
    assert(water>0);
    assert(roadCombined.size()==3);
    std::cout<<"Validated material RGB extension on "<<matched<<" native PS2/3 programs\n";
}
