#pragma once
#include <istream>
#include <vector>
#include <cstdint>
#include <cstring>
#include <array>
#include <algorithm>
#include <cmath>
#include "EnvironmentShadowMath.h"
namespace TrackShadowMesh {
using EnvironmentShadowMath::Vec;
struct OverrideRow{uint16_t section,instance,flags;};
static_assert(sizeof(OverrideRow)==6);
inline constexpr uint16_t NoOwner=65535;
inline bool OverrideMask(const std::vector<OverrideRow>& expected,const std::vector<OverrideRow>& current,std::vector<uint8_t>& disabled){
    if(expected.empty()||current.size()!=expected.size())return false;
    std::vector<uint8_t> next(expected.size());
    for(size_t i=0;i<expected.size();++i){
        if(current[i].section!=expected[i].section||current[i].instance!=expected[i].instance)return false;
        next[i]=(current[i].flags&0x18)!=0;
    }
    disabled.swap(next);return true;
}
struct Tile{
    int32_t x=0,y=0;
    float z=0.f;
    uint32_t triangles=0;
    uint32_t group=1;
    Vec lo{},hi{};
    std::vector<int16_t> positions;
    std::vector<uint16_t> owners;
};
inline bool Read(std::istream& f,void* data,size_t n){return !!f.read(static_cast<char*>(data),static_cast<std::streamsize>(n));}
template<class T> bool Read(std::istream& f,T& value){return Read(f,&value,sizeof(value));}
inline bool Load(std::istream& in,std::vector<Tile>& result,std::vector<OverrideRow>* rows=nullptr){
    result.clear();
    char magic[8];uint32_t version=0,count=0;
    if(!Read(in,magic,8)||memcmp(magic,"NFSCWS15",8)||!Read(in,version)||(version<1||version>3)||!Read(in,count)||!count||count>32000)return false;
    std::vector<OverrideRow> expected;
    if(version==3){uint32_t n=0;if(!Read(in,n)||!n||n>=NoOwner)return false;expected.resize(n);if(!Read(in,expected.data(),expected.size()*sizeof(OverrideRow)))return false;}
    std::vector<Tile> tiles;tiles.reserve(count);
    uint64_t total=0;
    for(unsigned i=0;i<count;++i){
        Tile t;
        if(!Read(in,t.x)||!Read(in,t.y)||!Read(in,t.z)||!Read(in,t.triangles)||!std::isfinite(t.z)||
           t.x<-1000||t.x>1000||t.y<-1000||t.y>1000||std::abs(t.z)>30000||!t.triangles||t.triangles>100000)return false;
        if(version>=2&&(!Read(in,t.group)||t.group>1))return false;
        total+=t.triangles;if(total>10000000)return false;
        t.positions.resize(static_cast<size_t>(t.triangles)*9);
        if(!Read(in,t.positions.data(),t.positions.size()*sizeof(int16_t)))return false;
        if(version==3){t.owners.resize(t.triangles);if(!Read(in,t.owners.data(),t.owners.size()*sizeof(uint16_t)))return false;
            for(auto owner:t.owners)if(owner!=NoOwner&&owner>=expected.size())return false;}
        const Vec origin{t.x*64.f,t.y*64.f,t.z};
        t.lo={1e9f,1e9f,1e9f};t.hi={-1e9f,-1e9f,-1e9f};
        for(size_t p=0;p<t.positions.size();p+=3)for(unsigned j=0;j<3;++j){
            const float v=origin[j]+t.positions[p+j]/32.f;
            t.lo[j]=std::min(t.lo[j],v);t.hi[j]=std::max(t.hi[j],v);
        }
        tiles.push_back(std::move(t));
    }
    if(in.peek()!=std::char_traits<char>::eof())return false;
    result=std::move(tiles);if(rows)*rows=std::move(expected);return true;
}
inline float Distance(const Tile& t,const Vec& p){
    float sum=0.f;
    for(unsigned j=0;j<3;++j){const float d=std::max({t.lo[j]-p[j],p[j]-t.hi[j],0.f});sum+=d*d;}
    return std::sqrt(sum);
}
template<class Bounds> inline bool Intersects(const Bounds& t,const float* m){
    for(unsigned r=0;r<3;++r){
        float low=m[4*r+3],high=low;
        for(unsigned j=0;j<3;++j){
            const float a=m[4*r+j]*t.lo[j],b=m[4*r+j]*t.hi[j];
            low+=std::min(a,b);high+=std::max(a,b);
        }
        if(r<2?(low>1.02f||high<-1.02f):(low>1.01f||high<-.01f))return false;
    }
    return true;
}
struct Block{unsigned first=0,end=0;Vec lo{},hi{};};
inline std::vector<Block> BuildBlocks(const std::vector<Tile>& tiles){
    std::vector<Block> blocks;
    for(unsigned first=0;first<tiles.size();){
        Block b{first,first+1,tiles[first].lo,tiles[first].hi};
        // The extracted tile order is spatial. Bound short contiguous runs by X and Y.
        while(b.end<tiles.size()&&b.end-first<32&&tiles[b.end].x==tiles[first].x&&tiles[b.end].y-tiles[first].y<=4){
            for(unsigned j=0;j<3;++j){b.lo[j]=std::min(b.lo[j],tiles[b.end].lo[j]);b.hi[j]=std::max(b.hi[j],tiles[b.end].hi[j]);}++b.end;
        }
        first=b.end;blocks.push_back(b);
    }return blocks;
}
inline std::vector<unsigned> Select(const std::vector<Tile>& tiles,const Vec& center,const float* light,unsigned budget,const std::vector<unsigned>& previous,const std::vector<Block>* blocks=nullptr,unsigned* tested=nullptr){
    struct Candidate{unsigned id;float score;};
    std::vector<Candidate> list;
    if(tested)*tested=0;
    auto visit=[&](unsigned i){
        if(tested)++*tested;
        if(!Intersects(tiles[i],light))return;
        const bool retained=std::binary_search(previous.begin(),previous.end(),i);
        list.push_back({i,Distance(tiles[i],center)*(retained?.85f:1.f)});
    };
    if(blocks){for(const auto& block:*blocks)if(Intersects(block,light))for(unsigned i=block.first;i<block.end;++i)visit(i);}
    else for(unsigned i=0;i<tiles.size();++i)visit(i);
    std::sort(list.begin(),list.end(),[](auto a,auto b){return a.score==b.score?a.id<b.id:a.score<b.score;});
    std::vector<unsigned> selected;
    // Reserve a share for actual street furniture before dense vegetation and walls.
    // The total map budget is unchanged; unused reserved capacity flows back.
    unsigned reserve=budget/3;
    std::vector<unsigned char> used(tiles.size(),0);
    for(auto c:list)if(tiles[c.id].group==0&&tiles[c.id].triangles<=reserve){
        reserve-=tiles[c.id].triangles;budget-=tiles[c.id].triangles;selected.push_back(c.id);used[c.id]=1;
    }
    for(auto c:list)if(!used[c.id]&&tiles[c.id].triangles<=budget){budget-=tiles[c.id].triangles;selected.push_back(c.id);}
    std::sort(selected.begin(),selected.end());return selected;
}
inline void Expand(const Tile& t,std::vector<float>& out,const std::vector<uint8_t>& disabled={}){
    const Vec origin{t.x*64.f,t.y*64.f,t.z};
    for(size_t i=0;i<t.positions.size();i+=9){
        const auto owner=t.owners.empty()?NoOwner:t.owners[i/9];
        if(owner<disabled.size()&&disabled[owner])continue;
        for(unsigned k=0;k<9;++k)out.push_back(origin[k%3]+t.positions[i+k]/32.f);
    }
}
}
