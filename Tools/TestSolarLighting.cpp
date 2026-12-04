#include "../SolarLighting.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <cstring>
#include <iostream>
#include <set>
int main(int argc,char** argv){
    using namespace SolarLighting;
    assert(Factor(1,.7f,.8f,0)==1.f);
    assert(Factor(1,.7f,.8f,1)>Factor(0,.7f,.8f,1));
    assert(std::abs(Factor(-1,.7f,.8f,1)-.8f)<.00001f);
    const float vp[]{1,0,0,-10,0,1,0,-20,0,0,1,-31,0,0,1,-30};
    Matrix inv{};
    assert(Invert(vp,inv));
    const float car[]{0,-1,0,-10,1,0,0,-20,0,0,1,-31,0,0,1,-30};
    const float direction[]{1,0,0};float local[3]{};
    assert(LocalSun(inv,car,direction,local));
    assert(std::abs(local[0])<.00001f&&std::abs(local[1]+1.f)<.00001f);
    const float world[]{0,-1,0,0,1,0,0,0,0,0,1,0,0,0,0,1};
    Matrix inverseFromWorld{};
    assert(InverseFromWorld(car,world,inverseFromWorld));
    for(unsigned i=0;i<16;++i)assert(std::abs(inv[i]-inverseFromWorld[i])<.00001);
    float bad[16];memcpy(bad,car,sizeof bad);bad[0]=4.f;
    assert(!LocalSun(inv,bad,direction,local));
    if(argc!=2)return 0;
    std::ifstream file(argv[1],std::ios::binary);assert(file);
    std::vector<char> bytes((std::istreambuf_iterator<char>(file)),{});
    std::vector<uint32_t> words(bytes.size()/4);memcpy(words.data(),bytes.data(),words.size()*4);
    std::set<uint64_t> matched;
    std::vector<uint32_t> out;
    for(size_t i=0;i+8<words.size();++i){
        if(words[i]!=0xfffe0300||(words[i+1]&0xffff)!=0xfffe||words[i+2]!=0x42415443)continue;
        size_t end=i+1;for(;end<words.size()&&end-i<16384;++end)if(words[end]==0xffff)break;
        if(end>=words.size()||words[end]!=0xffff)continue;
        const auto id=ShaderIdentity::InstructionHash(words.data()+i,end-i+1);
        if(Identify(id)==Shape::None)continue;
        assert(Extend(words.data()+i,end-i+1,out));
        matched.insert(id);
        size_t p=1;unsigned colorWrites=0;
        while(p<out.size()-1){
            const unsigned n=(out[p]>>24)&15;assert(n&&p+n<out.size()-1);
            if((out[p]&0xffff)!=31&&(out[p+1]&0xf000ffffu)==0xe0000001u)++colorWrites;
            p+=n+1;
        }
        assert(p==out.size()-1&&colorWrites==1&&out.back()==0xffff);
    }
    assert(matched.size()==6);
    std::cout<<"Verified "<<matched.size()<<" distinct native solar-light shader variants\n";
}
