#include <vector>
#include <mutex>
#include <deque>

#include "slot_map.h"

#include "librecomp/helpers.hpp"
#include "librecomp/addresses.hpp"
#include "ultramodern/error_handling.hpp"
#include "recompui/recompui.h"
#include "recomp_data.h"
#include "../patches/object_extension_funcs.h"

struct ExtensionInfo {
    // Either the object's subtype ID, or 0xFFFFFFFF if this is for generic data.
    uint32_t subtype_index;
    // The offset from either the start of the object's extension data (for generic extensions) or from the start of the objects's specific extension data.
    uint32_t data_offset;
};

struct ExtensionData {
    uint32_t object_spawn_index;
    PTR(void) data_addr;
};

using extension_data_map_t = dod::slot_map32<ExtensionData>;

std::mutex extension_mutex;
struct ExtensionContext {
    // The total size of subtype-specific extension data for each subtype. 
    std::vector<uint32_t> data_sizes{};
    // The total size of all generic extension data.
    uint32_t generic_data_size = 0;
    // The registered extensions.
    std::vector<ExtensionInfo> extensions{};
    // The extension data for every object.
    extension_data_map_t extension_data{};
    // The number of objects spawned since the last reset.
    uint32_t spawn_count = 0;
    // Debug counters.
    size_t alloc_count = 0;
    size_t free_count = 0;
};

// The extension contexts for each object type. This must be a deque instead of a vector due to a lack of a copy constructor.
std::deque<ExtensionContext> type_contexts{};
// Whether or not extensions can be registered at this time.
bool can_register = false;

void recomputil::init_extended_object_data(size_t num_types) {
    type_contexts.clear();

    can_register = true;
    // Create a dummy extension so the first extension handle is nonzero, should help catch bugs.
    for (size_t i = 0; i < num_types; i++) {
        type_contexts.emplace_back(ExtensionContext{});
        type_contexts[i].extensions.push_back({});
    }
}

void recomputil::clear_all_object_data(size_t type_index) {
    ExtensionContext& context = type_contexts[type_index];
    std::lock_guard lock{ extension_mutex };
    context.extension_data.reset();
    context.spawn_count = 0;

    assert(context.alloc_count == context.free_count);
    context.alloc_count = 0;
    context.free_count = 0;
}

constexpr uint32_t round_up_16(uint32_t value) {
    return (value + 15) & (~15);
}

extern "C" void recomp_register_object_extension(uint8_t* rdram, recomp_context* ctx) {
    u32 type_index = _arg<0, u32>(rdram, ctx);
    u32 subtype_index = _arg<1, u32>(rdram, ctx);
    u32 size = _arg<2, u32>(rdram, ctx);

    ExtensionContext& context = type_contexts[type_index];

    if (!can_register) {
        recompui::message_box("Fatal error in mod - attempted to register object extension data after objects have been spawned.");
        assert(false);
        ultramodern::error_handling::quick_exit(__FILE__, __LINE__, __FUNCTION__);
    }

    if (context.data_sizes.size() <= subtype_index) {
        context.data_sizes.resize(subtype_index + 1);
    }

    // Increase the object subtype's extension data size by the provided size (rounded up to a multiple of 16).
    uint32_t data_offset = context.data_sizes[subtype_index];
    context.data_sizes[subtype_index] += round_up_16(size);

    // Register the extension.
    uint32_t ret = static_cast<uint32_t>(context.extensions.size());
    context.extensions.emplace_back(ExtensionInfo{.subtype_index = subtype_index, .data_offset = data_offset});

    // printf("Registered object extension data for type %u subtype %u (size 0x%08X, offset 0x%08X)\n", type_index, subtype_index, size, data_offset);

    _return<u32>(ctx, ret);
}

extern "C" void recomp_register_object_extension_generic(uint8_t* rdram, recomp_context* ctx) {
    u32 type_index = _arg<0, u32>(rdram, ctx);
    u32 size = _arg<1, u32>(rdram, ctx);

    ExtensionContext& context = type_contexts[type_index];

    // Increase the generic extension data size by the provided size (rounded up to a multiple of 16).
    uint32_t data_offset = context.generic_data_size;
    context.generic_data_size += round_up_16(size);

    // Register the extension.
    uint32_t ret = static_cast<uint32_t>(context.extensions.size());
    context.extensions.emplace_back(ExtensionInfo{.subtype_index = 0xFFFFFFFFU, .data_offset = data_offset});

    // printf("Registered generic object extension data for type %u (size 0x%08X, offset 0x%08X)\n", type_index, size, data_offset);
    _return<u32>(ctx, ret);
}

extern "C" void recomp_clear_all_object_data(uint8_t* rdram, recomp_context* ctx) {
    u32 type_index = _arg<0, u32>(rdram, ctx);
    recomputil::clear_all_object_data(type_index);
}

