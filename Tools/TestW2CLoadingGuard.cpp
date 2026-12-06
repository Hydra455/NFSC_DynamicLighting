#include "../W2CLoadingGuard.h"
#include <cassert>
int main(){
    W2CLoadingGuard::State gate;
    gate.Update(false,0);gate.Update(false,60000);assert(!gate.lighting&&!gate.shadows);
    gate.Update(true,60001);gate.Update(true,61000);assert(!gate.lighting&&!gate.shadows);
    gate.Update(true,61001);assert(gate.lighting&&!gate.shadows);
    gate.Update(true,63001);assert(gate.lighting&&gate.shadows);
    gate.Update(false,63002);assert(!gate.lighting&&!gate.shadows);
    gate.Update(true,63003);assert(!gate.lighting&&!gate.shadows);
    gate.Update(true,66003);assert(gate.lighting&&gate.shadows);
}
