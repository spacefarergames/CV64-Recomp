#include "patches.h"
#include "misc_funcs.h"
#include "graphics.h"

// game headers

#include "cv64.h"
#include "game/system_work.h"
#include "game/gamestate.h"
#include "objects/menu/HUD.h"
#include "objects/menu/gameplay_menu_manager.h"
#include "game/object.h"
#include "objects/engine/GameStateMgr.h"
#include "gfx/camera.h"
#include "gfx/figure.h"

#include "figure_funcs.h"

// recomp

#include "mtx.h"
#include "patch_helpers.h"
DECLARE_FUNC(void, cv64_hd_input_context, u32 state,u32 frame,u32 buttons,u32 flags);
DECLARE_FUNC(void, cv64_hd_actor_scene, Figure* figures, Object* objects, Mtx* matrices, void* output);
DECLARE_FUNC(s32, cv64_hd_test_scene, s32 state, s32* output);
DECLARE_FUNC(void, cv64_hd_camera, Mtx* view, Vec3f* player, int map, int minutes);
DECLARE_FUNC(void, cv64_hd_carrie_pose, Model* root, Figure* base, u32 character, void* output);
_Static_assert(__builtin_offsetof(Model, position)==0x40, "Model position ABI");
_Static_assert(__builtin_offsetof(Model, size)==0x58, "Model size ABI");

// gfx.c

#define gEXMatrixGroupDecomposedNormal(cmd, id, push, proj, edit) \
    gEXMatrixGroupDecomposed(cmd, id, push, proj, G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_INTERPOLATE, G_EX_ORDER_LINEAR, edit, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_AUTO)

#define gEXMatrixGroupDecomposedNormalVertTC(cmd, id, push, proj, vert, tc, edit) \
    gEXMatrixGroupDecomposed(cmd, id, push, proj, G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_INTERPOLATE, vert, G_EX_COMPONENT_INTERPOLATE, G_EX_ORDER_LINEAR, edit, tc, G_EX_COMPONENT_AUTO)