extern "C" void recomp_create_object_data(uint8_t* rdram, recomp_context* ctx) {
    u32 type_index = _arg<0, u32>(rdram, ctx);
    u32 subtype_index = _arg<1, u32>(rdram, ctx);

    ExtensionContext& context = type_contexts[type_index];

    std::lock_guard lock{ extension_mutex };

    can_register = false;

    // Determine the number of bytes to allocate based on the subtype's extensions and the generic extensions.
    u32 alloc_size = context.generic_data_size;
    [[maybe_unused]] u32 subtype_data_size = 0; 

    if (subtype_index < context.data_sizes.size()) {
        subtype_data_size = context.data_sizes[subtype_index];
        alloc_size += subtype_data_size;
    }

    // Allocate the extension data if it's of nonzero size.
    PTR(void) data_ptr = NULLPTR;
    if (alloc_size != 0) {
        void* data = recomp::alloc(rdram, alloc_size);
        context.alloc_count++;
        data_ptr = reinterpret_cast<uint8_t*>(data) - rdram + 0xFFFFFFFF80000000U;
        // Zero the allocated memory.
        // A memset should be fine here since this data is aligned, but use a byteswapped loop just to be safe.
        for (size_t i = 0; i < alloc_size; i++) {
            MEM_B(i, data_ptr) = 0;
        }
    }

    // Add the object's data to the type's data slotmap.
    u32 spawn_index = context.spawn_count++;
    dod::slot_map_key32<ExtensionData> key = context.extension_data.emplace(ExtensionData{.object_spawn_index = spawn_index, .data_addr = data_ptr});

    // printf("Allocated object data: type %u address 0x%08X with 0x%08X bytes total (0x%08X bytes generic and 0x%08X bytes specific), handle 0x%08X, spawn index %d\n",
    //     type_index, data_ptr, alloc_size, generic_data_size, type_data_size, key.raw, spawn_index);

    _return<u32>(ctx, key.raw);
}

extern "C" void recomp_destroy_object_data(uint8_t* rdram, recomp_context* ctx) {
    u32 type_index = _arg<0, u32>(rdram, ctx);
    u32 object_handle = _arg<1, u32>(rdram, ctx);
    ExtensionContext& context = type_contexts[type_index];

    std::lock_guard lock{ extension_mutex };

    extension_data_map_t::key object_key{object_handle};

    ExtensionData* data = context.extension_data.get(object_key);
    if (data != nullptr) {
        // printf("Freeing object data: address 0x%08X handle 0x%08X\n", data->data_addr, object_handle);
        if (data->data_addr != NULLPTR) {
            recomp::free(rdram, TO_PTR(void, data->data_addr));
            context.free_count++;
        }
        context.extension_data.erase(extension_data_map_t::key{object_handle});
    }
    else {
        // Not an irrecoverable error, but catch it in debug mode with an assert to help find bugs.
        // *(volatile int*)object_handle = 0;
        assert(false);
    }
}

extern "C" void recomp_get_object_data(uint8_t* rdram, recomp_context* ctx) {
    u32 type_index = _arg<0, u32>(rdram, ctx);
    u32 subtype_index = _arg<1, u32>(rdram, ctx);
    u32 object_handle = _arg<2, u32>(rdram, ctx);
    u32 extension_handle = _arg<3, u32>(rdram, ctx);

    ExtensionContext& context = type_contexts[type_index];
    std::lock_guard lock{ extension_mutex };

    // Check if the extension handle is valid.
    if (extension_handle == 0 || extension_handle >= context.extensions.size()) {
        _return<PTR(void)>(ctx, NULLPTR);
        return;
    }

    ExtensionInfo& extension = context.extensions[extension_handle];
    bool generic_extension = extension.subtype_index == 0xFFFFFFFFU;

    // Check if the extension is generic or for the provided subtype.
    if (!generic_extension && extension.subtype_index != subtype_index) {
        _return<PTR(void)>(ctx, NULLPTR);
        return;
    }

    extension_data_map_t::key object_key{object_handle};
    ExtensionData* data = context.extension_data.get(object_key);

    // Check if object handle is valid.
    if (data == nullptr) {
        _return<PTR(void)>(ctx, NULLPTR);
        return;
    }

    // Calculate the address for this specific extension's data.
    PTR(void) base_address = data->data_addr;
    u32 offset = extension.data_offset;
    // Specific object data is after generic object data, so increase the offset by the total generic object data if this isn't generic data.
    if (!generic_extension) {
        offset += context.generic_data_size;
    }

    PTR(void) ret = base_address + offset;
    _return<PTR(void)>(ctx, ret);
}

extern "C" void recomp_get_object_spawn_index(uint8_t* rdram, recomp_context* ctx) {
    u32 type_index = _arg<0, u32>(rdram, ctx);
    u32 object_handle = _arg<1, u32>(rdram, ctx);
    ExtensionContext& context = type_contexts[type_index];

    std::lock_guard lock{ extension_mutex };


    extension_data_map_t::key object_key{object_handle};
    ExtensionData* data = context.extension_data.get(object_key);

    // Check if object handle is valid.
    if (data == nullptr) {
        _return<u32>(ctx, 0xFFFFFFFFU);
        return;
    }

    _return<u32>(ctx, data->object_spawn_index);
}


