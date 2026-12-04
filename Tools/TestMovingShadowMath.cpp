#include "../MovingShadowMath.h"
#include <cassert>
#include <iostream>
int main(){
    using namespace MovingShadowMath;
    assert(Capacity(60000,8000)==8000&&Capacity(10000,8000)==2500);
    assert(Fits(7000,1000,8000)&&!Fits(8001,1,8000)&&!Fits(8000,1,8000));
    assert(IndexedRange(0,0,100,0,50,true,32,0,3200,300,2));
    assert(IndexedRange(-10,10,100,0,50,true,32,0,3200,300,2));
    assert(!IndexedRange(-11,10,100,0,50,true,32,0,3200,300,2));
    assert(!IndexedRange(0,0,100,0,51,true,32,0,3200,300,2));
    assert(!IndexedRange(0,0,100,0,50,true,32,1,3200,300,2));
    assert(IndexedRange(0,0,100,0,50,false,32,0,3200,208,4));
    assert(!IndexedRange(0,0,100,0,51,false,32,0,3200,208,4));
    std::cout<<"Verified moving shadow budget and indexed draw range validation\n";
}
