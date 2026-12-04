#include "../DebrisShadowMesh.h"
#include <cassert>
#include <fstream>
#include <iostream>
int main(){
    using namespace DebrisShadowMesh;
    std::ifstream file("Assets/DebrisShadowMesh.bin",std::ios::binary);Models models;
    assert(Load(file,models,20407)&&models.size()==452);
    size_t triangles=0,associations=0;for(auto& x:models){triangles+=x.second.xyz.size()/9;associations+=x.second.owners.size();}
    assert(triangles==27965&&associations==39432);
    Model m;m.xyz={1,0,0,0,1,0,0,0,1};m.owners={{0,{0,0,0}},{1,{10,0,0}}};std::vector<uint8_t> disabled{1,0};
    assert(Match(m,{1,0,0},disabled)==0&&Match(m,{9,0,0},disabled)==65535&&Match(m,{5,0,0},disabled)==65535);
    disabled[0]=0;assert(Match(m,{1,0,0},disabled)==65535);
    float pose[16]{0,1,0,0,-1,0,0,0,0,0,1,0,10,20,30,1};assert(Rigid(pose));
    std::vector<float> out;Expand(m,pose,out);assert((out==std::vector<float>{10,21,30,9,20,30,10,20,31}));
    pose[15]=0;assert(!Rigid(pose));
    std::cout<<"Verified debris model ownership, rigid rotation/translation and ambiguity rejection\n";
}