#include "common/rt64_hd_effects.h"
#include <cmath>
#include <bit>
extern "C" void cv64_hd_camera(uint8_t* rdram, recomp_context* ctx) {
    const auto address=uint32_t(ctx->r4), player=uint32_t(ctx->r5);
    const auto valid=[](uint32_t a,unsigned size){a&=0x1fffffff;return a>0 && a+size<=0x1000000;};
    if(!valid(address,64)||!valid(player,12)){std::lock_guard lock(RT64::HD::cameraMutex);RT64::HD::cameras.clear();RT64::HD::gameplay=false;return;}
    float m[16];
    for(unsigned k=0;k<16;++k) {
        const int32_t integer=MEM_H(int32_t(k*2),int32_t(address));
        const uint32_t fraction=MEM_HU(int32_t(32+k*2),int32_t(address));
        m[k]=float(integer)+float(fraction)/65536.0f;
    }
    // Native CV64 is Y-up; details use a right-handed Z-up meter space.
    constexpr float unit=RT64::HD::SceneUnitsPerMeter;
    RT64::HD::Camera camera;
    for(unsigned c=0;c<4;++c) {
        camera.view[c]=m[c];camera.view[4+c]=-m[8+c];camera.view[8+c]=m[4+c];
        camera.view[12+c]=m[12+c]/unit;
    }
    camera.view[15]=1;
    camera.player={std::bit_cast<float>(uint32_t(MEM_W(0,int32_t(player))))/unit,-std::bit_cast<float>(uint32_t(MEM_W(8,int32_t(player))))/unit,std::bit_cast<float>(uint32_t(MEM_W(4,int32_t(player))))/unit};
    camera.map=uint32_t(ctx->r6);
    camera.minutes=float(int32_t(ctx->r7));
    if(std::getenv("CV64_HD_DIAGNOSTICS")){
        static thread_local bool paused=false;const bool now=camera.minutes<0;
        if(now&&!paused)fprintf(stderr,"HD atmosphere: native menu/dialogue suppressed\n");paused=now;
    }
    camera.playing=true;
    for(float v:camera.player)camera.playing=camera.playing&&std::isfinite(v);
    RT64::HD::publishCamera(address&0xffffff,camera);
    RT64::HD::gameplay=camera.playing;
}