static int cv64_hd_gameplay_frame=0,cv64_hd_actor_frame=0,cv64_hd_menu_frame=0,cv64_hd_textbox_frame=0;
static s32 cv64_hd_scene_command[4];
static u32 cv64_hd_test_wake_pending=0,cv64_hd_test_wake_time=0;
static int cv64_hd_scene_pending=0;
static unsigned cv64_hd_test_ui_step=0;static u32 cv64_hd_test_ui_time=0;
static unsigned cv64_hd_test_ape_phase=0;static u32 cv64_hd_test_ape_time=0;
static u16 cv64_hd_ui_owners[FIG_ARRAY_MAX];
static void cv64_hd_test_stage(s32 state) {
    if(state==GAMESTATE_GAMEPLAY&&(!sys.map_is_setup||!sys.ptr_PlayerObject))return;
    if(cv64_hd_scene_pending){if(state!=GAMESTATE_STAGE_SELECT)return;cv64_hd_scene_pending=0;}
    else {
        if(!cv64_hd_test_scene(state,cv64_hd_scene_command))return;
        // Exit the old world before changing sys.map; setup_frame runs before
        // the old player update and cannot safely change its map underneath it.
        if(state==GAMESTATE_GAMEPLAY){cv64_hd_scene_pending=1;gamestate_change(GAMESTATE_STAGE_SELECT);return;}
    }
    // Explicit development fixture only: use the native stage-select load path.
    sys.SaveStruct_gameplay.map=MAP_NONE;sys.SaveStruct_gameplay.spawn=-1;
    sys.SaveStruct_gameplay.character=cv64_hd_scene_command[2]?CARRIE:REINHARDT;sys.SaveStruct_gameplay.flags=SAVE_FLAG_NORMAL;
    sys.SaveStruct_gameplay.life=100;sys.SaveStruct_gameplay.field_0x5C=100;
    sys.SaveStruct_gameplay.player_status=0;sys.SaveStruct_gameplay.subweapon=SUBWEAPON_NONE;
    for(unsigned i=0;i<NUM_EVENT_FLAGS;++i)sys.SaveStruct_gameplay.event_flags[i]=0;
    cv64_hd_test_wake_pending=cv64_hd_scene_command[3]&15;cv64_hd_test_wake_time=0;
    cv64_hd_test_ui_step=(cv64_hd_scene_command[3]&32)?1:0;cv64_hd_test_ui_time=0;
    cv64_hd_test_ape_phase=(cv64_hd_scene_command[3]&512)?1:0;cv64_hd_test_ape_time=0;
    if(cv64_hd_test_ape_phase)recomp_printf("CV64 ape fixture enabled\n");
    for(unsigned i=0;i<SIZE_ITEMS_ARRAY;++i)sys.SaveStruct_gameplay.items.array[i]=0;
    sys.SaveStruct_gameplay.hour=(cv64_hd_scene_command[3]&64)?0:12;sys.SaveStruct_gameplay.minute=0;
    sys.cutscene_flags=0;sys.entrance_cutscene_ID=0;sys.field89_0x2644c=1;
    sys.current_boss_actor_ID=0;sys.map=cv64_hd_scene_command[0];sys.spawn=cv64_hd_scene_command[1];
    sys.map_fade_out_time=10;sys.map_fade_in_time=10;
    sys.map_fade_in_color.r=sys.map_fade_in_color.g=sys.map_fade_in_color.b=0;
    gamestate_change((cv64_hd_scene_command[3]&128)?GAMESTATE_INTRO_CUTSCENE:(cv64_hd_scene_command[3]&256)?GAMESTATE_CREDITS:GAMESTATE_GAMEPLAY);
}
// Private fixture uses native HUD/textbox drivers; absent the test flag this
// never runs and cannot affect player state, text speed or normal gameplay.
static void cv64_hd_test_ui_tick(int state) {
    if(!cv64_hd_test_ui_step||state!=GAMESTATE_GAMEPLAY||!sys.map_is_setup)return;
    if(!cv64_hd_test_ui_time){cv64_hd_test_ui_time=sys.global_timer_uncapped+180;return;}
    if(sys.global_timer_uncapped<cv64_hd_test_ui_time)return;
    HUD* hud=(HUD*)get_hud_object();
    if(cv64_hd_test_ui_step==1){
        GameplayCommonTextbox_getMapMessage(0,0);sys.SaveStruct_gameplay.life=80;
        if(hud&&hud->params)hud->params->damage_received=20;
    } else if(cv64_hd_test_ui_step==2){
        GameplayCommonTextbox_close();if(hud&&hud->params)hud->params->flags|=HUD_PARAMS_HIDE_HUD;
    } else if(cv64_hd_test_ui_step==3){
        if(hud&&hud->params)hud->params->flags&=~HUD_PARAMS_HIDE_HUD;
        sys.SaveStruct_gameplay.life=100;
    } else if(cv64_hd_test_ui_step==4){
        GameplayCommonTextbox_getMapMessage(0,0);
    } else {GameplayCommonTextbox_close();cv64_hd_test_ui_step=0;return;}
    ++cv64_hd_test_ui_step;cv64_hd_test_ui_time=sys.global_timer_uncapped+180;
}
// Explicit portable development fixture: exercise native limb-break/death
// drivers through the same health pointer used by the native boss HUD.
static void cv64_hd_test_ape_tick(int state) {
    if(!cv64_hd_test_ape_phase||state!=GAMESTATE_GAMEPLAY||!sys.map_is_setup)return;
    sys.SaveStruct_gameplay.life=100;
    HUD* hud=(HUD*)get_hud_object();
    if(sys.map!=0)return;
    Object* ape=NULL;for(unsigned i=0;i<OBJECT_ARRAY_MAX;++i)if((objects_array[i].header.ID&0xfff)==0xae){ape=&objects_array[i];break;}
    if(!ape)return;
    s16* life=(hud&&hud->params)?hud->params->boss_current_life:NULL;u32 address=(u32)life;
    if(address<0x80000000u||address>=0x81000000u||(address&1))return;
    if(!cv64_hd_test_ape_time){recomp_printf("CV64 ape fixture armed: life=%d\n",*life);cv64_hd_test_ape_time=sys.global_timer_uncapped+240;return;}
    if(sys.global_timer_uncapped<cv64_hd_test_ape_time||*life<0||*life>10000)return;
    s16 previous=*life;
    *life=cv64_hd_test_ape_phase==1?(previous>4?previous/2:previous):cv64_hd_test_ape_phase==2?1:-1;
    if(address>=0x80000008u){
        atari_base_work* collider=(atari_base_work*)((u8*)life-8);
        if((collider->flags&(ATARI_WORK_TYPE_BASE|ATARI_WORK_TYPE_DATA))==ATARI_WORK_TYPE_BASE){
            collider->received_damage_type|=DAMAGE_KIND_REGULAR_HIT;
            collider->damage_received=previous>*life?(u16)(previous-*life):1;
        }
    }
    recomp_printf("CV64 ape fixture: phase=%u health=%d -> %d\n",cv64_hd_test_ape_phase,previous,*life);
    ++cv64_hd_test_ape_phase;cv64_hd_test_ape_time=sys.global_timer_uncapped+180;
    if(cv64_hd_test_ape_phase>3)cv64_hd_test_ape_phase=0;
}
RECOMP_PATCH void setup_frame() {
    cv64_hd_gameplay_frame=0;cv64_hd_textbox_frame=0;
    for(unsigned i=0;i<OBJECT_ARRAY_MAX;++i)if((objects_array[i].header.ID&0xfff)==1){
        const int state=((GameStateMgr*)&objects_array[i])->current_game_state;
        cv64_hd_gameplay_frame=state==GAMESTATE_GAMEPLAY||state==GAMESTATE_TITLE_DEMO;
        cv64_hd_actor_frame=cv64_hd_gameplay_frame||state==GAMESTATE_KONAMI_LOGO||state==GAMESTATE_INTRO_CUTSCENE||state==GAMESTATE_TITLE_SCREEN||state==GAMESTATE_DATA_MENU||state==GAMESTATE_OPTIONS_MENU||state==GAMESTATE_GAMENOTE_DELETE;
        const int forward=sys.controllers[0].joy_y>12&&sys.controllers[0].joy_y*2>=(sys.controllers[0].joy_x<0?-sys.controllers[0].joy_x:sys.controllers[0].joy_x);
        cv64_hd_input_context(state,sys.global_timer_uncapped,sys.controllers[0].btns_held,(sys.map_is_setup?1:0)|((sys.cutscene_flags&CUTSCENE_FLAG_PLAYING)?2:0)|(sys.FREEZE_GAMEPLAY?4:0)|(forward?8:0));
        if(cv64_hd_test_wake_pending&&state==GAMESTATE_GAMEPLAY&&sys.map_is_setup){
            if(!cv64_hd_test_wake_time)cv64_hd_test_wake_time=sys.global_timer_uncapped+180;
            else if(sys.global_timer_uncapped>=cv64_hd_test_wake_time){
                if(cv64_hd_test_wake_pending&8){Fade_SetSettings(FADE_OUT,30,0,0,0);cv64_hd_test_wake_pending=16;cv64_hd_test_wake_time=sys.global_timer_uncapped+90;recomp_printf("CV64 fade fixture: normal fade out\n");}
                else if(cv64_hd_test_wake_pending&16){Fade_SetSettings(FADE_IN|FADE_WITH_OUTLINE,30,0,0,0);cv64_hd_test_wake_pending=0;recomp_printf("CV64 fade fixture: outlined fade in\n");}
                else {
                if(cv64_hd_test_wake_pending&1)sys.SaveStruct_gameplay.event_flags[0]|=1;
                if((cv64_hd_test_wake_pending&6)&&sys.map!=0){Player* p=(Player*)sys.ptr_PlayerObject;if(p&&p->model)for(unsigned i=0;i<OBJECT_ARRAY_MAX;++i)if((objects_array[i].header.ID&0xfff)==0xa8){Model* m=(Model*)objects_array[i].figures[0];if(m){p->model->position.x=m->position.x+45;p->model->position.y=m->position.y;p->model->position.z=m->position.z;break;}}}
                if((cv64_hd_test_wake_pending&6)&&sys.map==0){Player* p=(Player*)sys.ptr_PlayerObject;
                    if(p&&p->model)for(unsigned i=0;i<OBJECT_ARRAY_MAX;++i)if((objects_array[i].header.ID&0xfff)==0xa8){Model* m=(Model*)objects_array[i].figures[0];if(m){
                            if((cv64_hd_test_wake_pending&4)&&objects_array[i].alloc_data[0]&&objects_array[i].alloc_data[1]){
                                object_curLevel_goToFuncInLevel(objects_array[i].header.current_function,&objects_array[i].header.function_info_ID,0,1);
                            }
                            m->position.x=p->model->position.x-35;m->position.y=p->model->position.y;m->position.z=p->model->position.z;
                            if(cv64_hd_test_wake_pending&4){
                                ActorConfig* config=(ActorConfig*)objects_array[i].alloc_data[15];u32 cfg=(u32)config;if(cfg>=0x80000000u&&cfg<0x81000000u){config->position.x=(s16)m->position.x;config->position.y=(s16)m->position.y;config->position.z=(s16)m->position.z;}
                                u32 work=(u32)objects_array[i].figures[1];if(work>=0x80000000u&&work+0x8a<0x81000000u)*(u16*)(work+0x88)&=~0xc0;
                            }
                            for(unsigned f=0;f<FIG_ARRAY_MAX;++f){FigureHeader* node=(FigureHeader*)&figures_array[f];FigureHeader* ancestor=node;for(unsigned depth=0;depth<32&&ancestor;++depth){u32 a=(u32)ancestor;if(a<(u32)figures_array||a>=(u32)(figures_array+FIG_ARRAY_MAX)||(a-(u32)figures_array)%sizeof(Figure))break;if(ancestor==(FigureHeader*)m){node->flags&=~(FIG_FLAG_PAUSE_TRANSFORMATIONS|0x2000);break;}ancestor=ancestor->parent;}}
                        }}
                }
                cv64_hd_test_wake_pending=0;
                }
            }
        }
        cv64_hd_test_stage(state);cv64_hd_test_ui_tick(state);cv64_hd_test_ape_tick(state);break;
    }
    for(unsigned f=0;f<FIG_ARRAY_MAX;++f)cv64_hd_ui_owners[f]=0;
    for(unsigned o=0;o<OBJECT_ARRAY_MAX;++o){
        unsigned owner=objects_array[o].header.ID&0xfff;
        if(owner==0x126){
            GameplayMenuManager* manager=(GameplayMenuManager*)&objects_array[o];
            u32 text=(u32)manager->common_textbox;
            if(text>=0x80000000u&&text<0x81000000u&&!(text&3))
                cv64_hd_textbox_frame=(manager->common_textbox->flags&MFDS_FLAG_OPEN_TEXTBOX)!=0;
        }
        unsigned first=0,count=0;
        if(owner==0x127){first=1;count=1;} // MFDS model is figures[1].
        else if(owner==0x128)count=11;    // Independent dialogue lens parts.
        else if(owner==0x132)count=4;
        else if(owner==0x13e)count=1;
        for(unsigned part=first;part<first+count;++part){
            u32 figure=(u32)objects_array[o].figures[part];
            if(figure>=(u32)figures_array&&figure<(u32)(figures_array+FIG_ARRAY_MAX)&&(figure-(u32)figures_array)%sizeof(Figure)==0)
                cv64_hd_ui_owners[(figure-(u32)figures_array)/sizeof(Figure)]=owner;
        }
    }
    cv64_hd_menu_frame=!cv64_hd_gameplay_frame||is_pause_menu_spawned();
    if(!cv64_hd_gameplay_frame)cv64_hd_camera(NULL,NULL,-1,0);
    gDisplayListHead = &sys.graphic_buffers[sys.current_graphic_buffer].dlists;

    gEXEnable(gDisplayListHead++);
    gEXSetRefreshRate(gDisplayListHead++, 30);

    gSPSegment(gDisplayListHead++, 0x00, 0x00000000);
    setup_rsp(&gDisplayListHead);
    if (sys.should_setup_Z_buffer) {
        setup_z_buffer();
    }
    setup_framebuffer();
    if (sys.should_setup_background_color) {
        setup_background_color();
    }
}

