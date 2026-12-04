#pragma once
#include <unordered_map>
#include <vector>
#include <istream>
#include <cstdint>
#include <cmath>
#include <cstring>
#include <algorithm>
#include "EnvironmentShadowMath.h"

namespace DebrisShadowMesh {
using EnvironmentShadowMath::Vec;
struct Owner {uint32_t id=0;Vec origin{};};
struct Model {std::vector<float> xyz;std::vector<Owner> owners;};
using Models=std::unordered_map<uint32_t,Model>;
template<class T> bool Read(std::istream& f,T& x){return !!f.read(reinterpret_cast<char*>(&x),sizeof(x));}
inline bool Load(std::istream& f,Models& out,size_t ownerCount){
    char magic[8];uint32_t models=0,associations=0;
    if(!f.read(magic,8)||memcmp(magic,"NFSCSM30",8)||!Read(f,models)||!Read(f,associations)||!models||models>20000||associations>100000)return false;
    Models next;uint64_t total=0;
    for(unsigned i=0;i<models;++i){uint32_t key=0,n=0;if(!Read(f,key)||!Read(f,n)||!key||!n||n>512||next.count(key))return false;
        total+=n;if(total>1000000)return false;auto& m=next[key];m.xyz.resize(size_t(n)*9);
        if(!f.read(reinterpret_cast<char*>(m.xyz.data()),m.xyz.size()*sizeof(float)))return false;
        for(float x:m.xyz)if(!std::isfinite(x)||std::abs(x)>128.f)return false;
    }
    for(unsigned i=0;i<associations;++i){uint32_t id=0,key=0;Vec origin{};
        if(!Read(f,id)||!Read(f,key)||!Read(f,origin)||id>=ownerCount)return false;
        auto it=next.find(key);if(it==next.end())return false;
        for(float x:origin)if(!std::isfinite(x)||std::abs(x)>30000.f)return false;
        it->second.owners.push_back({id,origin});
    }
    if(f.peek()!=std::char_traits<char>::eof())return false;out.swap(next);return true;
}
inline bool Rigid(const float* m){
    for(unsigned i=0;i<16;++i)if(!std::isfinite(m[i]))return false;
    if(std::abs(m[3])>.02f||std::abs(m[7])>.02f||std::abs(m[11])>.02f||std::abs(m[15]-1.f)>.02f)return false;
    for(unsigned i=0;i<3;++i){if(std::abs(m[12+i])>30000.f)return false;
        for(unsigned j=0;j<3;++j){float d=0;for(unsigned k=0;k<3;++k)d+=m[4*i+k]*m[4*j+k];if(std::abs(d-(i==j?1.f:0.f))>.08f)return false;}}
    return true;
}
inline unsigned Match(const Model& model,const Vec& p,const std::vector<uint8_t>& disabled){
    unsigned owner=65535;float nearest=144.f,second=144.f;
    for(const auto& x:model.owners){float d=EnvironmentShadowMath::DistanceSquared(p,x.origin);
        if(d<nearest){second=nearest;nearest=d;owner=x.id;}else if(d<second)second=d;}
    // Never claim ambiguous adjacent props or an intact nearest placement.
    return owner<disabled.size()&&disabled[owner]&&second-nearest>.04f?owner:65535;
}
inline void Expand(const Model& model,const float* m,std::vector<float>& out){
    for(size_t i=0;i<model.xyz.size();i+=3)for(unsigned j=0;j<3;++j)
        out.push_back(model.xyz[i]*m[j]+model.xyz[i+1]*m[4+j]+model.xyz[i+2]*m[8+j]+m[12+j]);
}
}
