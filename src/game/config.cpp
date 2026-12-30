#include "common/rt64_hd_effects.h"
#include "banjo_config.h"
#include "recompui/recompui.h"
#include "recompui/config.h"
#include "recompinput/recompinput.h"
#include "banjo_sound.h"
#include "banjo_support.h"
#include "ultramodern/config.hpp"
#include "ultramodern/files.hpp"
#include "librecomp/config.hpp"
#include "librecomp/game.hpp"
#include "util/file.h"
#include <filesystem>
#include <fstream>
#include <iomanip>

#if defined(_WIN32)
#include <Shlobj.h>
#elif defined(__linux__)
#include <unistd.h>
#include <pwd.h>
#elif defined(__APPLE__)
#include "apple/rt64_apple.h"
#endif

static void apply_hd_options() {
    auto& config = recompui::config::get_graphics_config();
    RT64::HD::extendedDrawDistance = std::get<bool>(config.get_option_value("hd_draw_distance"));
    RT64::HD::bloom = float(std::get<double>(config.get_option_value("hd_bloom"))) / 100.0f;
    RT64::HD::lightShafts = float(std::get<double>(config.get_option_value("hd_light_shafts"))) / 100.0f;
    RT64::HD::lighting = float(std::get<double>(config.get_option_value("hd_lighting"))) / 100.0f;
    RT64::HD::shadows = float(std::get<double>(config.get_option_value("hd_shadows"))) / 100.0f;
    RT64::HD::capture = std::get<bool>(config.get_option_value("hd_capture"));
    RT64::HD::capture2D = std::get<bool>(config.get_option_value("hd_capture_2d"));
    RT64::HD::ao = float(std::get<double>(config.get_option_value("hd_ao"))) / 100.0f;
    RT64::HD::effectQuality = std::get<uint32_t>(config.get_option_value("hd_effect_quality"));
    RT64::HD::trees = std::get<bool>(config.get_option_value("hd_trees"));
    RT64::HD::leaves = std::get<bool>(config.get_option_value("hd_leaves"));
    RT64::HD::leafDensity = float(std::get<double>(config.get_option_value("hd_leaf_density"))) / 100.0f;
    RT64::HD::forestMist = float(std::get<double>(config.get_option_value("hd_forest_mist"))) / 100.0f;
    RT64::HD::floorReflections = float(std::get<double>(config.get_option_value("hd_floor_reflections"))) / 100.0f;
    RT64::HD::wetGround = float(std::get<double>(config.get_option_value("hd_wet_ground"))) / 100.0f;
    RT64::HD::water = std::get<bool>(config.get_option_value("hd_water"));
    RT64::HD::waterStrength = float(std::get<double>(config.get_option_value("hd_water_strength"))) / 100.0f;
    RT64::HD::framebuffers = std::get<bool>(config.get_option_value("hd_framebuffers"));
    RT64::HD::castleModel = std::get<bool>(config.get_option_value("hd_intro_castle"));
    RT64::HD::titleLogoModel = std::get<bool>(config.get_option_value("hd_title_logo"));
    RT64::HD::malusModel = std::get<bool>(config.get_option_value("hd_malus"));
    RT64::HD::skeletonModel = std::get<bool>(config.get_option_value("hd_skeletons"));
    RT64::HD::skeletonApeModel = std::get<bool>(config.get_option_value("hd_skeleton_ape"));
    RT64::HD::stageShadows = std::get<bool>(config.get_option_value("hd_stage_shadows"));
    RT64::HD::stageShadowStrength = float(std::get<double>(config.get_option_value("hd_stage_shadow_strength"))) / 100.0f;
    RT64::HD::mouseCamera = std::get<bool>(config.get_option_value("hd_mouse_camera"));
    RT64::HD::dpadCamera = std::get<bool>(config.get_option_value("hd_dpad_camera"));
    RT64::HD::cameraOrbitSpeed = float(std::get<double>(config.get_option_value("hd_camera_speed"))) / 100.0f;
    RT64::HD::actorShadows = std::get<bool>(config.get_option_value("hd_actor_shadows"));
    RT64::HD::actorShadowSoftness = float(std::get<double>(config.get_option_value("hd_actor_shadow_softness"))) / 100.0f;
    RT64::HD::actorShadowStrength = float(std::get<double>(config.get_option_value("hd_actor_shadow_strength"))) / 100.0f;
    RT64::HD::reinhardtBrightness = float(std::get<double>(config.get_option_value("hd_reinhardt_brightness"))) / 100.0f;
    RT64::HD::reinhardtModel = std::get<bool>(config.get_option_value("hd_reinhardt"));
    RT64::HD::carrieModel = std::get<bool>(config.get_option_value("hd_carrie"));
    RT64::HD::grass = std::get<bool>(config.get_option_value("hd_grass"));
    RT64::HD::particles = std::get<bool>(config.get_option_value("hd_particles"));
    RT64::HD::grassDensity = float(std::get<double>(config.get_option_value("hd_grass_density"))) / 100.0f;
    RT64::HD::particleDensity = float(std::get<double>(config.get_option_value("hd_particle_density"))) / 100.0f;
    RT64::HD::textures = std::get<bool>(config.get_option_value("hd_textures"));
}

