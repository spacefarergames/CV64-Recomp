#include "common/rt64_hd_foliage_range.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace RT64::HD;
int main(){
    // Every original non-Forest distance/fade remains unchanged.
    for(int map=1;map<=28;++map)for(bool tree:{false,true})for(int step=0;step<1500;++step){
        float d=step*.1f;
        assert(std::abs(foliageDistanceFade(map,true,tree,0,d)-std::clamp(((tree?70.f:30.f)-d)/(tree?20.f:10.f),0.f,1.f))<1e-6f);
    }
    // Deterministic far grass is sparse and never removes the near field.
    int farRoots=0;
    for(unsigned h=0;h<256;++h){
        assert(foliageDistanceFade(0,false,false,h,15.f)==1.f);
        if(foliageFarDistance(0,false,false,h)>40)++farRoots;
        float previous=1;
        for(int step=0;step<1500;++step){float f=foliageDistanceFade(0,false,false,h,step*.1f);assert(std::isfinite(f)&&f>=0&&f<=previous);previous=f;}
    }
    assert(farRoots==64);
    assert(foliageDistanceFade(0,true,false,0,40.f)==1.f);
    assert(foliageDistanceFade(0,true,true,0,90.f)>0.f);
    assert(foliageDistanceFade(0,true,true,0,110.f)==0.f);
    for(unsigned quality=0;quality<3;++quality)assert(foliageFarBudget(123,quality)<=123);
    assert(canopyCardLOD(0,40,2)==1.f&&canopyCardLOD(0,90,2)==0.f);
    puts("Foliage policy: sparse far tier, monotonic fade, bounded budget and other-level compatibility PASS");
}
