#include "../W2CLightMaskMath.h"
#include <cassert>
int main(){
    unsigned char src[128],dst[128];
    for(unsigned i=0;i<128;++i)src[i]=static_cast<unsigned char>(i+1);
    for(unsigned y=0;y<8;++y){
        W2CLightTextures::MaskRow(2,y,8,8,16,dst,src);
        for(unsigned i=0;i<128;++i)assert(dst[i]==(y<4&&i<64?0:src[i]));
    }
    W2CLightTextures::MaskRow(3,0,8,8,16,dst,nullptr);
    for(auto b:dst)assert(b==0);
    W2CLightTextures::MaskRow(3,0,8,8,8,dst,nullptr);
    for(unsigned i=0;i<64;++i)assert(dst[i]==(i%8>=4?255:0));
    W2CLightTextures::MaskRow(4,0,8,8,16,dst,nullptr);
    for(auto b:dst)assert(b==0);
    W2CLightTextures::MaskRow(2,0,1,1,16,dst,src);
    for(unsigned i=0;i<16;++i)assert(dst[i]==src[i]);
}