static void add_general_options(recomp::config::Config &config) {
    using EnumOptionVector = const std::vector<recomp::config::ConfigOptionEnumOption>;

    static EnumOptionVector analog_cam_mode_options = {
        {banjo::AnalogCamMode::Off, "Off", "Off"},
        {banjo::AnalogCamMode::On, "On", "On"},
    };
    config.add_enum_option(
        banjo::configkeys::general::analog_cam_mode,
        "Analog Camera",
        "Enables the analog camera.",
        analog_cam_mode_options,
        banjo::AnalogCamMode::Off
    );
    config.add_number_option(
        banjo::configkeys::general::analog_camera_sensitivity,
        "Analog Camera Sensitivity",
        "Sets the sensitivity of the right stick analog camera, if enabled.",
        1, 10, 1, 0, false, 3
    );
    config.add_option_hidden_dependency(
        banjo::configkeys::general::analog_camera_sensitivity,
        banjo::configkeys::general::analog_cam_mode,
        banjo::AnalogCamMode::Off
    );
    static EnumOptionVector camera_invert_mode_options = {
        {banjo::CameraInvertMode::InvertNone, "InvertNone", "None"},
        {banjo::CameraInvertMode::InvertX, "InvertX", "Invert X"},
        {banjo::CameraInvertMode::InvertY, "InvertY", "Invert Y"},
        {banjo::CameraInvertMode::InvertBoth, "InvertBoth", "Invert Both"}
    };
    config.add_enum_option(
        banjo::configkeys::general::third_person_camera_invert_mode,
        "Invert Camera",
        "Inverts the camera controls for the third person camera if it's enabled. <recomp-color primary>Invert X</recomp-color> is the default and matches the original game.<br /><br />If analog camera is off, only the <recomp-color primary>Invert X</recomp-color> setting will take effect.",
        camera_invert_mode_options,
        banjo::CameraInvertMode::InvertX
    );
    static EnumOptionVector first_person_invert_mode_options = {
        {banjo::CameraInvertMode::InvertNone, "InvertNone", "None"},
        {banjo::CameraInvertMode::InvertX, "InvertX", "Invert X"},
        {banjo::CameraInvertMode::InvertY, "InvertY", "Invert Y"},
        {banjo::CameraInvertMode::InvertBoth, "InvertBoth", "Invert Both"}
    };
    config.add_enum_option(
        banjo::configkeys::general::first_person_invert_mode,
        "Invert First Person View",
        "Inverts the camera controls in first person view. <recomp-color primary>Invert Y</recomp-color> is the default and matches the original game.",
        first_person_invert_mode_options,
        banjo::CameraInvertMode::InvertY
    );
    static EnumOptionVector flying_and_swimming_invert_options = {
        {banjo::CameraInvertMode::InvertNone, "InvertNone", "None"},
        {banjo::CameraInvertMode::InvertX, "InvertX", "Invert X"},
        {banjo::CameraInvertMode::InvertY, "InvertY", "Invert Y"},
        {banjo::CameraInvertMode::InvertBoth, "InvertBoth", "Invert Both"}
    };
    config.add_enum_option(
        banjo::configkeys::general::flying_and_swimming_invert_mode,
        "Invert Flying & Swimming",
        "Inverts the controls for swimming and flying. <recomp-color primary>Invert Y</recomp-color> is the default and matches the original game.",
        flying_and_swimming_invert_options,
        banjo::CameraInvertMode::InvertY
    );
}

