#include "../W2CVehicleFill.h"
#include <cassert>
int main(){
    float a[40];for(auto& x:a)x=1.f;
    assert(W2CVehicleFill::Blend(a,.5f,.5f));
    for(unsigned n=0;n<10;++n)for(unsigned c=0;c<4;++c)
        assert(a[n*4+c]==(c==3?1.f:n==0?.75f:.5f));
    assert(W2CVehicleFill::Blend(a,.5f,1.f));
    for(unsigned n=0;n<10;++n)for(unsigned c=0;c<4;++c)
        assert(a[n*4+c]==(c==3?1.f:n==0?.5f:0.f));
    assert(!W2CVehicleFill::Blend(a,.5f,0.f));
}