#include "common/rt64_hd_carrie_pose.h"
#include <json/json.hpp>
#include <set>
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <filesystem>
extern "C" void cv64_hd_carrie_pose(uint8_t* rdram,recomp_context* ctx) {
    using namespace RT64::HD;
    const uint32_t root=uint32_t(ctx->r4),base=uint32_t(ctx->r5),character=uint32_t(ctx->r6)&0xfffu,out=uint32_t(ctx->r7);
    const auto valid=[](uint32_t a,unsigned size){a&=0x1fffffff;return a>0&&uint64_t(a)+size<=0x1000000;};
    const auto word=[&](uint32_t a){return uint32_t(MEM_W(0,int32_t(a)));};
    const auto number=[&](uint32_t a){return std::bit_cast<float>(word(a));};
    static uint32_t activeRoot=0;static unsigned serial=0;static std::shared_ptr<const CarrieRig> active;
    if(!valid(out,68))return;MEM_H(0,int32_t(out))=0;MEM_H(2,int32_t(out))=0;
    if((character!=0x70&&character!=0x71&&character!=0x74&&character!=0x75)||(!(character<0x74?reinhardtModel.load():carrieModel.load())&&!std::getenv("CV64_MODEL_RESEARCH"))||!valid(root,0xa8)||!valid(base,512*0xa8)||root<base||(root-base)%0xa8){activeRoot=0;active.reset();return;}
    if(active&&root==activeRoot)for(const auto& bone:active->bones) {
        const uint32_t node=base+bone.figure*0xa8;
        if((bone.parent<0&&word(node+0x34)!=bone.mesh)||(bone.parent>=0&&word(node+0x10)!=base+active->bones[bone.parent].figure*0xa8)){active.reset();activeRoot=0;break;}
    }
    if(root!=activeRoot||!active||active->character!=character){
        auto rig=std::make_shared<CarrieRig>();rig->root=root;rig->rootFigure=(root-base)/0xa8;rig->character=character;
        std::vector<uint32_t> nodes;
        for(unsigned i=0;i<512;++i){uint32_t node=base+i*0xa8,parent=node;bool belongs=false;
            for(unsigned depth=0;depth<32;++depth){if(parent==root){belongs=true;break;}if(parent<base||parent>=base+512*0xa8||(parent-base)%0xa8)break;parent=word(parent+0x10);}
            if(belongs&&nodes.size()<32){const auto type=uint16_t(MEM_HU(0,int32_t(node)));if(node==root||(type&0x304c))nodes.push_back(node);
                // USA 1.0 costume resources, identified by mesh rather than pool slot.
                // The HD dress already covers the blue native overskirt; keep the
                // separately animated native hand and waist ribbons double-sided.
                if(character>=0x74)switch(word(node+0x34)){
                    case 0x060072d0:rig->replacedClothFigures.push_back(i);break;
                    case 0x06006a28:case 0x06006ae8:case 0x06006d20:case 0x06006de0:
                    case 0x060073c0:case 0x06007460:rig->tasselFigures.push_back(i);break;
                }
            }
        }
        // Reinhardt's held weapon and dynamic scarf are not body skin bones.
        // Keep their native geometry and articulation rather than hiding them.
        if(character<0x74&&nodes.size()==18)nodes.erase(nodes.begin()+10,nodes.begin()+12);
        if(nodes.size()!=16)return;
        for(auto node:nodes){CarrieBone bone;bone.figure=(node-base)/0xa8;bone.mesh=word(node+0x34);uint32_t parent=word(node+0x10);auto found=std::find(nodes.begin(),nodes.end(),parent);if(found!=nodes.end())bone.parent=int(found-nodes.begin());
            for(unsigned k=0;k<3;++k){bone.position[k]=node==root?0:number(node+0x40+k*4);bone.scale[k]=number(node+0x58+k*4);if(!std::isfinite(bone.position[k])||!std::isfinite(bone.scale[k])||std::abs(bone.scale[k])<1e-7f||std::abs(bone.scale[k])>1000)return;}
            rig->bones.push_back(bone);
        }
        rig->generation=serial=serial%127+1;active=rig;activeRoot=root;
        {std::lock_guard lock(carrieRigMutex);carrieRigs.push_back(rig);while(carrieRigs.size()>8)carrieRigs.pop_front();}
        if(const char* directory=std::getenv("CV64_MODEL_RESEARCH")){try{std::filesystem::create_directories(directory);nlohmann::json j;j["generation"]=rig->generation;j["rootFigure"]=rig->rootFigure;j["character"]=character;j["bones"]=nlohmann::json::array();for(const auto& b:rig->bones)j["bones"].push_back({{"figure",b.figure},{"parent",b.parent},{"mesh",b.mesh},{"position",b.position},{"scale",b.scale}});j["attachments"]=nlohmann::json::array();for(unsigned i=0;i<512;++i){uint32_t node=base+i*0xa8,parent=node;bool belongs=false;for(unsigned depth=0;depth<32;++depth){if(parent==root){belongs=true;break;}if(parent<base||parent>=base+512*0xa8||(parent-base)%0xa8)break;parent=word(parent+0x10);}if(belongs&&std::find(nodes.begin(),nodes.end(),node)==nodes.end())j["attachments"].push_back({{"figure",i},{"mesh",word(node+0x34)},{"type",uint16_t(MEM_HU(0,int32_t(node)))},{"parent",(word(node+0x10)-base)/0xa8}});}std::ofstream(std::filesystem::path(directory)/("rig-"+std::to_string(rig->generation)+".json"))<<j.dump(2);}catch(...){} }
        fprintf(stderr,"CV64 Carrie rig: %zu native transform nodes, generation %u\n",rig->bones.size(),rig->generation);
    }
    MEM_H(0,int32_t(out))=active->generation;MEM_H(2,int32_t(out))=active->bones.size();for(unsigned i=0;i<active->bones.size();++i)MEM_H(int32_t(4+i*2),int32_t(out))=active->bones[i].figure;
}

static int cv64FixtureMap=-1,cv64FixtureSpawn=0;static bool cv64FixtureReady=false;
// Opt-in native scene sweep; never used by normal gameplay or release defaults.
extern "C" void cv64_hd_test_scene(uint8_t* rdram,recomp_context* ctx) {
    _return<u32>(ctx,0);
    const char* fixture=std::getenv("CV64_HD_TEST_SCENES");
    if(!fixture||!*fixture||!std::filesystem::exists("portable.txt"))return;
    const int state=int32_t(ctx->r4);const uint32_t out=uint32_t(ctx->r5);
    if((out&0x1fffffff)+16>0x1000000||(state!=2&&((state!=1&&state!=4&&state!=6)||!std::getenv("CV64_HD_TEST_DIRECT"))))return;
    static auto start=std::chrono::steady_clock::now();
    struct Step {int second,map,spawn,hd,character;};
    static const auto steps=[&]{std::vector<Step> v;std::ifstream file(fixture);Step q;while(file>>q.second>>q.map>>q.spawn>>q.hd>>q.character)if(q.second>=0&&q.map>=0&&q.map<=28&&q.spawn>=0&&q.spawn<=32)v.push_back(q);return v;}();
    static size_t next=0;
    if(next>=steps.size())return;
    const auto elapsed=std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now()-start).count();
    if(elapsed<steps[next].second)return;
    const auto step=steps[next++];
    cv64FixtureMap=step.map;cv64FixtureSpawn=step.spawn;cv64FixtureReady=false;
    RT64::HD::carrieModel=step.hd!=0;RT64::HD::reinhardtModel=step.hd!=0;
    MEM_W(0,int32_t(out))=step.map;MEM_W(4,int32_t(out))=step.spawn;MEM_W(8,int32_t(out))=step.character;
    MEM_W(12,int32_t(out))=(std::getenv("CV64_HD_TEST_SKELETONS")?1:0)|(std::getenv("CV64_HD_TEST_NEAR_SKELETON")?2:0)|(std::getenv("CV64_HD_TEST_COMBAT_SKELETON")?4:0)|(std::getenv("CV64_HD_TEST_FADE")?8:0)|(std::getenv("CV64_HD_TEST_UI")?32:0)|(std::getenv("CV64_HD_TEST_NIGHT")?64:0)|(std::getenv("CV64_HD_TEST_INTRO")?128:0)|(std::getenv("CV64_HD_TEST_CREDITS")?256:0)|(std::getenv("CV64_HD_TEST_APE_PHASES")?512:0);
    fprintf(stderr,"CV64 scene test: map=%d spawn=%d HD=%d second=%lld\n",step.map,step.spawn,step.hd,(long long)elapsed);
    _return<u32>(ctx,1);
}