template <typename T = uint32_t>
T get_general_config_enum_value(const std::string& option_id) {
    return static_cast<T>(std::get<uint32_t>(recompui::config::get_general_config().get_option_value(option_id)));
}

template <typename T = uint32_t>
T get_general_config_number_value(const std::string& option_id) {
    return static_cast<T>(std::get<double>(recompui::config::get_general_config().get_option_value(option_id)));
}

banjo::NoteSavingMode banjo::get_note_saving_mode() {
    // Retain the legacy exported ABI without exposing an unrelated game setting.
    return banjo::NoteSavingMode::On;
}

banjo::CameraInvertMode banjo::get_camera_invert_mode() {
    return get_general_config_enum_value<banjo::CameraInvertMode>(banjo::configkeys::general::camera_invert_mode);
}

banjo::CameraInvertMode banjo::get_third_person_camera_mode() {
    return get_general_config_enum_value<banjo::CameraInvertMode>(banjo::configkeys::general::third_person_camera_invert_mode);
}

banjo::CameraInvertMode banjo::get_flying_and_swimming_invert_mode() {
    return get_general_config_enum_value<banjo::CameraInvertMode>(banjo::configkeys::general::flying_and_swimming_invert_mode);
}

banjo::CameraInvertMode banjo::get_first_person_invert_mode() {
    return get_general_config_enum_value<banjo::CameraInvertMode>(banjo::configkeys::general::first_person_invert_mode);
}

banjo::AnalogCamMode banjo::get_analog_cam_mode() {
    return get_general_config_enum_value<banjo::AnalogCamMode>(banjo::configkeys::general::analog_cam_mode);
}

uint32_t banjo::get_analog_cam_sensitivity() {
    return get_general_config_number_value(banjo::configkeys::general::analog_camera_sensitivity);
}

template <typename T = uint32_t>
T get_graphics_config_enum_value(const std::string& option_id) {
    return static_cast<T>(std::get<uint32_t>(recompui::config::get_graphics_config().get_option_value(option_id)));
}

static void add_sound_options(recomp::config::Config &config) {
    config.add_percent_number_option(
        banjo::configkeys::sound::bgm_volume,
        "Background Music Volume",
        "Controls the overall volume of background music.",
        100.0f
    );
}
template <typename T = uint32_t>
T get_sound_config_number_value(const std::string& option_id) {
    return static_cast<T>(std::get<double>(recompui::config::get_sound_config().get_option_value(option_id)));
}

int banjo::get_bgm_volume() {
    return get_sound_config_number_value<int>(banjo::configkeys::sound::bgm_volume);
}

static void add_graphics_options(recomp::config::Config &config) {
    using EnumOptionVector = const std::vector<recomp::config::ConfigOptionEnumOption>;
    static EnumOptionVector cutscene_aspect_ratio_mode_options = {
        {banjo::CutsceneAspectRatioMode::Original, "Original", "Original"},
        {banjo::CutsceneAspectRatioMode::Clamp16x9, "Clamp16x9", "16:9"},
        {banjo::CutsceneAspectRatioMode::Full, "Expand", "Expand"},
    };
    config.add_enum_option(
        banjo::configkeys::graphics::cutscene_aspect_ratio_mode,
        "Cutscene Aspect Ratio",
        "Sets the aspect ratio limit for cutscenes. Cutscenes have been adjusted to work in <recomp-color primary>16:9</recomp-color>, which is the default option. Wider aspect ratios may show details that weren't meant to be on-screen.",
        cutscene_aspect_ratio_mode_options,
        banjo::CutsceneAspectRatioMode::Clamp16x9
    );    
}

