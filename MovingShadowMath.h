#pragma once
#include <algorithm>
#include <cstdint>

namespace MovingShadowMath {
inline unsigned Capacity(unsigned total,unsigned requested){return std::min(requested,total/4);}
inline bool Fits(unsigned used,unsigned count,unsigned limit){return used<=limit&&count>0&&count<=limit-used;}
inline bool IndexedRange(int base,unsigned min,unsigned num,unsigned start,unsigned count,bool list,unsigned stride,unsigned offset,
                         unsigned vbBytes,unsigned ibBytes,unsigned indexSize){
    if(!num||!count||stride<12||(indexSize!=2&&indexSize!=4))return false;
    const int64_t first=int64_t(base)+min,last=first+num;
    const uint64_t indices=list?uint64_t(count)*3:uint64_t(count)+2;
    // Divide before multiplication to avoid overflow on malformed inputs.
    return first>=0&&last>first&&offset<=vbBytes&&uint64_t(last)<=(vbBytes-offset)/stride&&
           uint64_t(start)+indices<=ibBytes/indexSize;
}
}
