#include "../EnvironmentShadowMath.h"
#include "../EnvironmentShadowShader.h"
#include "../TrackShadowMesh.h"
#include "../TrackShadowPixel.h"
#include "../HeadlightShader.h"
#include "../BuildingShader.h"
#include <cassert>
#include <iostream>
#include <fstream>
#include <iterator>
#include <cstring>
#include <set>
int main(int argc,char** argv){
    using namespace EnvironmentShadowMath;
    float m[16]{};
    Vec center{125.f,-26.f,15.f},sun{.44f,.24f,.86f};
    assert(Normalize(sun));
    const auto quantized=StableSun(sun,1024);
    assert(DistanceSquared(sun,quantized)<1.f/(1024.f*1024.f));
    assert(DistanceSquared(quantized,StableSun(quantized,1024))<1e-10f);
    assert(LightMatrix(center,sun,100.f,1024,m));
    auto depth=[&](const Vec& p){return p[0]*m[8]+p[1]*m[9]+p[2]*m[10]+m[11];};
    const Vec occluder{center[0]+sun[0]*20.f,center[1]+sun[1]*20.f,center[2]+sun[2]*20.f};
    assert(depth(occluder)<depth(center));
    assert(std::abs(depth(center)-.5f)<.00001f);
    for(unsigned row=0;row<2;++row){
        const auto project=[&](const Vec& p){return p[0]*m[row*4]+p[1]*m[row*4+1]+p[2]*m[row*4+2]+m[row*4+3];};
        assert(std::abs(project(center)-project(occluder))<.00001f);
        assert(std::abs(project(center))<=1.f/1024.f+.00001f);
    }
    assert(!LightMatrix(center,{1,0,0},100,1024,m));
    assert(!LightMatrix(center,sun,0,1024,m));
    SolarLighting::Matrix inv{1,0,0,50,0,1,0,-12,0,0,1,4,0,0,0,1};
    Vec camera{};
    assert(Camera(inv,camera)&&camera[0]==50&&camera[1]==-12&&camera[2]==4);
    inv[15]=0;assert(!Camera(inv,camera));
    // Same eye, two different camera orientations. The inverse projection's
    // homogeneous clip-z column gives the eye independently of pitch.
    const float eye[]={125.f,-26.f,15.f};
    for(float pitch:{0.f,.65f,1.56f}){
        const float c=std::cos(pitch),s=std::sin(pitch);
        float view[16]{1,0,0,-eye[0],0,c,-s,-c*eye[1]+s*eye[2],0,s,c,-s*eye[1]-c*eye[2],0,0,0,1};
        float projection[16]{1.4f,0,0,0,0,2.f,0,0,0,0,1.001f,-.2f,0,0,1,0},vp[16]{};
        for(unsigned r=0;r<4;++r)for(unsigned j=0;j<4;++j)for(unsigned k=0;k<4;++k)vp[r*4+j]+=projection[r*4+k]*view[k*4+j];
        SolarLighting::Matrix ivp{};assert(SolarLighting::Invert(vp,ivp));
        assert(PerspectiveCamera(ivp,camera));
        for(unsigned j=0;j<3;++j)assert(std::abs(camera[j]-eye[j])<.001f);
        float car[16]{0,-1,0,131,1,0,0,-23,0,0,1,13,0,0,0,1},carWvp[16]{},reconstructed[16]{},localLight[12]{};
        for(unsigned r=0;r<4;++r)for(unsigned j=0;j<4;++j)for(unsigned k=0;k<4;++k)carWvp[r*4+j]+=vp[r*4+k]*car[k*4+j];
        assert(VehicleWorld(ivp,carWvp,reconstructed));
        for(unsigned j=0;j<16;++j)assert(std::abs(car[j]-reconstructed[j])<.002f);
        LocalLight(m,reconstructed,localLight);
        const float local[4]{2,3,1,1},world[4]{128,-21,14,1};
        for(unsigned r=0;r<3;++r){float a=0,b=0;for(unsigned j=0;j<4;++j){a+=localLight[r*4+j]*local[j];b+=m[r*4+j]*world[j];}assert(std::abs(a-b)<.0001f);}
    }
    assert(Priority(center,center,1.f,true)==0.f);
    Vec near{130.f,-26.f,15.f},far{140.f,-26.f,15.f};
    assert(Priority(center,near,0.f,false)<Priority(center,far,0.f,true));
    assert(Priority(center,far,0.f,true)<Priority(center,far,0.f,false));
    assert(RetentionDistance(100.f)==250.f);
    std::vector<TrackShadowMesh::Tile> dense(5);
    for(unsigned i=0;i<dense.size();++i){dense[i].lo=dense[i].hi=center;dense[i].triangles=20;}
    dense.back().group=0;dense.back().lo=dense.back().hi=far;
    auto reserved=TrackShadowMesh::Select(dense,center,m,60,{});
    assert(reserved.size()==3&&std::binary_search(reserved.begin(),reserved.end(),4u));
    std::cout<<"Verified light-space depth, occluder projection, texel snapping and camera recovery\n";
    if(argc!=2)return 0;
    std::ifstream input(argv[1],std::ios::binary);assert(input);
    std::vector<char> bytes((std::istreambuf_iterator<char>(input)),{});
    std::vector<uint32_t> words(bytes.size()/4);
    memcpy(words.data(),bytes.data(),words.size()*4);
    std::set<uint64_t> checked;
    for(size_t i=0;i+8<words.size();++i){
        if(words[i]!=0xfffe0300||words[i+2]!=0x42415443||(words[i+1]&0xffff)!=0xfffe)continue;
        size_t end=i+1;
        for(;end<words.size()&&end-i<16384;++end)if(words[end]==0xffff)break;
        if(end>=words.size()||words[end]!=0xffff)continue;
        const auto id=ShaderIdentity::InstructionHash(words.data()+i,end-i+1);
        const auto shape=EnvironmentShadowShader::Identify(id);
        if(shape==SolarLighting::Shape::None)continue;
        std::vector<uint32_t> receiver,caster;
        assert(EnvironmentShadowShader::Extend(words.data()+i,end-i+1,false,receiver));
        if(shape!=SolarLighting::Shape::Vehicle){
            assert(EnvironmentShadowShader::Extend(words.data()+i,end-i+1,true,caster));
            assert(caster.size()==receiver.size()+3);
            assert(std::equal(receiver.begin(),receiver.end()-1,caster.begin()));
            assert(caster[caster.size()-3]==0xe00f0000u);
        }else assert(!EnvironmentShadowShader::Extend(words.data()+i,end-i+1,true,caster));
        // Verify the exact original executable instruction body is preserved.
        size_t body=i+1;
        while((words[body]&0xffffu)==0xfffeu)body+=1+((words[body]>>16)&0x7fff);
        size_t at=1;
        for(size_t j=body;j<end;){
            if(receiver[at]==0x0200001fu&&receiver[at+1]==0x80080005u&&receiver[at+2]==(shape==SolarLighting::Shape::Vehicle?0xe007000bu:0xe0070009u))at+=3;
            const size_t n=1+((words[j]>>24)&15);
            assert(std::equal(words.begin()+j,words.begin()+j+n,receiver.begin()+at));
            j+=n;at+=n;
        }
        checked.insert(id);
    }
    assert(checked.size()==7);
    std::set<uint64_t> inlinePrograms,composedPrograms;
    for(size_t i=0;i+8<words.size();++i){
        if(words[i]!=0xffff0300||words[i+2]!=0x42415443||(words[i+1]&0xffff)!=0xfffe)continue;
        size_t end=i+1;for(;end<words.size()&&end-i<16384;++end)if(words[end]==0xffff)break;
        if(end>=words.size()||words[end]!=0xffff)continue;
        std::vector<uint32_t> extended;
        if(!TrackShadowPixel::Extend(words.data()+i,end-i+1,extended))continue;
        assert(extended.front()==0xffff0300&&extended.back()==0xffff);
        assert(extended[extended.size()-3]==0x800f0800u);
        // D3D9 PS3 reads at most one distinct float constant per instruction.
        // Check the injected instructions independently of native bytecode.
        bool tail=false;
        for(size_t p=1;p<extended.size()-1;){
            unsigned n=(extended[p]>>24)&15;assert(p+n<extended.size()-1);
            if(n==2&&extended[p+1]==0x800f0015u&&extended[p+2]==0xa0ff00cbu)tail=true;
            if(tail){std::set<unsigned> constants;
                for(unsigned j=2;j<=n;++j)if((extended[p+j]&0x70001800u)==0x20000000u)constants.insert(extended[p+j]&0x7ffu);
                assert(constants.size()<=1);
            }
            p+=n+1;
        }
        assert(tail);
        inlinePrograms.insert(ShaderIdentity::InstructionHash(words.data()+i,end-i+1));
        std::vector<uint32_t> head,building;
        if(HeadlightShader::Extend(words.data()+i,end-i+1,head)){
            assert(TrackShadowPixel::Extend(head.data(),head.size(),extended));
            if(BuildingShader::Extend(head.data(),head.size(),0,building)){
                assert(TrackShadowPixel::Extend(building.data(),building.size(),extended));
                composedPrograms.insert(ShaderIdentity::InstructionHash(words.data()+i,end-i+1));
            }
        }
    }
    assert(inlinePrograms.size()>=5);
    assert(inlinePrograms.count(0x31d5fba288aeb2faull)); // high-detail car: fog occupies v9
    assert(inlinePrograms.count(0x56de07d4faea00beull)); // standard car
    assert(inlinePrograms.count(0xbca7e813778ee818ull)); // low-detail car
    assert(!composedPrograms.empty());
    std::cout<<"Direct shadow pixel bytecode accepted "<<inlinePrograms.size()<<" native PS3 layouts\n";
    std::cout<<"Verified native clip-space preservation for four world and three car vertex shaders\n";
    std::ifstream track("Assets/WorldShadowMesh.bin",std::ios::binary);
    assert(track);
    std::vector<TrackShadowMesh::Tile> tiles;
    std::vector<TrackShadowMesh::OverrideRow> expected;
    assert(TrackShadowMesh::Load(track,tiles,&expected));
    assert(expected.size()==20407);
    auto current=expected;std::vector<uint8_t> disabled;
    assert(TrackShadowMesh::OverrideMask(expected,current,disabled));
    std::fill(disabled.begin(),disabled.end(),0);
    unsigned owned=0;std::set<uint16_t> uniqueOwners;
    for(const auto& t:tiles)for(auto owner:t.owners)if(owner!=TrackShadowMesh::NoOwner){++owned;uniqueOwners.insert(owner);}
    assert(owned==410615&&uniqueOwners.size()==15040);
    for(const auto& t:tiles){
        auto it=std::find_if(t.owners.begin(),t.owners.end(),[](auto n){return n!=TrackShadowMesh::NoOwner;});
        if(it==t.owners.end())continue;
        auto owner=*it;std::vector<float> before,after,restored;
        TrackShadowMesh::Expand(t,before,disabled);disabled[owner]=1;TrackShadowMesh::Expand(t,after,disabled);
        assert(before.size()-after.size()==size_t(std::count(t.owners.begin(),t.owners.end(),owner))*9);
        disabled[owner]=0;TrackShadowMesh::Expand(t,restored,disabled);assert(restored==before);
        current[owner].flags|=0x10;assert(TrackShadowMesh::OverrideMask(expected,current,disabled)&&disabled[owner]);
        current[owner].flags&=~0x18;assert(TrackShadowMesh::OverrideMask(expected,current,disabled)&&!disabled[owner]);
        current[owner].instance^=1;assert(!TrackShadowMesh::OverrideMask(expected,current,disabled));break;
    }
    uint64_t triangles=0;
    for(const auto& t:tiles)triangles+=t.triangles;
    assert(tiles.size()==11093&&triangles==3978441);
    assert(std::count_if(tiles.begin(),tiles.end(),[](const auto& t){return t.group==0;})>1000);
    for(const auto& t:tiles)assert(t.triangles<=2048);
    Vec city{3900.f,2800.f,130.f};
    assert(LightMatrix(city,{.44f,.24f,.86f},100.f,1024,m));
    auto selection=TrackShadowMesh::Select(tiles,city,m,60000,{});
    assert(!selection.empty());
    unsigned chosen=0;std::vector<float> positions;
    for(auto id:selection){chosen+=tiles[id].triangles;TrackShadowMesh::Expand(tiles[id],positions);}
    assert(chosen<=60000&&positions.size()==chosen*9ull);
    assert(TrackShadowMesh::Select(tiles,city,m,60000,selection)==selection);
    // Selection is world/light-space: no camera facing vector is an input.
    assert(TrackShadowMesh::Select(tiles,city,m,60000,{})==selection);
    const auto blocks=TrackShadowMesh::BuildBlocks(tiles);unsigned tested=0;
    assert(TrackShadowMesh::Select(tiles,city,m,60000,{},&blocks,&tested)==selection);
    assert(tested<tiles.size()/3);
    for(unsigned i=0;i<24;++i){Vec eye{city[0]+float(i)*12.f,city[1]-float(i)*7.f,city[2]};
        assert(LightMatrix(eye,{.44f,.24f,.86f},100.f,1024,m));
        assert(TrackShadowMesh::Select(tiles,eye,m,60000,selection,&blocks)==TrackShadowMesh::Select(tiles,eye,m,60000,selection));}
    std::cout<<"Spatial selection inspected "<<tested<<"/"<<tiles.size()<<" tiles at the reference location\n";
    std::istringstream malformed("NFSCWS15");assert(!TrackShadowMesh::Load(malformed,tiles));
    const auto pixel=TrackShadowPixel::Assembly("ps_3_0\ndcl_texcoord v0\nmov oC0, v0\n");
    assert(pixel.find("mov r20, v0")!=std::string::npos&&pixel.find("dcl_texcoord8 v9.xyz")!=std::string::npos&&pixel.find("mov oC0, r20")!=std::string::npos);
    assert(pixel.find("dsx")==std::string::npos&&pixel.find("dsy")==std::string::npos);
    assert(pixel.find("mad r25.x, -r25.x, c201.x, c203.x")==std::string::npos);
    assert(TrackShadowPixel::Assembly("ps_3_0\ndcl_texcoord v9\nmov oC0, v9\n").empty());
    assert(TrackShadowPixel::Assembly("ps_2_0\nmov oC0, r0\n").empty());
    std::cout<<"Verified "<<triangles<<" world-space track triangles, reserved prop capacity, bounded batches, stable cell selection, budget and inline shader assembly checks\n";
}
