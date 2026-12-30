<p align="center"><img src="assets/castlevania-logo.png" width="560" alt="Castlevania 64"></p>
<h1 align="center">Castlevania 64 HD Recomp | 2.0.4</h1>

<p align="center"><b>SPACEFARER RETRO REMASTERS</b><br>A native PC recompilation. A detailed HD presentation. The original adventure.</p>
<p align="center"><a href="https://github.com/spacefarergames/CV64-Recomp/releases/latest"><b>DOWNLOAD FOR WINDOWS x64</b></a> | <a href="#gallery">Screenshots</a> | <a href="docs/CHANGELOG-2.0.4.md">What's new</a> | <a href="BUILDING.md">Build from source</a></p>

<p align="center"><a href="https://recomplauncher.com/game/cv64-recomp"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a></p>

![Castlevania 64 HD Recomp launcher artwork](assets/menu-background.jpg)

**Version 2.0 replaces this repository's previous implementation with a native recompilation and HD remaster**, based on [DankZoneStudios/CV64Recomp](https://github.com/DankZoneStudios/CV64Recomp). Play the Nintendo 64 adventure with HD character models, an included texture library, widescreen presentation, smooth menus, richer forests and modern camera controls. No emulator is required.

This is an unofficial fan project, unaffiliated with Konami. Supply your own compatible game ROM; no ROM is included.

## New in 2.0.4

**A steadier default presentation, lighter graphics workload, and the complete 29,257-entry HD pack.** The Windows download includes 12,425 additional completed replacements since 2.0.3.

**Stable defaults first.** Performance quality is now the default. Experimental depth lighting, atmospheric shafts, contact shading, ambient occlusion, and added actor/stage shadows start disabled. Native lighting/shadows, HD models, enhanced textures, foliage and water provide the default presentation. Existing profiles receive this change once, with a backup; later deliberate opt-ins are preserved.

**Better shadow attachment.** Optional actor-shadow movement is constrained to the current receiving plane. Shafts no longer rotate shadows or switch surface-light direction/tint. Stage shadows still depend on view coverage and remain experimental rather than being presented as universally stable.

**Avoid competing GPU jobs.** Upscayl now defaults to After play, including existing profiles through a one-time backed-up migration. Fast batches wait until exit. Background batches pause during gameplay and when telemetry is missing or stale. Bundled HD replacements remain available immediately.

**Less camera-related work.** The foliage cache evicts old entries individually instead of clearing and rebuilding everything when full. Performance mode uses smaller leaf/canopy budgets and a stable subset of leaf roots. Their positions stay attached to the original geometry.

![Forest of Silence using the 2.0.4 stable default profile](docs/images/2.0.4/forest-default.jpg)

<table><tr><td width="50%"><img src="docs/images/2.0.4/maze-default.jpg" alt="HD character in Maze Garden with stable default settings"><br><b>Maze Garden</b> - HD character and foliage with native lighting.</td><td><img src="docs/images/2.0.4/vulkan-default.jpg" alt="Actual Vulkan gameplay capture with the 2.0.4 stable profile"><br><b>Vulkan</b> - verified native gameplay and frame readback.</td></tr></table>

[Release notes](docs/CHANGELOG-2.0.4.md) | [Pack audit](docs/texture-pack-2.0.4-validation.json) | [Stability guide](docs/graphics-stability-fallback.md) | [Validation](docs/release-validation-2.0.4.json)

[Earlier 2.0.3 captures](docs/images/2.0.3), [2.0.2 captures](docs/images/2.0.2) and the HD model gallery are preserved. Optional effects remain available in Graphics, with their limits explained in the stability guide.

## Start playing