extern Mtx* D_80387AE8;

#define FIGURE_ID_MASK 0x8000

struct UnkStruct8000C800_Input {
    char filler0[0x10];
    void *unk10;
}; // unknown size

extern Vp D_80092F58_93B58;

RECOMP_EXPORT int get_vtx_setting_from_id(s16 id) {
    switch(id) {
        // these should be skipped.
        case 0:
        case -1:
            return G_EX_COMPONENT_SKIP;
    }
    return G_EX_COMPONENT_INTERPOLATE;   
}

RECOMP_EXPORT int get_tc_setting_from_id(s16 id) {
    switch(id) {
        case 0x175: // skybox
            return G_EX_COMPONENT_INTERPOLATE;
    }
    return G_EX_COMPONENT_SKIP;
}

typedef float Matrix[4][4];

int camera_interpolation_disabled = 0;

#define CAMERA_TAG 0xDEADBEEF

#define gEXMatrixGroupNoInterpolateID(cmd, id, push, proj, edit) \
    gEXMatrixGroup(cmd, id, G_EX_INTERPOLATE_SIMPLE, push, proj, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_ORDER_LINEAR, edit, G_EX_ASPECT_AUTO, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP)

// Register every native Carrie bone with the frame, including clipped limbs.
// No triangles are emitted. Unique groups keep the native interpolation IDs intact.
static Vtx cv64_hd_pose_vertex={{{0,0,0},0,{0,0},{255,255,255,255}}};
static struct {u16 generation,count,indices[32];} cv64_hd_pose_info;
static struct {u16 generation,count,indices[16];} cv64_hd_skeleton_info;
static Player* cv64_hd_valid_player(void) {
    Player* player=sys.ptr_PlayerObject;u32 address=(u32)player;
    if(address<(u32)objects_array||address>=(u32)(objects_array+OBJECT_ARRAY_MAX)||(address-(u32)objects_array)%sizeof(Object))return NULL;
    u32 id=player->header.ID&0xfff;if(id!=0x70&&id!=0x71&&id!=0x74&&id!=0x75)return NULL;
    u32 model=(u32)player->model;
    if(model<(u32)figures_array||model>=(u32)(figures_array+FIG_ARRAY_MAX)||(model-(u32)figures_array)%sizeof(Figure))return NULL;
    return player;
}
static void cv64_hd_prime_player_pose(void) {
    Player* player=cv64_hd_valid_player();
    cv64_hd_carrie_pose(player?player->model:NULL,figures_array,player?(player->header.ID&0x0fff):0,&cv64_hd_pose_info);
    if(!cv64_hd_pose_info.generation||cv64_hd_pose_info.count>32)return;
    // Keep room for the ordinary game display list.
    if(gDisplayListHead-sys.graphic_buffers[sys.current_graphic_buffer].dlists>4600)return;
    for(unsigned i=0;i<cv64_hd_pose_info.count;++i){unsigned index=cv64_hd_pose_info.indices[i];if(index>=FIG_ARRAY_MAX)continue;
        u32 tag=0xC6400000u|((u32)cv64_hd_pose_info.generation<<9)|index;
        gEXMatrixGroupDecomposedNormal(gDisplayListHead++,tag,G_MTX_PUSH,G_MTX_MODELVIEW,G_EX_EDIT_NONE);
        gSPMatrix(gDisplayListHead++,&D_80387AE8[index],G_MTX_NOPUSH|G_MTX_LOAD|G_MTX_MODELVIEW);
        gSPVertex(gDisplayListHead++,&cv64_hd_pose_vertex,1,31);
        gEXPopMatrixGroup(gDisplayListHead++,G_MTX_MODELVIEW);
    }
}

