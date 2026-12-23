#include "common/rt64_hd_shadow_stability.h"
#include <cassert>
#include <cstdio>
using namespace RT64::HD;
static float area(const ShadowFootprint& mesh){float value=0;for(size_t i=0;i<mesh.faces.size();i+=3){auto a=mesh.points[mesh.faces[i]],b=mesh.points[mesh.faces[i+1]],c=mesh.points[mesh.faces[i+2]];value+=std::abs((b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]))*.5f;}return value;}
int main(){
 std::vector<std::array<ShadowPoint,3>> shapes{{{{0,0,0},{8,0,0},{0,8,0}}},{{{8,0,0},{8,8,0},{0,8,0}}}};
 auto signature=stageShadowShapeHash(shapes);std::reverse(shapes.begin(),shapes.end());for(auto& triangle:shapes)std::swap(triangle[0],triangle[2]);assert(stageShadowShapeHash(shapes)==signature);
 for(unsigned passes:{1u,2u}){auto left=seamlessShadowMask(shapes,17,0,0,.375f,passes),right=seamlessShadowMask(shapes,17,6,0,.375f,passes);for(unsigned row=0;row<17;++row)assert(std::abs(left[row*17+16]-right[row*17])<1e-6f);}
 const std::array<ShadowPoint,3> narrow{{{.2f,.2f,0},{1.7f,.3f,0},{.3f,.7f,0}}};auto coverage=planarShadowMask({narrow},3,0,0,1,1,0);std::vector<float> mask(9,1);
 assert(std::none_of(coverage.begin(),coverage.end(),[](float x){return x>0;}));auto clipped=clippedShadowFootprint(mask,coverage,{narrow},3,0,0,1);assert(!clipped.faces.empty());
 float expected=std::abs((narrow[1][0]-narrow[0][0])*(narrow[2][1]-narrow[0][1])-(narrow[1][1]-narrow[0][1])*(narrow[2][0]-narrow[0][0]))*.5f;assert(std::abs(area(clipped)-expected)<1e-5f);
 auto duplicate=clippedShadowFootprint(mask,coverage,{narrow,narrow},3,0,0,1);assert(std::abs(area(duplicate)-expected)<1e-5f);
 auto rectangular=clippedShadowFootprint(mask,std::vector<float>(9,1),shapes,3,0,0,2,1);assert(std::abs(area(rectangular)-8)<1e-5f);
 auto slope=narrow;for(auto& p:slope)p[2]=.2f*p[0]+.1f*p[1];auto bent=clippedShadowFootprint(mask,coverage,{slope},3,0,0,1);
 for(auto index:bent.faces){const auto& point=bent.points[index];assert(std::abs(point[2]-(.2f*point[0]+.1f*point[1]))<1e-5f);}
 assert(shadowTransition(0)==0&&shadowTransition(.25f)==1&&shadowTransition(.1f)>0&&shadowTransition(.1f)<1);
 for(float d:{0.f,5.f,10.f,20.f,38.f,100.f})assert(stableShadowBias(d)>=.008f&&stableShadowBias(d)<=.030f);
 assert(stableShadowBias(30)>stableShadowBias(3));
 puts("Shadow stability PASS: order-independent geometry, seamless tile blur, narrow receiver clipping, duplicate removal and smooth transitions");}