#include "common/rt64_hd_actor_scene.h"
#include "common/rt64_hd_skeleton_pose.h"
extern "C" void cv64_hd_actor_scene(uint8_t* rdram,recomp_context* ctx) {
    using namespace RT64::HD;
    const uint32_t output=uint32_t(ctx->r7);
    if((output&0x1fffffff)+36<=0x1000000){MEM_H(0,int32_t(output))=0;MEM_H(2,int32_t(output))=0;}
    if(!actorShadows.load()&&!skeletonModel.load()&&!skeletonApeModel.load()&&!malusModel.load()&&!std::getenv("CV64_MODEL_RESEARCH"))return;
    const uint32_t base=uint32_t(ctx->r4),objects=uint32_t(ctx->r5);
    const auto valid=[](uint32_t a,unsigned size){a&=0x1fffffff;return a>0&&uint64_t(a)+size<=0x1000000;};
    if(!valid(base,512*0xa8)||!valid(objects,384*0x74))return;
    const auto word=[&](uint32_t a){return uint32_t(MEM_W(0,int32_t(a)));};
    auto scene=std::make_shared<ActorScene>();
    std::array<uint16_t,512> rootOwners{};std::array<uint32_t,512> rootObjects{};
    for(unsigned i=0;i<384;++i){const uint32_t object=objects+i*0x74;unsigned owner=uint16_t(MEM_HU(0,int32_t(object)))&0xfff;if(!shadowActorOwner(owner))continue;
        const uint32_t root=word(object+0x24);if(root>=base&&root<base+512*0xa8&&(root-base)%0xa8==0){rootOwners[(root-base)/0xa8]=owner;rootObjects[(root-base)/0xa8]=object;}
    }
    for(unsigned i=0;i<512;++i){uint32_t node=base+i*0xa8;
        for(unsigned depth=0;depth<32;++depth){if(node<base||node>=base+512*0xa8||(node-base)%0xa8)break;const unsigned root=(node-base)/0xa8;
            if(rootOwners[root]){scene->roots[i]=int16_t(root);scene->owners[i]=rootOwners[root];break;}const uint32_t parent=word(node+0x10);if(!parent||parent==node)break;node=parent;}
    }
    const uint32_t poseMatrices=uint32_t(ctx->r6);
    if((skeletonModel.load()||skeletonApeModel.load()||malusModel.load())&&valid(poseMatrices,512*64)&&valid(output,36)){
        static unsigned sequence=0,actorSerial=0;static uint64_t tick=0;
        struct Identity {uint64_t seen=0;unsigned serial=0,owner=0;std::vector<SkeletonBone> completeBones;std::vector<unsigned> costumeFigures;};static std::map<unsigned,Identity> identities;
        ++tick;auto frame=std::make_shared<SkeletonFrame>();frame->generation=sequence=sequence%127+1;
        for(unsigned root=0;root<512&&frame->actors.size()<16;++root)if((rootOwners[root]==0xa8&&skeletonModel.load())||(rootOwners[root]==0xae&&skeletonApeModel.load())||((rootOwners[root]==0x92||rootOwners[root]==0xaf)&&malusModel.load())){
            SkeletonActor actor;actor.root=root;actor.owner=rootOwners[root];auto& identity=identities[root];if(!identity.serial||identity.seen+1!=tick||identity.owner!=actor.owner){identity.serial=actorSerial=actorSerial%2047+1;identity.completeBones.clear();identity.costumeFigures.clear();}identity.owner=actor.owner;identity.seen=tick;actor.serial=identity.serial;
            const bool boneEnemy=actor.owner==0xa8||actor.owner==0xae;
            const uint32_t weaponMesh=actor.owner==0xae?0x06004b08u:0x06003c38u;
            std::vector<unsigned> figures;for(unsigned i=0;i<512;++i)if(scene->roots[i]==int(root)&&((boneEnemy&&word(base+i*0xa8+0x34)!=weaponMesh)||(!boneEnemy&&(i==root||!(MEM_HU(0,int32_t(base+i*0xa8))&0x20)))))figures.push_back(i);
            // Opening Malus has a CPU-animated native costume overlay (sleeves/coat), not an instrument.
            if(actor.owner==0xaf){
                // Cloth display lists become dynamic RAM pointers after initialization.
                // Remember the identified native attachment for this actor lifetime.
                for(unsigned i=0;i<512;++i)if(scene->roots[i]==int(root)&&(word(base+i*0xa8+0x34)&0xbfffffffu)==0x06007bf0u&&std::find(identity.costumeFigures.begin(),identity.costumeFigures.end(),i)==identity.costumeFigures.end())identity.costumeFigures.push_back(i);
                for(unsigned i:identity.costumeFigures)if(scene->roots[i]==int(root)&&(MEM_HU(0,int32_t(base+i*0xa8))&0x20))actor.costumeFigures.push_back(i);
            }
            const bool complete=figures.size()==(boneEnemy?17u:16u);
            if(!complete){
                if(!boneEnemy||identity.completeBones.size()!=17)continue;
                actor.bones=identity.completeBones;
                for(auto& bone:actor.bones){const auto node=base+bone.figure*0xa8;const auto mesh=word(node+0x34);bone.valid=scene->roots[bone.figure]==int(root)&&MEM_HU(0,int32_t(node))!=0&&((mesh^bone.mesh)&0xbfffffffu)==0;}
            }
            if(complete)for(unsigned i:figures){SkeletonBone bone;const uint32_t node=base+i*0xa8;bone.figure=i;bone.mesh=word(node+0x34);bone.hidden=(MEM_HU(0,int32_t(node))&0x8000)!=0;const unsigned parentFigure=(word(node+0x10)-base)/0xa8;auto parent=std::find(figures.begin(),figures.end(),parentFigure);bone.parent=parent==figures.end()?-1:int(parent-figures.begin());
                for(unsigned k=0;k<3;++k){bone.position[k]=std::bit_cast<float>(word(node+0x40+k*4));bone.scale[k]=std::bit_cast<float>(word(node+0x58+k*4));}
                for(unsigned k=0;k<16;++k)bone.world[k]=float(MEM_H(int32_t(i*64+k*2),int32_t(poseMatrices)))+float(MEM_HU(int32_t(i*64+32+k*2),int32_t(poseMatrices)))/65536.0f;
                actor.bones.push_back(bone);
            }
            if(complete)identity.completeBones=actor.bones;
            frame->actors.push_back(std::move(actor));
        }
        if(!frame->actors.empty()){
            MEM_H(0,int32_t(output))=frame->generation;MEM_H(2,int32_t(output))=frame->actors.size();for(unsigned i=0;i<frame->actors.size();++i)MEM_H(int32_t(4+i*2),int32_t(output))=frame->actors[i].root;
            std::lock_guard lock(skeletonFrameMutex);skeletonFrames.push_back(frame);while(skeletonFrames.size()>64)skeletonFrames.pop_front();
        }
    }
    if(const char* directory=std::getenv("CV64_MODEL_RESEARCH")){
        static uint64_t lastIntro=0;
        if(steadyMs()-lastIntro>5000){lastIntro=steadyMs();nlohmann::json nodes=nlohmann::json::array();
            for(unsigned i=0;i<512;++i){auto node=base+i*0xa8;auto type=MEM_HU(0,int32_t(node));if(!type||!(type&0x2044))continue;nodes.push_back({{"figure",i},{"type",type},{"mesh",word(node+0x34)},{"asset",word(node+0x3c)},{"parent",(word(node+0x10)-base)/0xa8},{"position",{std::bit_cast<float>(word(node+0x40)),std::bit_cast<float>(word(node+0x44)),std::bit_cast<float>(word(node+0x48))}}});}
            try{std::filesystem::create_directories(directory);std::ofstream(std::filesystem::path(directory)/("intro-figures-"+std::to_string(lastIntro)+".json"))<<nodes.dump(2);}catch(...){}
        }
        static std::map<unsigned,uint64_t> captured;
        const auto captureTime=steadyMs();
        const uint32_t matrices=uint32_t(ctx->r6);
        if(valid(matrices,512*64))for(unsigned root=0;root<512;++root)if((rootOwners[root]==0xa8||rootOwners[root]==0x92||rootOwners[root]==0xaf||(rootOwners[root]&&std::getenv("CV64_MODEL_RESEARCH_ALL_ACTORS")))&&captureTime-captured[root]>uint64_t(std::getenv("CV64_HD_POSE_INTERVAL_MS")?std::max(50,std::atoi(std::getenv("CV64_HD_POSE_INTERVAL_MS"))):3000)){
            try{
                captured[root]=captureTime;
                nlohmann::json j;const auto object=rootObjects[root];j["objectFlags"]=uint16_t(MEM_HU(2,int32_t(object)));j["objectState"]=nlohmann::json::array();for(unsigned k=0;k<3;++k)j["objectState"].push_back(uint16_t(MEM_HU(int32_t(8+k*2),int32_t(object))));j["rootFlags"]=uint16_t(MEM_HU(2,int32_t(base+root*0xa8)));j["collisionPointers"]={word(object+0x34),word(object+0x38)};const auto work=word(object+0x28);if(valid(work,0x8a))j["workFlags"]=uint16_t(MEM_HU(0x88,int32_t(work)));const auto config=word(object+0x70);if(valid(config,16))j["configVariables"]={uint16_t(MEM_HU(8,int32_t(config))),uint16_t(MEM_HU(10,int32_t(config))),uint16_t(MEM_HU(12,int32_t(config)))};j["character"]=rootOwners[root];j["rootFigure"]=root;j["bones"]=nlohmann::json::array();
                std::vector<unsigned> figures;for(unsigned i=0;i<512;++i)if(scene->roots[i]==int(root))figures.push_back(i);
                for(unsigned i:figures){const uint32_t node=base+i*0xa8;const unsigned parentFigure=(word(node+0x10)-base)/0xa8;auto parent=std::find(figures.begin(),figures.end(),parentFigure);std::array<float,16> matrix{};for(unsigned k=0;k<16;++k)matrix[k]=float(MEM_H(int32_t(i*64+k*2),int32_t(matrices)))+float(MEM_HU(int32_t(i*64+32+k*2),int32_t(matrices)))/65536.0f;std::array<float,3> position{},scale{};for(unsigned k=0;k<3;++k){position[k]=std::bit_cast<float>(word(node+0x40+k*4));scale[k]=std::bit_cast<float>(word(node+0x58+k*4));}j["bones"].push_back({{"figure",i},{"parent",parent==figures.end()?-1:int(parent-figures.begin())},{"mesh",word(node+0x34)},{"type",uint16_t(MEM_HU(0,int32_t(node)))},{"position",position},{"scale",scale},{"world",matrix}});}
                std::filesystem::create_directories(directory);std::ofstream(std::filesystem::path(directory)/(std::string(rootOwners[root]==0xa8?"skeleton-":"malus-")+std::to_string(root)+"-"+std::to_string(captureTime)+".json"))<<j.dump(2);
            }catch(...){}
        }
    }
    {std::lock_guard lock(actorSceneMutex);actorScene=std::move(scene);}
}

