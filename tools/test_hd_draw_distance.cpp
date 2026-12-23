#include "common/rt64_hd_draw_distance.h"
#include <cassert>
#include <limits>
#include <cstdio>
int main(){using namespace RT64::HD;
 for(float d:{1.f,250.f,2500.f,12000.f}){assert(extendedNativeVisibility(d,true)==d*1.5f);assert(extendedNativeVisibility(d,false)==d);}
 assert(extendedNativeVisibility(25000,true)==30000&&extendedNativeVisibility(40000,true)==40000);
 assert(extendedNativeVisibility(0,true)==0&&extendedNativeVisibility(-1,true)==-1);
 assert(std::isnan(extendedNativeVisibility(std::numeric_limits<float>::quiet_NaN(),true)));
 assert(std::isinf(extendedNativeVisibility(std::numeric_limits<float>::infinity(),true)));
 puts("Draw distance PASS: bounded visibility extension, native/off paths and invalid-value preservation");}
