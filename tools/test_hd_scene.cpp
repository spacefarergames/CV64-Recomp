#include "common/rt64_hd_scene.h"
#include <cstdio>
#include <algorithm>
#include <cassert>
using namespace hlslpp;
static float4x4 translation(float x,float y,float z){return float4x4(1,0,0,0,0,1,0,0,0,0,1,0,x,y,z,1);}
static float4x4 view(float angle,float x,float y,float z){float c=std::cos(angle),s=std::sin(angle);return float4x4(c,s,0,0,-s,c,0,0,0,0,1,0,x,y,z,1);}
static float4x4 perspective(float aspect){float n=32,f=32000,q=1.7f;return float4x4(q/aspect,0,0,0,0,q,0,0,0,0,-(f+n)/(f-n),-1,0,0,-2*f*n/(f-n),0);}
static float error(float4 a,float3 expected){auto p=a.xyz/a.w;return std::max({std::abs(float(p.x-expected.x)),std::abs(float(p.y-expected.y)),std::abs(float(p.z-expected.z))});}
int main(){
 auto object=mul(view(.2f,0,0,0),translation(50,-20,8));
 auto nativeView=view(.1f,-2,3,-20),renderedView=view(.3f,-4,1,-19);
 float4x4 scale(32,0,0,0,0,32,0,0,0,0,32,0,0,0,0,1);
 auto nativeVP=perspective(4.0f/3),renderedVP=perspective(16.0f/9);
 auto nativeMV=mul(mul(object,nativeView),scale),renderedMV=mul(mul(object,renderedView),scale);
 auto invNativeView=inverse(nativeView),invRenderedView=inverse(renderedView);
 float3 nativeEye=invNativeView[3].xyz,renderedEye=invRenderedView[3].xyz;
 auto nativeRelativeView=nativeView;nativeRelativeView[3]=float4(0,0,0,1);
 auto nativeInverse=inverse(mul(mul(nativeRelativeView,scale),nativeVP));
 auto result=RT64::HD::interpolatedSceneInverse(nativeInverse,nativeVP,renderedVP,nativeMV,renderedMV);
 auto old=mul(mul(inverse(renderedVP),nativeVP),nativeInverse);
 float3 lightWorld(3,4,6),light=lightWorld-nativeEye;
 assert(RT64::HD::makeSceneCameraRelative(result,light));
 float maxError=0,oldError=0;
 for(auto p:{float3(0,0,0),float3(3,4,5),float3(-20,8,3),float3(10,20,-4)}){
  auto clip=mul(float4(p,1),mul(mul(renderedView,scale),renderedVP));
  maxError=std::max(maxError,error(mul(clip,result),p-renderedEye));
  oldError=std::max(oldError,error(mul(clip,old),p-nativeEye));
 }
 std::printf("Scene interpolation: new max error %.6f, projection-only error %.6f\n",maxError,oldError);
 assert(maxError<0.01f && oldError>1.0f);
 assert(float(length(light-(lightWorld-renderedEye)))<0.01f);
 const auto receiver=translation(100,-50,20);
 assert(float(length(RT64::HD::receiverShadowVelocity(float3(3,4,5),float3(3,4,5),receiver)))==0);
 assert(float(length(RT64::HD::receiverShadowVelocity(float3(3.1f,4,5),float3(3,4,5),receiver)-float3(.1f,0,0)))<1e-5f);
 assert(float(length(RT64::HD::receiverShadowVelocity(float3(30,4,5),float3(3,4,5),receiver)))==0);
 assert(float(length(RT64::HD::receiverShadowVelocity(float3(3.1f,4,5.2f),float3(3,4,5),receiver)-float3(.1f,0,0)))<1e-5f);
 auto slope=normalize(float3(0,.5f,1));auto tangent=RT64::HD::receiverShadowVelocity(float3(.2f,.3f,.2f),float3(0,0,0),float4x4::identity(),slope);
 assert(std::abs(float(dot(tangent,slope)))<1e-6f);
 std::puts("Scene lighting PASS: model-view camera interpolation, aspect correction and relative light agree");
}