#include "common/rt64_hd_camera_orbit.h"
#include "recompinput/recompinput.h"
struct CV64CameraInputContext {uint32_t state=0,frame=0,buttons=0,flags=0;};
static thread_local CV64CameraInputContext cv64CameraInput;
static std::atomic<bool> cv64CameraForwardInput{false};
extern "C" void cv64_hd_set_camera_movement(float x,float y){cv64CameraForwardInput=y>.15f&&y*2>=std::abs(x);}
static std::atomic<bool> cv64FixtureGameplay{false};
extern "C" bool cv64_hd_fixture_gameplay_active(){return cv64FixtureGameplay.load();}
struct CV64CameraOrbitState {
    RT64::HD::CameraOrbit orbit;
    uint32_t data=0,frame=~0u;
    bool applied=false,prepared=false;
    std::array<float,3> actual{},focus{};
    float yaw=0,pitch=0;
    std::chrono::steady_clock::time_point previous=std::chrono::steady_clock::now();
};
static thread_local CV64CameraOrbitState cv64CameraOrbit;
static bool cv64_camera_valid(uint32_t a,unsigned size){a&=0x1fffffff;return a>0&&uint64_t(a)+size<=0x1000000;}
static std::array<float,3> cv64_camera_read(uint8_t* rdram,uint32_t data,unsigned offset){std::array<float,3> v;for(unsigned i=0;i<3;++i)v[i]=std::bit_cast<float>(uint32_t(MEM_W(int32_t(offset+i*4),int32_t(data))));return v;}
static void cv64_camera_write(uint8_t* rdram,uint32_t data,unsigned offset,const std::array<float,3>& v){for(unsigned i=0;i<3;++i)MEM_W(int32_t(offset+i*4),int32_t(data))=std::bit_cast<uint32_t>(v[i]);}
extern "C" void cv64_hd_input_context(uint8_t* rdram,recomp_context* ctx) {
    cv64CameraInput={uint32_t(ctx->r4),uint32_t(ctx->r5),uint32_t(ctx->r6),uint32_t(ctx->r7)};
    if(cv64CameraForwardInput.load())cv64CameraInput.flags|=8;
    cv64FixtureGameplay=cv64CameraInput.state==2;
    if(cv64FixtureMap>=0&&!cv64FixtureReady&&(cv64CameraInput.flags&1)&&cv64CameraInput.state==2){
        cv64FixtureReady=true;fprintf(stderr,"CV64 scene ready: map=%d spawn=%d nativeFrame=%u\n",cv64FixtureMap,cv64FixtureSpawn,cv64CameraInput.frame);
    }
    const bool active=cv64CameraInput.state==2&&(cv64CameraInput.flags&1)&&!(cv64CameraInput.flags&6);
    // Internal controller fixtures must never capture the user's desktop cursor.
    if(!active||!RT64::HD::mouseCamera.load()||std::getenv("CV64_HD_TEST_INPUT"))recompinput::set_mouse_capture_enabled(false);
    if(!active){float x,y;recompinput::consume_camera_mouse_deltas(&x,&y);}
    if(cv64CameraInput.state!=2||!(cv64CameraInput.flags&1))cv64CameraOrbit={};
}
extern "C" void cv64_modern_camera_begin(uint8_t* rdram,recomp_context* ctx) {
    const uint32_t data=uint32_t(ctx->r16);if(!cv64_camera_valid(data,0x9c))return;
    auto& state=cv64CameraOrbit;state.prepared=false;
    if(state.data!=data){state={};state.data=data;}
    const auto actual=cv64_camera_read(rdram,data,0x18);
    if(state.applied){
        std::array<float,3> relative;for(unsigned i=0;i<3;++i)relative[i]=actual[i]-state.focus[i];
        if(auto base=RT64::HD::undoCameraOrbitVector(relative,state.yaw,state.pitch)){
            for(unsigned i=0;i<3;++i)(*base)[i]+=state.focus[i];
            cv64_camera_write(rdram,data,0x18,*base);
        }
    }
    state.actual=actual;state.applied=false;state.prepared=true;
}
extern "C" void cv64_modern_camera_before_collision(uint8_t* rdram,recomp_context* ctx) {
    using namespace RT64::HD;
    const uint32_t manager=uint32_t(ctx->r4);
    if(!cv64_camera_valid(manager,0x74))return;const uint32_t data=uint32_t(MEM_W(0x34,int32_t(manager)));if(!cv64_camera_valid(data,0x9c))return;
    auto& state=cv64CameraOrbit;auto& orbit=state.orbit;
    const auto now=std::chrono::steady_clock::now();const unsigned mode=uint32_t(MEM_W(4,int32_t(data)));
    const bool eligible=cv64CameraInput.state==2&&(cv64CameraInput.flags&1)&&!(cv64CameraInput.flags&6)&&MEM_W(0,int32_t(data))==0;
    recompinput::set_mouse_capture_enabled(eligible&&mouseCamera.load()&&!std::getenv("CV64_HD_TEST_INPUT"));
    if(!eligible||(!mouseCamera.load()&&!dpadCamera.load())){if(std::getenv("CV64_HD_DIAGNOSTICS")&&(std::abs(orbit.yaw)+std::abs(orbit.pitch)>.001f))fprintf(stderr,"HD camera orbit suspended: game=%u flags=%u cameraState=%u mode=%u\n",cv64CameraInput.state,cv64CameraInput.flags,uint32_t(MEM_W(0,int32_t(data))),mode);orbit.reset();state.frame=~0u;state.previous=now;state.prepared=false;return;}
    if(state.frame!=cv64CameraInput.frame){
        const float dt=std::chrono::duration<float>(now-state.previous).count();float x=0,y=0;recompinput::consume_camera_mouse_deltas(&x,&y);
        const bool acceptsInput=!recompinput::game_input_disabled()||std::getenv("CV64_HD_TEST_INPUT");
        if(dt>1.0f)x=y=0;if(!mouseCamera.load()||!acceptsInput)x=y=0;
        if(acceptsInput)orbit.update(x,y,cv64CameraInput.buttons,std::min(dt,.05f),.2f+cameraOrbitSpeed.load()*1.6f,mode,dpadCamera.load(),(cv64CameraInput.flags&8)!=0);
        state.previous=now;state.frame=cv64CameraInput.frame;
    }
    const auto position=cv64_camera_read(rdram,data,0x18),focus=cv64_camera_read(rdram,data,0x24),step=cv64_camera_read(rdram,data,0x48);
    std::array<float,3> relative;for(unsigned i=0;i<3;++i)relative[i]=position[i]+step[i]-focus[i];
    const auto rotated=orbitCameraVector(relative,orbit.yaw,orbit.pitch);if(!rotated)return;
    // Collision receives the real previous position and the movement to the
    // orbited candidate. Its native movement limit and obstruction checks remain.
    const auto actual=state.prepared&&state.data==data?state.actual:position;
    if(std::abs(orbit.yaw)+std::abs(orbit.pitch)<1e-7f&&actual==position){state.prepared=false;return;}
    std::array<float,3> movement;for(unsigned i=0;i<3;++i)movement[i]=focus[i]+(*rotated)[i]-actual[i];
    cv64_camera_write(rdram,data,0x18,actual);cv64_camera_write(rdram,data,0x48,movement);
    const float radius=std::sqrt(relative[0]*relative[0]+relative[1]*relative[1]+relative[2]*relative[2]);
    state.data=data;state.focus=focus;state.yaw=orbit.yaw;
    state.pitch=std::asin(std::clamp((*rotated)[1]/radius,-1.0f,1.0f))-std::asin(std::clamp(relative[1]/radius,-1.0f,1.0f));
    state.applied=true;state.prepared=false;
    static float last=0;const float t=seconds();if(std::getenv("CV64_HD_DIAGNOSTICS")&&t-last>1){fprintf(stderr,"HD camera orbit: native mode=%u yaw=%.3f pitch=%.3f buttons=%04x forward=%u frame=%u radius=%.2f\n",mode,orbit.yaw,orbit.pitch,cv64CameraInput.buttons,(cv64CameraInput.flags&8)?1u:0u,cv64CameraInput.frame,std::sqrt(relative[0]*relative[0]+relative[1]*relative[1]+relative[2]*relative[2]));last=t;}
}
