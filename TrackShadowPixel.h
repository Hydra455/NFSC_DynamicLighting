#pragma once
#include <string>
#include <sstream>
#include <regex>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <vector>
#include <initializer_list>
namespace TrackShadowPixel {
template<class Word> bool Extend(const Word* code,size_t count,std::vector<Word>& out){
    out.clear();if(!code||count<4||code[0]!=0xffff0300||code[count-1]!=0xffff)return false;
    // The highest-detail car shader uses v9 for fog, but leaves v0 free.
    unsigned usedInputs=0;
    for(size_t i=1;i<count-1;){
        unsigned op=code[i]&0xffffu,n=(code[i]>>24)&15;
        if(op==0xfffe){size_t words=(code[i]>>16)&0x7fff;if(words>count-i-1)return false;i+=words+1;continue;}
        if(n>=count-i-1)return false;
        for(unsigned j=1;j<=n;++j){if((op==81&&j>1)||(op==31&&j==1))continue;
            const uint32_t v=code[i+j];if((v&0x70001800u)==0x10000000u&&(v&0x7ffu)<10)usedInputs|=1u<<(v&0x7ffu);}
        i+=n+1;
    }
    const unsigned input=(usedInputs&(1u<<9))?0:9;
    if(usedInputs&(1u<<input))return false;
    out.push_back(code[0]);bool declared=false;unsigned written=0;
    auto emit=[&](unsigned op,std::initializer_list<uint32_t> args){out.push_back(static_cast<Word>((args.size()<<24)|op));for(auto v:args)out.push_back(static_cast<Word>(v));};
    for(size_t i=1;i<count-1;){
        unsigned op=code[i]&0xffffu,n=(code[i]>>24)&15;
        if(op==0xfffe){size_t words=(code[i]>>16)&0x7fff;if(words>count-i-1)return false;i+=words+1;continue;}
        if(n>=count-i-1||(code[i]&0x10000000u)||op==25||op==26||op==28||op==30)return false;
        if(!n&&op!=29&&op!=39&&op!=42&&op!=43)return false;
        if(!declared&&op!=31&&op!=81){emit(31,{0x80080005u,0x90070000u|input});emit(31,{0x90000000u,0xa00f080fu});declared=true;}
        const auto start=out.size();out.insert(out.end(),code+i,code+i+n+1);
        if(op==31&&n==2&&code[i+1]==0x80080005u)return false;
        for(unsigned j=1;j<=n;++j){
            if((op==81&&j>1)||(op==31&&j==1))continue;
            const uint32_t v=code[i+j],type=v&0x70001800u,reg=v&0x7ffu;
            if((type==0&&reg>=20&&reg<=25)||(type==0x10000000u&&reg==input)||(type==0x20000800u&&reg==15)||(type==0x20000000u&&reg>=200&&reg<=203))return false;
            if(type==0x800u&&reg==0){if(j!=1||op==31)return false;written|=(v>>16)&15;out[start+j]=(v&0x8fff0000u)|20u;}
        }
        i+=n+1;
    }
    if(!declared||written!=15)return false;
    auto r=[](unsigned n,unsigned sw=0xe4){return 0x80000000u|(sw<<16)|n;};
    auto c=[](unsigned n,unsigned sw=0xe4){return 0xa0000000u|(sw<<16)|n;};
    auto d=[](unsigned n,unsigned mask){return 0x80000000u|(mask<<16)|n;};
    constexpr unsigned X=0,Y=0x55,Z=0xaa,W=0xff;
    emit(1,{d(21,15),c(203,W)});
    emit(4,{d(21,3),0x90440000u|input,c(200,0x44),c(200,0xee)});
    emit(2,{d(21,4),0x90aa0000u|input,c(201,Y)|0x01000000u});
    emit(2,{d(22,7),c(203,X),r(21)|0x01000000u});
    emit(10,{d(22,7),r(22),r(21)});
    emit(10,{d(22,1),r(22,X),r(22,Y)});emit(10,{d(22,1),r(22,X),r(22,Z)});
    emit(5,{d(22,1)|0x00100000u,r(22,X),c(203,Y)});
    emit(1,{d(23,15),c(203,W)});emit(2,{d(23,3),r(21),c(202,Y)});
    for(unsigned tap=0;tap<4;++tap){
        if(tap==1)emit(2,{d(23,1),r(23,X),c(202,X)});
        if(tap==2)emit(2,{d(23,2),r(23,Y),c(202,X)});
        if(tap==3)emit(2,{d(23,1),r(23,X),c(202,X)|0x01000000u});
        emit(66,{d(24,15),r(23),0xa0e4080fu});
        emit(2,{d(24,1),r(21,Z),r(24,X)|0x01000000u});
        // A steep saturating ramp avoids the driver-specific CMP restrictions.
        emit(5,{d(25,1u<<tap)|0x00100000u,r(24,X),c(202,Z)});
    }
    emit(9,{d(25,1),r(25),c(203,Z)});emit(5,{d(25,1),r(25,X),r(22,X)});
    emit(1,{d(24,1),c(203,X)});
    emit(4,{d(25,1),r(25,X)|0x01000000u,c(201,X),r(24,X)});
    emit(5,{d(20,7),r(20),r(25,X)});emit(1,{0x800f0800u,r(20)});
    out.push_back(static_cast<Word>(0xffff));return true;
}
inline std::string Assembly(const std::string& native){
    std::istringstream input(native);
    std::string line,body;bool profile=false,declared=false;unsigned outputs=0;
    const std::regex reserved(R"(\b(v9|s15|r2[0-7]|c20[0-3])\b)",std::regex::icase);
    const std::regex output(R"(\boc0\b)",std::regex::icase);
    const std::regex flow(R"(^\s*(ret|call|callnz|label)\b)",std::regex::icase);
    while(std::getline(input,line)){
        auto lower=line;std::transform(lower.begin(),lower.end(),lower.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
        if(!profile){if(lower.find("ps_3_0")!=std::string::npos){profile=true;body="ps_3_0\n";}continue;}
        const auto first=lower.find_first_not_of(" \t\r");
        if(first==std::string::npos||lower.compare(first,2,"//")==0)continue;
        if(std::regex_search(line,reserved)||std::regex_search(line,flow)||lower.find("texcoord8")!=std::string::npos)return {};
        if(!declared&&lower.compare(first,3,"dcl")&&lower.compare(first,3,"def")){
            body+="dcl_texcoord8 v9.xyz\ndcl_2d s15\n";declared=true;
        }
        if(std::regex_search(line,output)){line=std::regex_replace(line,output,"r20");++outputs;}
        body+=line+"\n";
    }
    if(!profile||!declared||!outputs)return {};
    body+=R"ASM(
mov r21, c203.wwww
mad r21.xy, v9.xyxy, c200.xyxy, c200.zwzw
add r21.z, v9.z, -c201.y
add r22.xyz, c203.x, -r21
min r22.xyz, r22, r21
min r22.x, r22.x, r22.y
min r22.x, r22.x, r22.z
mul_sat r22.x, r22.x, c203.y
mov r23, c203.wwww
add r23.xy, r21, c202.yy
texld r24, r23, s15
add r24.x, r21.z, -r24.x
mul_sat r25.x, r24.x, c202.z
add r23.x, r23.x, c202.x
texld r24, r23, s15
add r24.x, r21.z, -r24.x
mul_sat r25.y, r24.x, c202.z
add r23.y, r23.y, c202.x
texld r24, r23, s15
add r24.x, r21.z, -r24.x
mul_sat r25.z, r24.x, c202.z
add r23.x, r23.x, -c202.x
texld r24, r23, s15
add r24.x, r21.z, -r24.x
mul_sat r25.w, r24.x, c202.z
dp4 r25.x, r25, c203.zzzz
mul r25.x, r25.x, r22.x
mov r24.x, c203.x
mad r25.x, -r25.x, c201.x, r24.x
mul r20.xyz, r20, r25.x
mov oC0, r20
)ASM";
    return body;
}
}
