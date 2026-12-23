#include "common/rt64_hd_atmosphere.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace hlslpp;
using namespace RT64::HD;
static float4x4 projection(float aspect) {
    return float4x4(1.7f/aspect,0,0,0,0,1.7f,0,0,0,0,-1.002f,-1,0,0,-.2f,0);
}
int main() {
    assert(atmosphereProfile(0,0).strength>0);
    assert(atmosphereProfile(0,-1).suppressed);
    assert(atmosphereProfile(0,-721).daylight==atmosphereProfile(0,720).daylight);
    assert(atmosphereProfile(0,-721).strength==atmosphereProfile(0,720).strength);
    for(unsigned map:{4u,5u,7u,8u,9u,13u,17u,22u,29u,0xffffffffu})assert(atmosphereProfile(map,720).strength==0);
    assert(atmosphereProfile(0,720).daylight==1 && atmosphereProfile(0,0).daylight==0);
    assert(atmosphereProfile(0,1440).daylight==atmosphereProfile(0,0).daylight);
    assert(atmosphereProfile(0,std::numeric_limits<float>::quiet_NaN()).daylight==0);
    float previous=0;
    for(int minutes=300;minutes<480;++minutes){float day=atmosphereProfile(0,float(minutes)).daylight;assert(day>=previous && day-previous<.01f);previous=day;}
    auto inv=inverse(projection(16.f/9));
    auto center=projectAtmosphereSource(inv,float3(0,0,-1));
    assert(center.visibility==1 && std::abs(float(center.uv.x)-.5f)<1e-5f && std::abs(float(center.uv.y)-.5f)<1e-5f);
    assert(projectAtmosphereSource(inv,float3(0,0,1)).visibility==0);
    auto above=projectAtmosphereSource(inv,normalize(float3(.2f,.4f,-1)));
    assert(above.visibility>0 && float(above.uv.y)<.5f && float(above.uv.x)>.5f);
    auto wide=projectAtmosphereSource(inverse(projection(21.f/9)),normalize(float3(.2f,.4f,-1)));
    assert(float(wide.uv.x)<float(above.uv.x) && std::abs(float(wide.uv.y-above.uv.y))<1e-5f);
    auto away=projectAtmosphereSource(inv,normalize(float3(10,0,-1)));
    assert(away.visibility==0);
    std::puts("Atmosphere PASS: outdoor filtering, smooth native clock, invalid clock, camera projection, source rejection and widescreen.");
}
