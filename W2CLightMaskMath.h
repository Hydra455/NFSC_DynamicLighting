#pragma once
#include <cstring>
namespace W2CLightTextures {
inline void MaskRow(unsigned kind,unsigned y,unsigned cols,unsigned rows,unsigned block,unsigned char* dst,const unsigned char* src){
    if(kind==2){
        std::memcpy(dst,src,cols*block);
        if(y<rows/2)std::memset(dst,0,(cols/2)*block);
    }else {
        std::memset(dst,0,cols*block);
        // DXT1 zero endpoints with selector 0 still sample alpha=1.
        // Use the transparent selector for a projection mask.
        if((kind==3||kind==4)&&block==8)for(unsigned x=0;x<cols;++x)std::memset(dst+x*block+4,255,4);
    }
}
}