static void set_control_defaults() {
    using namespace recompinput;

    // Left shoulder -> C Down | Backwards eggs / zoom out
    set_default_mapping_for_controller(
        GameInput::C_DOWN,
        { 
            InputField::controller_analog(SDL_GameControllerAxis::SDL_CONTROLLER_AXIS_RIGHTY, true),
            InputField::controller_digital(SDL_GameControllerButton::SDL_CONTROLLER_BUTTON_LEFTSHOULDER)
        }
    );

    // Right shoulder -> C Up | Forwards eggs / first person
    set_default_mapping_for_controller(
        GameInput::C_UP,
        { 
            InputField::controller_analog(SDL_GameControllerAxis::SDL_CONTROLLER_AXIS_RIGHTY, false),
            InputField::controller_digital(SDL_GameControllerButton::SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)
        }
    );

    // North button -> C Left | Talon trot / camera left
    set_default_mapping_for_controller(
        GameInput::C_LEFT,
        { 
            InputField::controller_analog(SDL_GameControllerAxis::SDL_CONTROLLER_AXIS_RIGHTX, false),
            InputField::controller_digital(SDL_CONTROLLER_BUTTON_NORTH)
        }
    );

    // East button -> C Right | Wonderwing / camera right
    set_default_mapping_for_controller(
        GameInput::C_RIGHT,
        { 
            InputField::controller_analog(SDL_GameControllerAxis::SDL_CONTROLLER_AXIS_RIGHTX, true),
            InputField::controller_digital(SDL_CONTROLLER_BUTTON_EAST)
        }
    );

    // R3 -> L | Unused in BK but can be used in mods
    set_default_mapping_for_controller(GameInput::L, { InputField::controller_digital(SDL_GameControllerButton::SDL_CONTROLLER_BUTTON_RIGHTSTICK) });
}

static void set_control_descriptions() {
    using recompinput::GameInput;
    for(auto axis:{GameInput::Y_AXIS_POS,GameInput::Y_AXIS_NEG,GameInput::X_AXIS_POS,GameInput::X_AXIS_NEG})recompinput::set_game_input_description(axis,"Move your character using the original game controls.");
    recompinput::set_game_input_description(GameInput::A,"Jump, confirm selections and perform the original context actions.");
    recompinput::set_game_input_description(GameInput::B,"Use your character's original attack.");
    recompinput::set_game_input_description(GameInput::Z,"Original game action button.");
    recompinput::set_game_input_description(GameInput::L,"Original game control; native behavior is preserved.");
    recompinput::set_game_input_description(GameInput::R,"Original game control. Also recenters the added mouse and D-pad orbit offset.");
    recompinput::set_game_input_description(GameInput::START,"Pause the game or skip supported cutscenes.");
    for(auto button:{GameInput::C_UP,GameInput::C_DOWN,GameInput::C_LEFT,GameInput::C_RIGHT})recompinput::set_game_input_description(button,"Original game control; built-in camera modes and actions remain available.");
    recompinput::set_game_input_description(GameInput::DPAD_UP,"Look upward with D-Pad Camera enabled; navigate menus normally.");
    recompinput::set_game_input_description(GameInput::DPAD_DOWN,"Look downward with D-Pad Camera enabled; navigate menus normally.");
    recompinput::set_game_input_description(GameInput::DPAD_LEFT,"Orbit left with D-Pad Camera enabled; navigate menus normally.");
    recompinput::set_game_input_description(GameInput::DPAD_RIGHT,"Orbit right with D-Pad Camera enabled; navigate menus normally.");
}

banjo::CutsceneAspectRatioMode banjo::get_cutscene_aspect_ratio_mode() {
    return get_graphics_config_enum_value<banjo::CutsceneAspectRatioMode>(banjo::configkeys::graphics::cutscene_aspect_ratio_mode);
}

