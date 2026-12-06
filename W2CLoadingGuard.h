#pragma once
#include <cstdint>
namespace W2CLoadingGuard {
struct State {
    bool entered=false,lighting=false,shadows=false;
    uint64_t since=0;
    void Update(bool gameplay,uint64_t now){
        if(!gameplay){entered=lighting=shadows=false;since=0;return;}
        if(!entered){entered=true;since=now;}
        const auto elapsed=now>=since?now-since:0;
        lighting=elapsed>=1000;shadows=elapsed>=3000;
    }
};
}
