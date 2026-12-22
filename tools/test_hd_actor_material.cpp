#include "common/rt64_hd_actor_material.h"
#include <cassert>
#include <cmath>
#include <cstdio>
int main(){using namespace RT64::HD;interop::OtherMode mode{};mode.H=G_CYC_1CYCLE;
    interop::ColorCombiner deadPrimitive{0,(3u<<21)|(7u<<3)|(7u<<18)|1u};
    assert(actorUsesPrimitiveAlpha(deadPrimitive,mode));assert(actorMaterialOpacity(deadPrimitive,mode,0,1,1)==1);
    interop::ColorCombiner envFade{0,(7u<<21)|(7u<<3)|(7u<<18)|5u};
    assert(std::abs(actorMaterialOpacity(envFade,mode,0,.6f,1)-.6f)<1e-6f);
    assert(std::abs(actorMaterialOpacity(actorMaterialCombiner(false),mode,.3f,1,0)-.3f)<1e-6f);
    mode.H=G_CYC_2CYCLE;assert(std::abs(actorMaterialOpacity(actorMaterialCombiner(true),mode,.7f,1,0)-.7f)<1e-6f);
    puts("Actor alpha PASS: unused primitive mux, environment fade and fog-independent opacity");
}
