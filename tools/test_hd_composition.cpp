#include "common/rt64_hd_composition.h"
#include "common/rt64_hd_actor_binding.h"
#include "common/rt64_hd_planar_shadow.h"
#include "common/rt64_hd_camera_orbit.h"
#include <array>
#include <vector>
#include <cassert>
#include <cstdio>
struct Pair {std::vector<int> projections;unsigned projectionCount;};
struct Sprite {unsigned fbPairIndex,projIndex;};
struct Tile { int id; bool hdModel; };
struct Desc { unsigned callIndex,tileIndex,tileCount; };
struct Call { Desc callDesc; };
struct Projection { std::vector<Call> gameCalls; unsigned gameCallCount; };
struct TilePair { std::vector<Projection> projections; unsigned projectionCount; };
struct Range { unsigned first; };
struct Workload {
    struct { std::vector<Tile> callTiles; std::vector<int> rdpTiles,gpuTiles; } drawData;
    std::vector<TilePair> fbPairs; unsigned fbPairCount,gameCallCount;
    struct { Range callTiles,rdpTiles,gpuTiles; } drawRanges;
};
struct Bind {unsigned mesh;int parent;std::array<float,3> position;};
int main() {
    const std::array<float,3> baseCamera{12,7,-20};
    assert(RT64::HD::orbitCameraVector(baseCamera,0,0)==baseCamera);
    const auto orbitView=RT64::HD::orbitCameraVector(baseCamera,.7f,-.2f);assert(orbitView);
    float originalRadius=0,rotatedRadius=0;for(unsigned i=0;i<3;++i){originalRadius+=baseCamera[i]*baseCamera[i];rotatedRadius+=(*orbitView)[i]*(*orbitView)[i];}assert(std::abs(originalRadius-rotatedRadius)<.001f);
    RT64::HD::CameraOrbit camera;
    for(unsigned i=0;i<20;++i)camera.update(0,0,0x100,1.0f/30,1,17,true);
    assert(camera.targetYaw<-.9f&&camera.mode==17);
    for(unsigned i=0;i<60;++i)camera.update(0,0,0,1.0f/30,1,17,true);
    assert(std::abs(camera.yaw-camera.targetYaw)<.0001f);
    for(unsigned i=0;i<60;++i)camera.update(0,0,0x10,1.0f/30,1,17,true);
    assert(std::abs(camera.yaw)<.0001f);
    camera.update(200,80,0,1.0f/30,1,17,true);
    assert(camera.targetYaw<-.4f);
    for(unsigned i=0;i<90;++i)camera.update(0,0,0,1.0f/30,1,17,true,true);
    assert(std::abs(camera.yaw)<.0001f&&std::abs(camera.pitch)<.0001f);
    camera.update(120,0,0,1.0f/30,1,17,true,true);
    assert(camera.targetYaw<-.2f); // Deliberate look input wins while walking.
    const float heldYaw=camera.targetYaw;
    for(unsigned i=0;i<30;++i)camera.update(0,0,0,1.0f/30,1,17,true,false);
    assert(camera.targetYaw==heldYaw); // Standing still retains the chosen orbit.
    camera.reset();camera.update(0,0,0,1.0f/30,1,17,true);
    camera.update(100,-60,0,1.0f/30,1,17,false);
    assert(camera.targetYaw<0&&camera.targetPitch<0);
    camera.update(0,0,0x100,1.0f/30,1,17,false);
    assert(std::abs(camera.targetYaw+.22f)<1e-6f); // D-pad toggle leaves mouse orbit working.
    camera.update(0,0,0,1.0f/30,1,5,false);
    assert(camera.mode==5&&camera.targetYaw==0&&camera.targetPitch==0);
    for(unsigned i=0;i<120;++i)camera.update(0,0,0,1.0f/30,1,5,false);
    assert(std::abs(camera.yaw)<1e-6f&&std::abs(camera.pitch)<1e-6f);
    for(unsigned i=0;i<10000;++i)camera.update(500,0,0,1.0f/30,1,5,false);
    assert(std::isfinite(camera.yaw)&&std::abs(camera.yaw)<=3.141593f);
    assert(!RT64::HD::orbitCameraVector({0,0,0},0,0));
    const auto unorbited=RT64::HD::undoCameraOrbitVector(*orbitView,.7f,-.2f);assert(unorbited);
    for(unsigned i=0;i<3;++i)assert(std::abs((*unorbited)[i]-baseCamera[i])<1e-5f);
    auto stationary=baseCamera;
    for(unsigned i=0;i<1000;++i){stationary=*RT64::HD::orbitCameraVector(stationary,.7f,-.2f);stationary=*RT64::HD::undoCameraOrbitVector(stationary,.7f,-.2f);}
    for(unsigned i=0;i<3;++i)assert(std::abs(stationary[i]-baseCamera[i])<.002f);
    const std::array<float,3> steepCamera{1,50,2};
    const auto steepYaw=RT64::HD::orbitCameraVector(steepCamera,1.0f,0);assert(steepYaw&&(*steepYaw)[1]==steepCamera[1]);
    const auto steepPitch=RT64::HD::orbitCameraVector(steepCamera,1.0f,.4f);assert(steepPitch&&std::abs((*steepPitch)[1]-steepCamera[1])<.0001f);
    const auto topDown=RT64::HD::orbitCameraVector({0,50,0},1.0f,0);assert(topDown&&(*topDown==std::array<float,3>{0,50,0}));
    const std::array<RT64::HD::ShadowPoint,3> floor{{{0,0,0},{2,0,1},{0,2,0}}};
    assert(std::abs(*RT64::HD::shadowReceiverHeight(floor,1,.5f)-.5f)<1e-6f);
    assert(!RT64::HD::shadowReceiverHeight(floor,2,2)); // Off a ledge must not receive shadow.
    auto shadow=RT64::HD::planarShadowMask({floor},24,-.5f,-.5f,.15f,.15f,1);
    auto overlapped=RT64::HD::planarShadowMask({floor,floor},24,-.5f,-.5f,.15f,.15f,1);
    assert(shadow==overlapped);
    assert(std::any_of(shadow.begin(),shadow.end(),[](float a){return a>0&&a<1;}));
    assert(*std::max_element(shadow.begin(),shadow.end())<=1);
    // Head expression scale/shear must not squash the HD face; preserve its pivot.
    const std::array<float,16> scaledHead{.6f,0,0,0,.2f,1.4f,0,0,0,0,.8f,0,7,9,11,1};
    const std::array<float,3> headPivot{2,4,6};auto rigid=RT64::HD::rigidHeadSkin(scaledHead,headPivot);assert(rigid);
    for(unsigned k=0;k<3;++k){float before=scaledHead[12+k],after=(*rigid)[12+k];for(unsigned a=0;a<3;++a){before+=headPivot[a]*scaledHead[a*4+k];after+=headPivot[a]*(*rigid)[a*4+k];}assert(std::abs(before-after)<1e-5f);}
    for(unsigned row=0;row<3;++row){float length=0;for(unsigned k=0;k<3;++k)length+=(*rigid)[row*4+k]*(*rigid)[row*4+k];assert(std::abs(length-1)<1e-5f);}
    auto invalidHead=scaledHead;invalidHead[0]=0;assert(!RT64::HD::rigidHeadSkin(invalidHead,headPivot));
    // Hip motion and a blinking head's display-list change must not hide the HD model.
    const std::vector<Bind> bind{{10,-1,{0,0,0}},{20,0,{0,100,0}},{30,1,{0,0,0}},{40,2,{40,0,0}},{50,2,{30,0,20}},{60,2,{30,0,-20}}};
    auto pose=bind;pose[1].position={-8,108,2};pose[3].mesh=999;
    assert((RT64::HD::matchActorBones(bind,pose)==std::vector<unsigned>{0,1,2,3,4,5}));
    // Figure allocation may reorder siblings between map loads.
    std::swap(pose[4],pose[5]);
    assert((RT64::HD::matchActorBones(bind,pose)==std::vector<unsigned>{0,1,2,3,5,4}));
    pose[3].parent=0;assert(RT64::HD::matchActorBones(bind,pose).empty());

    // A generated canopy inserted before native HUD must replay tiles in draw order.
    Workload w{};
    w.drawData.callTiles={{10,false},{20,false},{30,true}};
    w.drawData.rdpTiles={100,200,300};
    w.fbPairs={{{{{{{9,0,1}},{{9,2,1}},{{9,1,1}},{{9,0,1}},{{9,0,0}}},5}},1}};
    w.fbPairCount=1;
    w.drawRanges.callTiles.first=w.drawRanges.rdpTiles.first=w.drawRanges.gpuTiles.first=99;
    RT64::HD::orderHDTextureTiles(w);
    assert(w.gameCallCount==5 && w.drawData.callTiles.size()==4);
    assert((w.drawData.rdpTiles==std::vector<int>{100,300,200,100}));
    for(unsigned i=0;i<5;++i)assert(w.fbPairs[0].projections[0].gameCalls[i].callDesc.callIndex==i);
    for(unsigned i=0;i<4;++i)assert(w.fbPairs[0].projections[0].gameCalls[i].callDesc.tileIndex==i);
    assert(w.drawData.callTiles[1].hdModel && w.drawData.callTiles[2].id==20);
    assert(w.drawData.gpuTiles.size()==4 && w.drawRanges.callTiles.first==0 && w.drawRanges.rdpTiles.first==0 && w.drawRanges.gpuTiles.first==0);

    // The later perspective UI must not push grass after an intervening 2D HUD.
    Pair p{{10,20,30,99},4};std::vector<Sprite> sprites{{0,1},{0,2},{1,1}};
    RT64::HD::placeTerrainLayer(p,sprites,0,1,3);
    assert((p.projections==std::vector<int>{10,99,20,30}));
    assert(sprites[0].projIndex==2 && sprites[1].projIndex==3 && sprites[2].projIndex==1);
    // Later native world redraws stay before terrain; all overlay passes follow it.
    p={{10,11,12,20,30,99,88},7};sprites={{0,3},{0,4},{1,3}};
    RT64::HD::placeTerrainLayer(p,sprites,0,3,5);
    assert((p.projections==std::vector<int>{10,11,12,99,88,20,30}));
    assert(sprites[0].projIndex==5 && sprites[1].projIndex==6 && sprites[2].projIndex==3);
    unsigned priority=0,selected=0;
    for(auto pass:std::vector<std::pair<unsigned,unsigned>>{{10,1200},{20,0},{30,24},{40,6}})
        if(RT64::HD::acceptsSceneDepth(pass.second,priority)){priority=pass.second;selected=pass.first;}
    assert(selected==10 && priority==1200);
    // A new frame resets selection, rather than retaining the previous camera.
    priority=0;assert(RT64::HD::acceptsSceneDepth(80,priority));
    assert(!RT64::HD::acceptsSceneDepth(0,0));
    assert(!RT64::HD::acceptsSceneDepth(1200,1200));
    std::puts("Composition PASS: terrain before HUD/UI; sprite references preserved; primary scene depth retained");
}
