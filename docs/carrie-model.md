# HD character and actor models

Graphics provides independent HD Carrie, HD Reinhardt, HD Skeletons and HD Malus controls. Disabling one retains that actor's original model. Gameplay animation selection, collision and hitboxes remain native.

## Player models

The current sources are the owner-supplied Purple Haired Adventurer GLB for Carrie and Frostmane Warrior GLB for Reinhardt. Authored skin weights map onto the native body skeleton; supplied walking/running clips do not replace gameplay animations. Neither source supplies a native-compatible facial expression system. Embedded base-color atlases are used directly. Embedded normal and metallic/roughness maps are preserved but are not currently sampled as PBR materials.

Head and hair regions use rigid head transforms with scale/shear removed. Rigid head vertices interpolate with one decomposed matrix rather than linear per-vertex rotation velocities. Neck blends and body articulation remain skinned. Limb lengths, torso proportions and boot bind frames fit the native skeleton. Native Carrie sleeve tassels and Reinhardt scarf attachments remain visible. Carrie dress sections share the source material palette; native retained cloth uses matched color. Double-sided retained cloth avoids angle-dependent culling.

## Regular skeleton replacement

HD Skeletons replaces only actor ID 0xA8 (regular skeleton warriors). Glass knights, king/boss skeletons and other actor IDs are excluded. The native 18-node hierarchy contains a weapon attachment; 17 body/jaw nodes drive the replacement and the original weapon remains. The supplied unrigged GLB is split at anatomical joints, preserving UVs and adding caps only at new joint cuts. The embedded base-color atlas uses native material lighting and fog. Each rigid part inherits its own submitted native lights, fog and unlit shade color. The supplied brown atlas is mapped to reviewed native skeleton bone-palette statistics, preserving texture detail, black cavities and alpha.

```text
blender --background --python tools/prepare_skeleton_model.py -- SOURCE_GLB PRIVATE_REFERENCE_RIG assets/models/skeleton
```

Replacement opacity follows the native combiner's actual alpha equation. An unused primitive-alpha input no longer makes an opaque skeleton invisible. Native submitted bone matrices drive each camera pass, including reflected views. Originals are hidden only after a valid textured replacement draw exists. Skeleton death can remove joints; cached bind topology retains remaining valid body parts while native detached fragments and weapons remain visible.

The palette step reads `diffuse-source.png` and `palette.json`; repeated runs do not compound the correction. Regenerate the compressed mip chain after a palette change:

```text
python tools/match_skeleton_palette.py assets/models/skeleton
python tools/prepare_actor_texture.py assets/models/skeleton
```

## Malus

Graphics > HD Malus enables the supplied textured replacement for ordinary Malus and opening/title Malus. His unrigged source is divided onto the native 16-body-bone hierarchy. The opening retains native forearms, hands, violin, bow and auxiliary props so the original grip and playing animation remain aligned. Native animated sleeve/coat overlays are hidden with the replaced body to avoid clipping through the HD costume. The opening uses native wrist joins and grips rather than cutting through the supplied HD cuffs. Opening/title violin Malus uses a separate closed-eye atlas. Ordinary gameplay Malus keeps the normal open-eye atlas; both variants stream asynchronously and have distinct texture-cache IDs. Only the two eye regions change. Reflected/fading copies use their own camera passes and native alpha. Source-edge mesh bridges close the moving shoulder and neck/collar seams. The title-screen state publishes actor data after skipping the introduction, so the HD replacement also works on that path. Rigid joint deformation does not reproduce a bespoke smoothly skinned animation rig.

```text
blender --background --python tools/prepare_malus_model.py -- SOURCE_GLB PRIVATE_REFERENCE_RIG assets/models/malus
python tools/prepare_actor_texture.py assets/models/malus
pwsh -File tools/prepare_malus_violin_texture.ps1
python tools/prepare_actor_texture.py --texture diffuse-violin assets/models/malus
```

Actor atlases include precomputed BC3 mip chains. Content fingerprints reject stale DDS files and retain PNG fallback. Only the selected player model loads; enemy and cutscene assets load when needed.

## Validation and limits

Native checks include the opening violin sequence/title rotation, ordinary Malus at Villa entry, and a controlled regular-skeleton encounter covering movement and death. A 26-map sequential entry sweep completed without a crash. Prior player checks cover movement, turning, attacks, jumping and crouching. These checks do not establish every animation, room or cutscene. Private reference captures stay outside release assets. Compilation alone does not establish animation quality.


## Model loading

A bounded background loader starts when the renderer is set up. Completed assets publish independently and their atlases upload ahead of visible actor draws, including the intro and title. A fingerprint-validated `model.cvhd.bin` cache avoids repeated JSON parsing. JSON remains the source of truth and the loader falls back to it when the cache is missing, stale or invalid. DDS source checks and native model fallback remain available. Rebuild caches with `python tools/prepare_hd_model_cache.py MODEL_DIRECTORY` after editing model JSON; the supplied actor/castle exporters also do this.

## Intro castle and title

**HD Intro Castle** replaces only native castle display list 0x0600fc70 in intro asset 0x69, including its original mirrored view. The supplied 30,000-triangle castle is fitted to the native vertical extent; camera paths, timing, moon, clouds, water and surrounding native terrain remain native. The source base-color texture uses the native material/fog path; source PBR maps are not added to the renderer.

**HD Title Logo** uses the owner-supplied Castlevania Recompiled artwork upscaled to 1784x792 with Upscayl Lite 4x, retaining alpha and the native logo transform/fade. A separate high-resolution credit reads “2026 — Recomp by Spacefarer Retro Remasters” beneath the existing copyright and Nintendo notices. The original notices are retained.

```text
blender --background --python tools/prepare_intro_castle.py -- CASTLE_GLB assets/models/castle
python tools/prepare_actor_texture.py assets/models/castle
python tools/prepare_title_art.py --binary UPSCAYL_BINARY --models UPSCAYL_MODELS
python tools/prepare_actor_texture.py assets/models/title-logo assets/models/title-credit
```
