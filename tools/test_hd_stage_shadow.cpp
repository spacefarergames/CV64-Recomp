#include "common/rt64_hd_stage_shadow.h"
#include <cassert>
#include <cstdio>
int main(){using namespace RT64::HD;
 assert(stageShadowOwner(0)&&stageShadowOwner(6)&&stageShadowOwner(8));
 for(auto owner:{0x70u,0x74u,0xa8u,0xaeu,0x175u,0x129u,0x6b4u})assert(!stageShadowOwner(owner));
 auto ground=projectStageShadow({0,0,2},{0,0,1},0,{.5f,0,-1});assert(ground&&std::abs((*ground)[0]-1)<1e-6f&&std::abs((*ground)[2])<1e-6f);
 auto wall=projectStageShadow({4,0,2},{1,0,0},5,{.5f,0,-1});assert(wall&&std::abs((*wall)[0]-5)<1e-6f&&std::abs((*wall)[2])<1e-6f);
 assert(!projectStageShadow({6,0,2},{1,0,0},5,{.5f,0,-1}));
 assert(!projectStageShadow({0,0,2},{0,1,0},5,{.5f,0,-1}));
 assert(!projectStageShadow({0,0,30},{0,0,1},0,{.5f,0,-1}));
 auto contact=stageContactEdge({{{0,0,0},{4,0,0},{0,0,3}}},{0,0,1},0);assert(contact);
 assert(stageContactCoverage(2,0,*contact)>.99f);
 const float feather=stageContactCoverage(2,.4f,*contact);assert(feather>0&&feather<1);
 assert(stageContactCoverage(2,1,*contact)==0);
 assert(!stageContactEdge({{{0,0,0},{4,0,0},{0,4,0}}},{0,0,1},0));
 assert(!stageContactEdge({{{0,0,1},{4,0,1},{0,0,3}}},{0,0,1},0));
 assert(stageContactEdge({{{0,0,-1},{4,0,1},{0,0,3}}},{0,0,1},0));
 assert(stageContactEdge({{{0,0,.05f},{4,0,.05f},{0,0,3}}},{0,0,1},0));
 std::vector<std::array<ShadowPoint,2>> shape{{{{0,0,0},{4,0,0}}}};
 const auto originalHash=stageShadowShapeHash(shape);shape[0][1][0]+=.00001f;
 assert(stageShadowShapeHash(shape)==originalHash);shape[0][1][0]+=1;
 assert(stageShadowShapeHash(shape)!=originalHash);
 auto mask=planarShadowMask({{{{0,0,0},{4,0,0},{0,4,0}}}},13,-1,-1,.5f,.5f,1);bool soft=false;for(float v:mask){assert(v>=0&&v<=1);soft|=v>0&&v<1;}assert(soft);
 puts("Stage shadows: floor/wall projection, bounded travel, soft coverage and actor/prop exclusion PASS");
}