void banjo::init_config() {
    std::filesystem::path recomp_dir = recompui::file::get_app_folder_path();

    if (!recomp_dir.empty()) {
        std::filesystem::create_directories(recomp_dir);
    }

    recompui::config::GeneralTabOptions general_options{};
    general_options.has_rumble_strength = true;
    general_options.has_gyro_sensitivity = false;
    general_options.has_mouse_sensitivity = false;

    auto &general_config = recompui::config::create_general_tab(general_options);
    add_general_options(general_config);

    auto &graphics_config = recompui::config::create_graphics_tab();
    add_graphics_options(graphics_config);
    graphics_config.add_percent_number_option("hd_lighting", "Dynamic Lighting", "Stable world lighting with a soft player-following fill light, reconstructed from matching scene depth. Disabled by default for stable native lighting; enable to experiment.", 0.0);
    graphics_config.add_percent_number_option("hd_light_shafts", "Atmospheric Light Shafts", "Depth-occluded sun/moon beams in supported outdoor stages. Uses rasterized scene depth, follows the camera and native clock, and scales with HD Effects Quality. Zero disables. Experimental and off by default. Independent of shadow direction; off-screen occluders are unavailable.", 0.0);
    graphics_config.add_percent_number_option("hd_bloom", "Bloom", "Soft glow around bright pixels. Set to zero to disable.", 20.0);
    graphics_config.add_percent_number_option("hd_shadows", "Real-time Contact Shadows", "Stable local depth contact shading near visible surfaces. Planar actor/stage shadows supply silhouettes independently. Experimental and off by default.", 0.0);
    graphics_config.add_percent_number_option("hd_ao", "Ambient Occlusion", "Subtle creases and contact shading using existing depth samples. No additional full-screen pass. Disabled by default to avoid depth-related shimmer and GPU overhead.", 0.0);
    const std::vector<recomp::config::ConfigOptionEnumOption> effects = {{0,"Performance","Performance"},{1,"Balanced","Balanced"},{2,"High","High"}};
    graphics_config.add_enum_option("hd_effect_quality", "HD Effects Quality", "Balanced reduces bloom, light-shaft and shadow sampling. Performance lowers GPU cost further. High uses more samples. Performance is the stable default.", effects, uint32_t(0));
    graphics_config.add_bool_option("hd_leaves", "Procedural Leaves", "Add small animated leaf clusters to reviewed leafy side surfaces. Roots follow the native mesh transform.", true);
    graphics_config.add_percent_number_option("hd_leaf_density", "Leaf Density", "Amount of bounded procedural leaf detail on leafy side surfaces.", 35.0);
    graphics_config.add_percent_number_option("hd_forest_mist", "Forest Ground Mist", "Slow, soft terrain-anchored mist layers in the Forest of Silence. Depth tested and drawn before the HUD; bounded quality-dependent geometry. Zero disables.", 30.0);
    graphics_config.add_percent_number_option("hd_floor_reflections", "Stone Floor Sheen", "Subtle environment reflections on reviewed stone floors. Roughness preserves the castle mood; no hardware raytracing. Zero disables.", 22.0);
    graphics_config.add_percent_number_option("hd_wet_ground", "Wet Ground", "Patchy wet highlights on reviewed outdoor ground, preserving grass colour and the native texture. Zero disables.", 25.0);
    graphics_config.add_bool_option("hd_water", "Enhanced Water", "Animated ripples, view-angle sky/canopy reflections and soft highlights on reviewed water textures. Lightweight environment approximation; no off-screen object tracing.", true);
    graphics_config.add_percent_number_option("hd_water_strength", "Water Reflections", "Strength of the water's environment reflection and highlights; the original transparency is preserved.", 35.0);
    graphics_config.add_bool_option("hd_framebuffers", "HD Framebuffer Images", "Use exact-image HD replacements for stable CPU-drawn 2D screens. Live game, reflection and transition framebuffers remain current at render resolution.", true);
    graphics_config.add_bool_option("hd_intro_castle", "HD Intro Castle", "Detailed castle model in the opening flyover and its native reflected view. Camera timing remains original.", true);
    graphics_config.add_bool_option("hd_title_logo", "HD Title Logo", "High-resolution Castlevania Recompiled artwork with the original title placement and fade.", true);
    graphics_config.add_bool_option("hd_malus", "HD Malus", "HD body using the native animation. Opening-scene hands, violin, bow and alternate props remain native to preserve their precise grip and timing.", true);
    graphics_config.add_bool_option("hd_skeleton_ape", "HD Giant Ape Skeleton", "Detailed Forest boss using native per-part animations and lighting. Original club, collisions, attacks and limb-break logic remain native.", true);
    graphics_config.add_bool_option("hd_stage_shadows", "Stage Planar Shadows", "Soft directional shadows from opaque stage walls and architecture onto visible level surfaces. Excludes actors, props, foliage, water and menus; no ray tracing. Experimental and off by default because visible-geometry coverage can change with the camera.", false);
    graphics_config.add_percent_number_option("hd_stage_shadow_strength", "Stage Shadow Strength", "Strength of bounded planar architecture shadows. Zero disables.", 22.0);
    graphics_config.add_bool_option("hd_skeletons", "HD Skeletons", "Replace regular skeleton warriors with the detailed model using native bone animations. Original weapons and boss models are retained.", true);
    graphics_config.add_bool_option("hd_mouse_camera", "Mouse Camera", "Mouse orbit input runs before the native camera obstruction solver. Preserves normal, action and boss camera modes. Adjust sensitivity with Camera Rotation Speed.", true);
    graphics_config.add_bool_option("hd_dpad_camera", "D-Pad Camera", "Use the D-pad to orbit the current camera mode. R recenters the added orbit offset; menu D-pad controls remain available.", true);
    graphics_config.add_percent_number_option("hd_camera_speed", "Camera Rotation Speed", "Rotation speed for mouse and D-pad orbit input.", 50.0);
    graphics_config.add_bool_option("hd_actor_shadows", "Soft Actor Shadows", "Animated planar silhouette shadows for characters and actors on visible receiving ground. Clipped to level surfaces; uses rasterization without ray tracing. Experimental and off by default.", false);
    graphics_config.add_percent_number_option("hd_actor_shadow_softness", "Actor Shadow Softness", "Softness of projected actor silhouettes; shadows soften as actors rise above the receiving surface.", 45.0);
    graphics_config.add_percent_number_option("hd_actor_shadow_strength", "Actor Shadow Strength", "Opacity of projected character and actor shadows.", 32.0);
    graphics_config.add_bool_option("hd_trees", "Volumetric Trees", "Layer wind-animated, alpha-cutout canopy cards on reviewed tree sprites. Uses their HD foliage texture, bounded geometry and distance fading. Leaf Density controls canopy richness.", true);
    graphics_config.add_percent_number_option("hd_reinhardt_brightness", "HD Reinhardt Brightness", "Scale the HD model’s native lighting without adding emission. Default 80% keeps pale fur and metal from overpowering the scene.", 80.0);
    graphics_config.add_bool_option("hd_reinhardt", "HD Reinhardt", "Use the supplied textured HD warrior with the original game animations, lighting and fog. Falls back to the original model while assets are loading.", true);
    graphics_config.add_bool_option("hd_carrie", "HD Carrie", "Use the supplied HD Carrie model when its animation and texture assets are ready. Turn off to use the original model.", true);
    graphics_config.add_bool_option("hd_draw_distance", "Extended Draw Distance", "Increase native model visibility limits by 50% without changing fog or projection. Extends loaded geometry only; turn off to retain native visibility limits.", true);
    graphics_config.add_bool_option("hd_grass", "Reactive Grass", "Generate wind-animated blades on reviewed turf textures and near-horizontal terrain. Grass bends around the player and springs back. Distance and geometry budgets limit cost.", true);
    graphics_config.add_percent_number_option("hd_grass_density", "Grass Density", "Density of procedural grass near the camera; distant blades shrink out smoothly.", 50.0);
    graphics_config.add_bool_option("hd_particles", "Forest Particles", "Subtle drifting motes above approved grassy terrain, depth-tested against the scene. Disabled in menus and non-grassy areas.", true);
    graphics_config.add_percent_number_option("hd_particle_density", "Forest Particle Density", "Amount of local floating motes. Low values keep the scene clear.", 35.0);
    graphics_config.add_bool_option("hd_textures", "HD Textures", "Automatically use generated Upscayl Lite 4x replacements.", true);
    graphics_config.add_bool_option("hd_capture", "Asynchronous Texture Capture", "Capture texture memory through a bounded background writer. A full queue retries later instead of waiting for disk.", true);
    graphics_config.add_bool_option("hd_capture_2d", "Capture Text, Logos and 2D Assets", "Include rectangle-drawn fonts, title logo tiles, menu artwork and HUD textures in automatic capture and upscaling. Palette and alpha are preserved.", true);
    const std::vector<recomp::config::ConfigOptionEnumOption> budgets = {
        {0, "AfterPlay", "After play"}, {1, "Background", "Background"}, {2, "Fast", "Fast (after play)"}
    };
    graphics_config.add_enum_option("hd_upscale_budget", "Upscayl GPU Budget", "After play defers GPU upscaling until the game closes. Background permits small menu-only batches and pauses during gameplay. Fast also waits until the game closes to avoid GPU contention. Completed replacements remain available in every mode. Uses Upscayl Lite.", budgets, uint32_t(0));
    for (const auto* id : {"hd_light_shafts", "hd_draw_distance", "hd_stage_shadows", "hd_stage_shadow_strength", "hd_skeleton_ape", "hd_intro_castle", "hd_title_logo", "hd_malus", "hd_forest_mist", "hd_floor_reflections", "hd_wet_ground", "hd_skeletons", "hd_mouse_camera", "hd_dpad_camera", "hd_camera_speed", "hd_actor_shadows", "hd_actor_shadow_softness", "hd_actor_shadow_strength", "hd_trees", "hd_reinhardt", "hd_reinhardt_brightness", "hd_carrie", "hd_lighting", "hd_bloom", "hd_shadows", "hd_textures", "hd_capture", "hd_capture_2d", "hd_grass", "hd_grass_density", "hd_particles", "hd_particle_density", "hd_ao", "hd_effect_quality", "hd_leaves", "hd_leaf_density", "hd_water", "hd_water_strength", "hd_framebuffers"}) {
        graphics_config.add_option_change_callback(id, [](auto, auto, recomp::config::OptionChangeContext context) {
            if (context == recomp::config::OptionChangeContext::Permanent) apply_hd_options();
        });
    }


    set_control_defaults();
    set_control_descriptions();
    recompui::config::create_controls_tab();

    auto &sound_config = recompui::config::create_sound_tab();
    add_sound_options(sound_config);
    const std::vector<recomp::config::ConfigOptionEnumOption> latency = {{0,"Low","Low (32 ms)"},{1,"Balanced","Balanced (50 ms)"},{2,"Stable","Stable (80 ms)"}};
    sound_config.add_enum_option("audio_buffer", "Audio Buffer", "A small reserve helps absorb scheduling spikes. Stable adds latency for machines that still crackle.", latency, uint32_t(1));
    auto applyAudio=[] { auto value=std::get<uint32_t>(recompui::config::get_sound_config().get_option_value("audio_buffer"));RT64::HD::audioBufferMs=value==0?32u:(value==2?80u:50u); };
    sound_config.add_option_change_callback("audio_buffer", [applyAudio](auto,auto,recomp::config::OptionChangeContext context){if(context==recomp::config::OptionChangeContext::Permanent)applyAudio();});


    recompui::config::create_mods_tab();

    recompui::config::finalize();
    // Apply the stability fallback once to existing configurations too. A marker
    // preserves later deliberate opt-ins instead of resetting them every launch.
    const auto stabilityMarker=recomp::get_config_path()/"hd-stability-defaults-v1";
    if(!std::filesystem::exists(stabilityMarker)) {
        auto& stable=recompui::config::get_graphics_config();
        std::error_code ec;
        const auto original=recomp::get_config_path()/"graphics.json";
        if(std::filesystem::exists(original))std::filesystem::copy_file(original,recomp::get_config_path()/"graphics.before-stability-v1.json",std::filesystem::copy_options::none,ec);
        for(const auto* key:{"hd_lighting","hd_light_shafts","hd_shadows","hd_ao"})stable.update_option_value(key,0.0);
        for(const auto* key:{"hd_actor_shadows","hd_stage_shadows"})stable.update_option_value(key,false);
        stable.update_option_value("hd_effect_quality",uint32_t(0));
        if(stable.save_config()){std::ofstream marker(stabilityMarker);marker<<"1\n";}
    }
    const auto upscaleMarker=recomp::get_config_path()/"hd-upscale-stability-v1";
    if(!std::filesystem::exists(upscaleMarker)) {
        auto& stable=recompui::config::get_graphics_config();
        std::error_code ec;
        const auto original=recomp::get_config_path()/"graphics.json";
        if(std::filesystem::exists(original))std::filesystem::copy_file(original,recomp::get_config_path()/"graphics.before-upscale-stability-v1.json",std::filesystem::copy_options::none,ec);
        stable.update_option_value("hd_upscale_budget",uint32_t(0));
        if(stable.save_config()){std::ofstream marker(upscaleMarker);marker<<"1\n";}
    }
    apply_hd_options();
    applyAudio();

}