// camera?
RECOMP_PATCH void func_80005684_6284(NewFigure* arg0) {
    int i;

    int figure_idx = (NewFigure*)arg0 - (NewFigure*)figures_array;

    //u32 tag = get_tag_from_figure(arg0, figure_idx);
    u32 tag = CAMERA_TAG;

    gSPViewport(gDisplayListHead++, arg0->unk30);

    if (!(arg0->header.type & 0x0100)) {
        gSPPerspNormalize(gDisplayListHead++, arg0->unk24);
    }

    if (camera_interpolation_disabled == 0) {
        gEXMatrixGroupSimpleNormal(gDisplayListHead++, tag, G_EX_NOPUSH, G_MTX_PROJECTION, G_EX_EDIT_NONE);
    } else {
        gEXMatrixGroupNoInterpolate(gDisplayListHead++, G_EX_NOPUSH, G_MTX_PROJECTION, G_EX_EDIT_NONE);
    }

    if (gFigureArrMtx[figure_idx].proj != NULL && gFigureArrMtx[figure_idx].view != NULL) {
        if ((cv64_hd_gameplay_frame && (void*)arg0 == (void*)common_camera_game_view) || (cv64_hd_actor_frame && !cv64_hd_gameplay_frame && (arg0->header.type & FIG_TYPE_CAMERA_PERSPECTIVE))) {
            Player* player=cv64_hd_valid_player();
            if(player&&cv64_hd_gameplay_frame){
                cv64_hd_camera(gFigureArrMtx[figure_idx].view,&player->model->position,sys.map,(cv64_hd_menu_frame||cv64_hd_textbox_frame)?-(sys.SaveStruct_gameplay.hour*60+sys.SaveStruct_gameplay.minute+1):sys.SaveStruct_gameplay.hour*60+sys.SaveStruct_gameplay.minute);
                cv64_hd_actor_scene(figures_array,objects_array,D_80387AE8,&cv64_hd_skeleton_info);

            }
            else {cv64_hd_camera(NULL,NULL,-1,0);cv64_hd_actor_scene(figures_array,objects_array,D_80387AE8,&cv64_hd_skeleton_info);}
                for(unsigned i=0;i<cv64_hd_skeleton_info.count&&i<16&&gDisplayListHead-sys.graphic_buffers[sys.current_graphic_buffer].dlists<4500;++i){
                    unsigned index=cv64_hd_skeleton_info.indices[i];if(index>=FIG_ARRAY_MAX)continue;
                    u32 id=0xC6500000u|((u32)cv64_hd_skeleton_info.generation<<9)|index;
                    gEXMatrixGroupDecomposedNormal(gDisplayListHead++,id,G_MTX_PUSH,G_MTX_MODELVIEW,G_EX_EDIT_NONE);
                    gSPMatrix(gDisplayListHead++,&D_80387AE8[index],G_MTX_PUSH|G_MTX_LOAD|G_MTX_MODELVIEW);
                    gSPVertex(gDisplayListHead++,&cv64_hd_pose_vertex,1,31);
                    gSPPopMatrix(gDisplayListHead++,G_MTX_MODELVIEW);
                    gEXPopMatrixGroup(gDisplayListHead++,G_MTX_MODELVIEW);
                }
        }
        // we have a tagged figure which has separated matrices. Use this instead.
        gSPMatrix(gDisplayListHead++, gFigureArrMtx[figure_idx].proj, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
        gSPMatrix(gDisplayListHead++, gFigureArrMtx[figure_idx].view, G_MTX_NOPUSH | G_MTX_MUL | G_MTX_PROJECTION);
    } else {
        // fall back to original logic.
        gSPMatrix(gDisplayListHead++, &D_80387AE8[figure_idx], G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
    }

    if(cv64_hd_gameplay_frame&&(void*)arg0==(void*)common_camera_game_view)cv64_hd_prime_player_pose();

    for (i = 0; i < 5; i++) {
        //recomp_printf("[func_80005684_6284] gfx buf id %d 0x%08X\n", i, arg0->u.unk3C_gfx[i]);
        *(gDisplayListHead++) = arg0->u.unk3C_gfx[i];
    }
}

extern Mtx* D_80387AE8;

extern void func_80005AD8_66D8(NewFigure *, u32);

static int timer = 0;

RECOMP_PATCH void func_80006194_6D94(NewFigure * arg0) {
    int figure_idx;
    if (arg0->unk38 != NULL) {
        figure_idx = (NewFigure*)arg0->header.prev - (NewFigure*)figures_array;

        gSPMatrix(gDisplayListHead++, &D_80387AE8[figure_idx], G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);

        u32 tag = get_tag_from_figure(arg0, figure_idx);

        gEXMatrixGroupDecomposedNormal(gDisplayListHead++, tag, G_MTX_PUSH, G_MTX_MODELVIEW, G_EX_EDIT_NONE);
        func_80005AD8_66D8(arg0, (u32)arg0->unk38);
        gEXPopMatrixGroup(gDisplayListHead++, G_MTX_MODELVIEW);
    }

    figure_idx = (NewFigure*)arg0 - (NewFigure*)figures_array;
    u32 tag = get_tag_from_figure(arg0, figure_idx);

    gSPMatrix(gDisplayListHead++, &D_80387AE8[figure_idx], G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);

    if (arg0->unk30 != NULL) {
        u32 tag = get_tag_from_figure(arg0, figure_idx);

        gEXMatrixGroupDecomposedNormal(gDisplayListHead++, tag, G_MTX_PUSH, G_MTX_MODELVIEW, G_EX_EDIT_NONE);
        func_80005AD8_66D8(arg0, (u32)arg0->unk30);
        gEXPopMatrixGroup(gDisplayListHead++, G_MTX_MODELVIEW);
    }

    tag = get_tag_from_figure(arg0, figure_idx);
    if(((Model*)arg0)->assets_file==NI_ASSETS_NECRONOMICON)tag=0xC6B00000u|(u32)figure_idx;
    else if(((Model*)arg0)->assets_file==NI_ASSETS_MENU){
        u32 menu_dlist=((Model*)arg0)->dlist&0xbfffffffu;
        if(menu_dlist>=0x06007240u&&menu_dlist<=0x06009988u)tag=0xC6B10000u|(u32)figure_idx;
        else if(menu_dlist==0x06016d10u)tag=0xC6B20000u|(u32)figure_idx;
    }
    if(cv64_hd_actor_frame&&!cv64_hd_gameplay_frame){
        Model* intro=(Model*)arg0;
        if(intro->assets_file==NI_ASSETS_CUTSCENE_01)tag=(((intro->dlist&0xbfffffffu)==0x0600fc70u)?0xC6810000u:((intro->dlist&0xbfffffffu)==0x06013870u)?0xC6830000u:0xC6800000u)|(u32)figure_idx;
        else if(intro->assets_file==NI_ASSETS_TITLE)tag=(((intro->dlist&0xbfffffffu)==0x06024bc8u)?0xC6910000u:((intro->dlist&0xbfffffffu)==0x06025ce0u)?0xC6920000u:0xC6900000u)|(u32)figure_idx;
        else if(intro->assets_file==NI_ASSETS_KONAMI_AND_KCEK_LOGOS)tag=(((intro->dlist&0xbfffffffu)==0x0600c650u)?0xC6930000u:0xC6940000u)|(u32)figure_idx;
    }

    if(tag==0){
        u32 root=(u32)get_root_figure(arg0);
        if(root>=(u32)figures_array&&root<(u32)(figures_array+FIG_ARRAY_MAX)&&(root-(u32)figures_array)%sizeof(Figure)==0){
            u16 owner=cv64_hd_ui_owners[(root-(u32)figures_array)/sizeof(Figure)];
            if(owner)tag=((u32)owner<<16)|(u32)figure_idx;
        }
    }
    if(cv64_hd_menu_frame&&tag==0)tag=0xC6B30000u|(u32)figure_idx;

    Object *hud = get_hud_object();
    enum HudObjectType hud_object_type = check_figure_for_hud(arg0, hud);
    // The HUD owns several independent figures, but the generic owner search
    // only finds figures[0]. Give its remaining parts stable display IDs too.
    if(hud_object_type!=HUD_OBJECT_NEITHER&&tag==0)tag=0xC6B40000u|(u32)figure_idx;

    static int pop_viewport = 0;

    // only align HUD if we are not in pause menu.
    if ((is_pause_menu_spawned() == 0) && (hud_object_type == HUD_OBJECT_CAMERA_MODE 
            || hud_object_type == HUD_OBJECT_BAR 
            || hud_object_type == HUD_OBJECT_SUBWEAPON)) {
#define ALIGN_UI_LEFT  0
#define ALIGN_UI_RIGHT 1
        int alignType;

        switch(hud_object_type) {
            case HUD_OBJECT_BAR:
            case HUD_OBJECT_CAMERA_MODE:
                alignType = ALIGN_UI_LEFT;
                break;
            case HUD_OBJECT_SUBWEAPON:
                alignType = ALIGN_UI_RIGHT;
                break;
        }

        gEXPushViewport(gDisplayListHead++);
        gEXPushScissor(gDisplayListHead++);

#define SCREEN_WIDTH  320
#define SCREEN_HEIGHT 240

        // inverted this check so it will use the right align on the bar
        if (alignType == ALIGN_UI_LEFT) {
            gEXSetScissor(gDisplayListHead++, G_SC_NON_INTERLACE, G_EX_ORIGIN_LEFT, G_EX_ORIGIN_LEFT, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
            gEXSetViewportAlign(gDisplayListHead++,G_EX_ORIGIN_LEFT, 0, 0); 
            gSPViewport(gDisplayListHead++, (void*)&D_80092F58_93B58);
        } else {
            gEXSetScissor(gDisplayListHead++, G_SC_NON_INTERLACE, G_EX_ORIGIN_RIGHT, G_EX_ORIGIN_RIGHT, -SCREEN_WIDTH, 0, 0, SCREEN_HEIGHT);
            gEXSetViewportAlign(gDisplayListHead++, G_EX_ORIGIN_RIGHT, -320 * 4, 0); 
            gSPViewport(gDisplayListHead++, (void*)&D_80092F58_93B58);
        }
        pop_viewport = 1;
    } else {
        pop_viewport = 0;
    }

    int vert = get_vtx_setting_from_id(get_id_from_figure(arg0, figure_idx));
    int tc = get_tc_setting_from_id(get_id_from_figure(arg0, figure_idx));
    // Anonymous menu figures otherwise all share ID zero and cannot retain
    // stable vertex correspondence through native scroll/page animations.
    if((cv64_hd_menu_frame&&(tag&0xffff0000u)==0xC6B30000u)||(tag&0xffff0000u)==0xC6B40000u)vert=G_EX_COMPONENT_INTERPOLATE;
    if((tag>>16)==0x127||(tag>>16)==0x128||(tag>>16)==0x132||(tag>>16)==0x13e)vert=G_EX_COMPONENT_INTERPOLATE;
    if(cv64_hd_menu_frame&&((Model*)arg0)->assets_file==NI_ASSETS_MENU&&(((Model*)arg0)->dlist&0xbfffffffu)==0x0601ae30u)
        tc=G_EX_COMPONENT_INTERPOLATE;
    gEXMatrixGroupDecomposedNormalVertTC(gDisplayListHead++, tag, G_MTX_PUSH, G_MTX_MODELVIEW, vert, tc, G_EX_EDIT_NONE);
    func_80005AD8_66D8(arg0, (u32)arg0->unk34);
    gEXPopMatrixGroup(gDisplayListHead++, G_MTX_MODELVIEW);

    if (pop_viewport) {
        gEXPopScissor(gDisplayListHead++);
        gEXPopViewport(gDisplayListHead++);
    }
}

// HUD buffer

#define	ABS(d)		(((d) >= 0) ? (d) : -(d))

extern s16 D_80387AC0;

struct UnkStruct_func_8012E8A0_B1A90_Arg4 {
    s32 unk0;
    char pad4[0x28];
    u16 unk2C; // tile
    u8 pad2E[0x2];
    u8 unk30;
    u8 pad31[0xB];
    s8 unk3C[10][2];
};

struct UnkStruct_func_8012E8A0_B1A90_Arg5 {
    char pad0[0x12];
    u16 unk12;
    u16 unk14;
};

struct UnkStruct_func_8012E8A0_B1A90_Arg1 {
    u32 unk0;
    u32 unk4;
    u32 unk8;
};

// @recomp The things we do for recomp.
//
// The function below uses a fixed-gfx buffer which the game assumes certain data is located at certain offsets
// into the print/gfx buffer. As such, if we were to try to append the EX commands directly via a patch, the
// offsets used later on by the game no longer match and the game will crash.
// 
// To resolve this, we move a total of 70 bytes (to save 64) to an external branch and branch to this to save memory, which
// is enough for the EX push/pop and rect align. No-ops are added otherwise to preserve the size.
Gfx func_8012E8A0_Gfx_patch[] = {
    gsDPPipeSync(), // 8 bytes (1 cmd)
    gsDPSetCycleType(G_CYC_2CYCLE), // 8 bytes (1 cmd)
    gsDPSetRenderMode(G_RM_PASS, G_RM_XLU_SURF2), // 8 bytes (1 cmd)
    gsDPSetAlphaCompare(G_AC_THRESHOLD), // 8 bytes (1 cmd)
    gsDPSetBlendColor(0x00, 0x00, 0x00, 0x01), // 8 bytes (1 cmd)
    gsSPClearGeometryMode(G_CULL_BOTH | G_LIGHTING | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR), // 8 bytes (1 cmd)
    gsSPTexture(0x8000, 0x8000, 0, G_TX_RENDERTILE, G_ON), // 8 bytes (1 cmd)
    gsDPSetTextureLOD(G_TL_TILE), // 8 bytes (1 cmd)
    gsDPSetTextureDetail(G_TD_CLAMP), // 8 bytes (1 cmd)
    gsSPEndDisplayList(),
};

// print text to x/y, wrap lines
RECOMP_PATCH void func_8012E8A0_B1A90(Gfx** arg0, struct UnkStruct_func_8012E8A0_B1A90_Arg1 arg1, struct UnkStruct_func_8012E8A0_B1A90_Arg4* arg4, struct UnkStruct_func_8012E8A0_B1A90_Arg5* arg5) {
    Gfx *gfx;
    Gfx *temp_s3 = arg0[D_80387AC0 + 1];
    s8 var_s4;
    s16 var_t4 = arg5->unk14;
    u8* temp_v0;
    s8 temp_t2;
    s8 temp_t0;
    s32 var_a1;
    s16 var_t3;
    s16 var_a2;
    s16 var_t5;
    int should_right_align = 0;
    int i = 0;

    // consolidate 70-bytes worth of GFX commands into an 8 byte display list CMD, saving 64 bytes.
    // see @recomp note above.
    gSPDisplayList(&temp_s3[i++], func_8012E8A0_Gfx_patch);

    //gDPPipeSync(&temp_s3[0]); // 8 bytes (1 cmd)
    //gDPSetCycleType(&temp_s3[1], G_CYC_2CYCLE); // 8 bytes (1 cmd)
    //gDPSetRenderMode(&temp_s3[2], G_RM_PASS, G_RM_XLU_SURF2); // 8 bytes (1 cmd)
    //gDPSetAlphaCompare(&temp_s3[3], G_AC_THRESHOLD); // 8 bytes (1 cmd)
    //gDPSetBlendColor(&temp_s3[4], 0x00, 0x00, 0x00, 0x01); // 8 bytes (1 cmd)
    //gSPClearGeometryMode(&temp_s3[5], G_CULL_BOTH | G_LIGHTING | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR); // 8 bytes (1 cmd)
    //gSPSetGeometryMode(&temp_s3[6], G_CULL_BACK | G_FOG); // 8 bytes (1 cmd)
    //gSPTexture(&temp_s3[i++], 0x8000, 0x8000, 0, G_TX_RENDERTILE, G_ON); // 8 bytes (1 cmd)
    //gDPSetTextureLOD(&temp_s3[i++], G_TL_TILE); // 8 bytes (1 cmd)
    //gDPSetTextureDetail(&temp_s3[i++], G_TD_CLAMP); // 8 bytes (1 cmd)

    gDPSetTexturePersp(&temp_s3[i++], G_TP_NONE);
    gDPSetAlphaDither(&temp_s3[i++], G_AD_DISABLE);
    gDPSetCombineLERP(&temp_s3[i++], 0, 0, 0, TEXEL0, ENVIRONMENT, 0, TEXEL1, TEXEL0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    gDPSetEnvColor(&temp_s3[i++], 0x00, 0x00, 0x00, 0x02);
    gDPSetTextureLUT(&temp_s3[i++], G_TT_RGBA16);
    gDPSetTextureFilter(&temp_s3[i++], G_TF_POINT);
    gDPSetTile(&temp_s3[i++], G_IM_FMT_CI, G_IM_SIZ_4b, arg4->unk2C >> 4, 0, 1, 1, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOLOD);
    gDPSetTileSize(&temp_s3[i++], 1, 0, 0, arg4->unk2C << 2, 0x0040);
    temp_v0 = (u8*)temp_s3 + arg1.unk4;
    gDPSetTextureImage(&temp_s3[i++], G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, temp_v0);\
    gDPTileSync(&temp_s3[i++]);\
    gDPSetTile(&temp_s3[i++], G_IM_FMT_RGBA, G_IM_SIZ_4b, 0, 0x0100, G_TX_LOADTILE, 0, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOLOD);\
    gDPLoadSync(&temp_s3[i++]);\
    gDPLoadTLUTCmd(&temp_s3[i++], G_TX_LOADTILE, 15);\
    gDPPipeSync(&temp_s3[i++]);
    gDPSetTextureImage(&temp_s3[i++], G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, temp_v0 + 0x20);\
    gDPTileSync(&temp_s3[i++]);\
    gDPSetTile(&temp_s3[i++], G_IM_FMT_RGBA, G_IM_SIZ_4b, 0, 0x0110, G_TX_LOADTILE, 0, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOLOD);\
    gDPLoadSync(&temp_s3[i++]);\
    gDPLoadTLUTCmd(&temp_s3[i++], G_TX_LOADTILE, 15);\
    gDPPipeSync(&temp_s3[i++]);

    //recomp_printf("[func_8012E8A0_B1A90] x 0x%08X y 0x%08X\n", arg5->unk12, arg5->unk14);

    if ((is_pause_menu_spawned() == 0) && arg5->unk12 == 0x10E && arg5->unk14 == 0x27) {
        should_right_align = 1;
    } else if ((is_pause_menu_spawned() == 0) && arg5->unk12 == 0xE4 && arg5->unk14 == 0x19) { 
        should_right_align = 1;
    }

    var_s4 = 0;
    gfx = &temp_s3[i++];

    if (should_right_align) {
        /* +x08 */ gEXPushScissor(gfx++);
        /* +x16 */ gEXSetScissor(gfx++, 0, G_EX_ORIGIN_RIGHT, G_EX_ORIGIN_RIGHT, -SCREEN_WIDTH, 0, 0, SCREEN_HEIGHT);
        /* +x16 */ gEXSetRectAlign(gfx++, G_EX_ORIGIN_RIGHT, G_EX_ORIGIN_RIGHT, -SCREEN_WIDTH * 4, 0, -SCREEN_WIDTH * 4, 0);
    } else {
        // should push 40 bytes.
        /* +x08 */ gEXNoOp(gfx++);
        /* +x08 */ gEXNoOp(gfx++);
        /* +x08 */ gEXNoOp(gfx++);
        /* +x08 */ gEXNoOp(gfx++);
        /* +x08 */ gEXNoOp(gfx++);
    }

    while (1) {
        if ((var_s4 == arg4->unk30) || (var_s4 == 0xA)) {
            gDPSetAlphaCompare(gfx++, G_AC_NONE);
            gDPSetTexturePersp(gfx++, G_TP_PERSP);
            if (should_right_align) {
                /* +x16 */ gEXSetRectAlign(gfx++, G_EX_ORIGIN_NONE, G_EX_ORIGIN_NONE, 0, 0, 0, 0);
                /* +x08 */ gEXPopScissor(gfx++);
            } else {
                // should push 24 bytes.
                /* +x08 */ gEXNoOp(gfx++);
                /* +x08 */ gEXNoOp(gfx++);
                /* +x08 */ gEXNoOp(gfx++);
            }
            gSPEndDisplayList(gfx++);
            break;
        }
        
        gDPPipeSync(gfx++);
        gDPLoadTextureBlock_4b(gfx++, ((u8*)temp_s3 + arg1.unk0 + (((arg4->unk2C >> 1) + (arg4->unk2C & 1)) * 0x10 * var_s4)), G_IM_FMT_CI, arg4->unk2C, 16, 0, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, 8, 4, G_TX_NOLOD, G_TX_NOLOD);

        temp_t2 = (arg4->unk3C[var_s4][1] / 2) * 2;
        temp_t0 = (arg4->unk3C[var_s4][0] / 2) * 2;
        if (temp_t2 > 0) {
            var_t5 = arg5->unk12 - ((arg4->unk2C * temp_t2) / 2);
            var_a2 = (var_a1 = arg5->unk12 + arg4->unk2C) + ((arg4->unk2C * temp_t2) / 2);
        } else if (temp_t2 < 0) {
            var_t5 = arg5->unk12 + ((arg4->unk2C - (arg4->unk2C / ABS(temp_t2))) / 2);
            var_a1 = arg5->unk12 + arg4->unk2C;
            var_a2 = var_a1 - ((arg4->unk2C - (arg4->unk2C / ABS(temp_t2))) / 2);
        } else {
            var_a1 = arg5->unk12 + arg4->unk2C;
            var_t5 = arg5->unk12;
            var_a2 = var_a1;
        }

        if (temp_t0 > 0) {
            var_t3 = var_t4 + (temp_t0 * 16);
        } else if (temp_t0 < 0) {
            var_t3 = var_t4 + (16 / ABS(temp_t0));
        } else {
            var_t3 = var_t4 + 16;
        }
        

        if (arg4->unk0 & 8) {
            var_t5 = arg5->unk12;\
            var_a2 = var_a1;
            if (temp_t0 > 0) {
                var_t4 -= ((temp_t0 * 16) - 16) / 2;
                var_t3 -= ((temp_t0 * 16) - 16) / 2;
            } else if (temp_t0 < 0) {
                var_t4 += (16 - (16 / ABS(temp_t0))) / 2;
                var_t3 += (16 - (16 / ABS(temp_t0))) / 2;
            }
        }

        gSPScisTextureRectangle(gfx++, var_t5 << 2, var_t4 << 2, var_a2 << 2, var_t3 << 2, 0, 0, 0, (1 << (10 - (temp_t2 / 2))), (1 << (0xA - (temp_t0 / 2))));
        var_t4 = var_t3;
        var_s4++;
    }
}