1. Download **Castlevania64-HD-Recomp-2.0.4-Windows-x64.zip** from [Releases](https://github.com/spacefarergames/CV64-Recomp/releases/latest).
2. Extract the **whole ZIP** into a writable folder. Do not run the game from inside the archive.
3. Run **Launch Castlevania 64 HD Recomp.cmd** or **CV64Recompiled.exe**.
4. Import your own **Castlevania (USA), version 1.0** ROM when prompted. This is Castlevania 64, not Legacy of Darkness.
5. Open **Graphics** to choose a display rate and adjust individual HD features. **Manual 60** enables a 60 FPS presentation while native game logic keeps its original timing.

The bundled RTZ texture pack is enabled in the fresh portable configuration. Additional textures can be captured and enlarged automatically with **Upscayl Lite** during play. Keep the accompanying folders beside the executable.

**Supported original big-endian ROM SHA-1:** `989a28782ed6b0bc489a1bbbd7bec355d8f2707e`.

**Upgrading:** extract 2.0.4 into a fresh folder. Do not merge the older implementation's executables, plugins or configuration into this native runtime. Preserve a backup of existing saves.

## An HD cast, with native animation

| Model | Integration |
| --- | --- |
| **Carrie** | Detailed textured replacement, native body animation, retained original tassels and controlled head deformation |
| **Reinhardt** | Detailed textured replacement with native movement and adjustable brightness for the gothic lighting |
| **Skeletons** | HD regular enemies with native walking, attacks and jaw motion; original weapons and a native-matched bone palette |
| **Giant Ape Skeleton** | Separate HD boss option, native articulated body and jaw, original club and native per-part lighting |
| **Malus** | HD opening character with the native violin performance, closed-eye artwork during playing and original instrument attachment |
| **Opening castle** | Detailed castle replacement integrated with the intro and its native reflected view |

Character replacements have independent **Graphics** switches. The original game controls movement, combat, timing and collision. HD clothing and replacement silhouettes remain approximations of the native rigs.

## RecompLauncher support

The release retains Reinhardt's red scarf fix introduced in 2.0.1, together with the complete updated RTZ.

The Windows download includes a RecompLauncher profile and the complete texture pack. Easy Setup imports your own USA 1.0 ROM once, then starts the game directly. Launcher-managed saves, settings, mods and background texture caches stay in its data folder across game updates. The launcher exposes 41 display, HD model, world, camera, texture and audio controls.

The catalog listing is being prepared under [Spacefarer Games](https://recomplauncher.com/dev/spacefarergames); inclusion and moderation are separate from the released integration. [Integration details and validation](docs/recomplauncher-support.md). Standalone installation remains available and preserves its existing settings.

## HD model close-ups

Closer in-game camera captures show the replacement textures, faces, clothing and native animation poses. Click a picture for its full resolution. The new player and regular-skeleton captures are **1600 x 900**.

<table>
<tr><td width="50%"><a href="docs/images/2.0/models/carrie-side.jpg"><img src="docs/images/2.0/models/carrie-side.jpg" alt="Close HD Carrie view showing face, clothing and native tassels"></a><br><b>Carrie</b> - face, outfit and retained native tassels.</td><td width="50%"><a href="docs/images/2.0/models/reinhardt-side.jpg"><img src="docs/images/2.0/models/reinhardt-side.jpg" alt="Close HD Reinhardt view showing face and shoulder detail"></a><br><b>Reinhardt</b> - textured face, armor and shoulder detail.</td></tr>
<tr><td><a href="docs/images/2.0/models/carrie-action.jpg"><img src="docs/images/2.0/models/carrie-action.jpg" alt="HD Carrie during a native action animation"></a><br><b>Carrie in motion</b> - a native action pose.</td><td><a href="docs/images/2.0/models/reinhardt-attack.jpg"><img src="docs/images/2.0/models/reinhardt-attack.jpg" alt="HD Reinhardt attacking with the native weapon attachment"></a><br><b>Reinhardt attacking</b> - native weapon attachment and body motion.</td></tr>
<tr><td><a href="docs/images/2.0/models/skeleton-attack.jpg"><img src="docs/images/2.0/models/skeleton-attack.jpg" alt="HD regular skeleton attacking beside HD Carrie"></a><br><b>Regular skeleton</b> - detailed bones and a native attack pose.</td><td><a href="docs/images/2.0/models/ape-front.jpg"><img src="docs/images/2.0/models/ape-front.jpg" alt="Front view of the HD Giant Ape Skeleton"></a><br><b>Giant Ape Skeleton</b> - skull, rib cage and articulated limbs.</td></tr>
<tr><td><a href="docs/images/2.0/models/malus-violin.jpg"><img src="docs/images/2.0/models/malus-violin.jpg" alt="Close HD Malus view during the violin performance"></a><br><b>Malus</b> - clothing and violin-performance detail.</td><td><a href="docs/images/2.0/models/castle-intro.jpg"><img src="docs/images/2.0/models/castle-intro.jpg" alt="HD castle architecture in the opening cinematic"></a><br><b>Opening castle</b> - replacement architecture in the native cinematic.</td></tr>
</table>

[**View all 13 model-detail captures, including additional front, side and attack poses**](docs/HD-MODEL-GALLERY.md).

## A richer castle and forest

| Feature | What it adds |
| --- | --- |
| **HD texture library** | **29,257 replacement entries**, including world textures and supported HUD, font and 2D assets |
| **Live Upscayl Lite** | Asynchronous capture, bounded GPU batches and live updates; originals remain visible until replacements finish |
| **Reactive vegetation** | Varied curved grass, player bending, surface-anchored leaves and bushier crossed-card tree canopies |
| **Forest atmosphere** | Slow local motes, terrain-local ground mist and extended distant foliage in Forest of Silence |
| **Stage contact shadows** | Soft wall/cliff-to-ground shading plus bounded structural projections, including Forest of Silence terrain |
| **Actor shadows** | Soft animated planar silhouettes clipped to eligible visible ground |
| **Lighting and depth** | Adjustable depth-based lighting, bloom and ambient contact shading without requiring RT64 ray tracing |
| **Water** | Animated ripples, restrained highlights and inexpensive Fresnel environment reflections; the intro retains its native mirrored view |
| **Wet and stone surfaces** | Reviewed horizontal stone-floor sheen and patchy wet-ground highlights |

The RTZ uses lossless Deflate compression and reads textures as needed. The pack retains the compact textures prepared at **70% of their previous width and height** for 2.0 and adds the latest completed captures. The complete archive is about **1.01 GB**. Character atlases retain their sizes and prepared compressed mip chains.

## Smoother presentation and useful controls

- **Widescreen:** expanded native book backgrounds and full-width screen fades.
- **Smooth menus and HUD:** guarded interpolation for menu geometry, highlights, HUD and dialogue motion at the selected display rate. Game logic, text reveal and timers keep native timing.
- **Mouse and D-pad camera:** orbit within native camera collision and modes; moving forward smoothly returns toward the selected native view.
- **HD title and publisher artwork:** refreshed title presentation, KONAMI/KCE logos and an additional 2026 recomp credit.
- **Audio resilience:** continuous resampling, adjustable reserve and ramped underrun recovery.
- **Startup and streaming:** background pack preparation, prepared model geometry and BC3 mip caches, prioritized visible textures and bounded UI preloading.
- **Individual settings:** model toggles, vegetation, particles, mist, water, shadows, lighting, bloom and AO. The obsolete Note Saving option is removed.

Enable **Mouse Camera** or **D-pad Camera** in Graphics. D-pad left/right turns and up/down tilts; **R** clears the added orbit while retaining its native action. **Camera Rotation Speed** adjusts sensitivity. Menus and cutscenes release mouse capture.

## Gallery

Actual launcher and in-game captures. Earlier screenshots remain in [docs/images](docs/images).

![Version 2.0 native launcher](docs/images/2.0/launcher.jpg)

<table>
<tr><td><img src="docs/images/2.0/forest.jpg" alt="HD Carrie and forest cliff contact shading"><br><b>Forest of Silence</b> - HD Carrie, vegetation and soft cliff-edge shading.</td><td><img src="docs/images/2.0/castle-wall.jpg" alt="Castle Wall structural shadows"><br><b>Castle Wall</b> - textured architecture and structural shadows.</td></tr>
<tr><td><img src="docs/images/2.0/skeleton-ape.jpg" alt="HD Giant Ape Skeleton"><br><b>Giant Ape Skeleton</b> - the native articulated rig with an HD body.</td><td><img src="docs/images/2.0/malus.jpg" alt="HD Malus playing the violin"><br><b>Malus</b> - the opening violin performance.</td></tr>
<tr><td><img src="docs/images/2.0/reinhardt.jpg" alt="HD Reinhardt"><br><b>Reinhardt</b> - an independent HD player option.</td><td><img src="docs/images/2.0/native-menu.jpg" alt="Widescreen HD book menu"><br><b>Native menus</b> - HD assets and widescreen presentation.</td></tr>
</table>

## Performance and effect limits

Start with **Performance** effects and **Upscayl GPU Budget > After play**. Experimental lighting and added shadows are off by default. Background permits small menu-only batches; Fast waits until the game closes. The included texture library remains available during play. **Sound > Audio Buffer > Stable** provides a larger audio reserve.

Effects use raster geometry and visible depth; no ray-tracing-capable GPU is required. Stage shadows have bounded geometry and distance budgets, and screen-space AO cannot shade unseen surfaces. Water and floor reflections approximate an environment rather than reflecting off-screen actors. Mist uses bounded intersecting layers rather than full volumetric ray marching. First-time generation and hardware contention can still cause delays; lower effects or vegetation density on slower hardware.

## Source, credits and support

- [Build the native runtime](BUILDING.md)
- [Texture pipeline and cache management](docs/hd-textures.md)
- [Version 2.0 notes and validation limits](docs/CHANGELOG-2.0.md)
- [Report an issue](https://github.com/spacefarergames/CV64-Recomp/issues) - include the level, character, GPU, driver, settings and a screenshot when possible.

Thanks to the CV64 decompilation and recompilation contributors, N64Recomp, N64ModernRuntime, RecompFrontend, RT64, Plume, RmlUi, SDL and Upscayl. See [upstream documentation](docs/UPSTREAM-README.md), [COPYING](COPYING), [third-party notices](THIRD_PARTY_NOTICES.md) and [asset attribution](assets/branding-attribution.txt). Dependency patches and build instructions accompany this GPL-3.0 project. Castlevania and its characters belong to Konami.
