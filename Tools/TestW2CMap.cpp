#include "../TrackShadowMesh.h"
#include "../DebrisShadowMesh.h"
#include <cassert>
#include <fstream>
#include <iostream>

int main(){
    using namespace TrackShadowMesh;
    std::ifstream stream("Assets/W2CWorldShadowMesh.bin",std::ios::binary);
    std::vector<Tile> tiles;std::vector<OverrideRow> owners;
    assert(Load(stream,tiles,&owners));
    assert(owners.size()==55812&&tiles.size()==21037);
    uint64_t triangles=0,owned=0;unsigned details=0;
    std::vector<uint8_t> used(owners.size());
    for(const auto& t:tiles){triangles+=t.triangles;details+=t.group==0;assert(t.owners.size()==t.triangles&&t.triangles<=2048);
        for(auto id:t.owners)if(id!=NoOwner){assert(id<owners.size());used[id]=1;++owned;}}
    assert(triangles==8478412&&details>1000);
    assert(owned==2120307&&std::count(used.begin(),used.end(),1)==41985);
    auto active=owners;std::vector<uint8_t> disabled;
    assert(OverrideMask(owners,active,disabled));
    std::fill(disabled.begin(),disabled.end(),0);
    for(const auto& t:tiles){
        const auto it=std::find_if(t.owners.begin(),t.owners.end(),[](auto id){return id!=NoOwner;});
        if(it==t.owners.end())continue;
        auto id=*it;std::vector<float> before,after,restored;Expand(t,before,disabled);
        active[id].flags|=0x18;assert(OverrideMask(owners,active,disabled)&&disabled[id]);
        Expand(t,after,disabled);assert(before.size()-after.size()==9ull*std::count(t.owners.begin(),t.owners.end(),id));
        active[id].flags&=~0x18;assert(OverrideMask(owners,active,disabled)&&!disabled[id]);
        Expand(t,restored,disabled);assert(before==restored);
        active[id].instance^=1;assert(!OverrideMask(owners,active,disabled));break;
    }
    std::ifstream debris("Assets/W2CDebrisShadowMesh.bin",std::ios::binary);
    DebrisShadowMesh::Models models;assert(DebrisShadowMesh::Load(debris,models,owners.size()));
    size_t modelTriangles=0,associations=0;
    for(const auto& entry:models){modelTriangles+=entry.second.xyz.size()/9;associations+=entry.second.owners.size();}
    assert(models.size()==1188&&modelTriangles==85797&&associations==98925);
    auto blocks=BuildBlocks(tiles);
    unsigned tested=0;
    for(unsigned i=0;i<32;++i){
        const auto& t=tiles[i*(tiles.size()-1)/31];
        Vec center;for(unsigned axis=0;axis<3;++axis)center[axis]=(t.lo[axis]+t.hi[axis])*.5f;
        float m[16]{};assert(EnvironmentShadowMath::LightMatrix(center,{.44f,.24f,.86f},100.f,1024,m));
        auto result=Select(tiles,center,m,60000,{},&blocks,&tested);
        assert(!result.empty()&&result==Select(tiles,center,m,60000,{}));
        size_t count=0;for(auto id:result)count+=tiles[id].triangles;
        assert(count<=60000);
    }
    std::cout<<tiles.size()<<" W2C batches, "<<triangles<<" triangles, "<<owned<<" owned; 32 distributed light-space selections validated\n";
    std::cout<<owners.size()<<" override rows and "<<associations<<" debris associations validated\n";
}
