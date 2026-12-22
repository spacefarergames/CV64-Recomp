# Castlevania 64 HD Recomp 2.0

This release replaces the former implementation in `spacefarergames/CV64-Recomp` with the native CV64Recomp-based HD project. Install into a fresh folder; preserve old saves separately and do not copy legacy plugins or executables into it.

## Added

- Native runtime based on DankZoneStudios/CV64Recomp, with upstream widescreen, input, mod and display interpolation support.
- Independently selectable HD Carrie, Reinhardt, regular skeletons, Giant Ape Skeleton, Malus and intro castle rendering.
- A bundled 15,677-entry texture library and automatic Upscayl Lite background capture/upscaling.
- Reactive grass, surface-anchored leaves, bushier tree cards, distant forest foliage, slow particles and ground mist.
- Soft actor silhouettes and stage structural/contact shading without requiring ray tracing.
- Animated water, environment sheen on reviewed floors/wet ground, adjustable depth lighting, bloom and AO.
- Mouse/D-pad orbit integrated with native camera modes and movement recentering.
- HD publisher/title artwork, gothic launcher styling, full-width fades, widescreen book backgrounds and display-rate UI/HUD/dialogue interpolation.

## Fixed and refined

- Solid Forest of Silence terrain no longer disappears from stage-shadow collection because it uses coverage-alpha antialiasing.
- Wall/cliff contacts receive light-direction-independent soft edge shading on a finer world-anchored grid.
- Static shadow masks are cached with bounded quality and distance budgets.
- Native UI replacement metadata is adopted consistently to prevent partial HD/native state swaps.
- Audio packet resampling preserves continuity and underrun recovery ramps rather than introducing abrupt edges.
- Background texture work yields under render/audio pressure; model geometry and mip chains are prepared ahead of visible use.
- The defunct Note Saving control is removed.

## Texture archive

All 15,677 packed textures were resized to 70% of their previous width and height; native transparency is restored after resizing. Character atlases remain unchanged. Lossless Deflate is read per entry by RT64. The RTZ is **1,001,493,220 bytes**, approximately **48% smaller** than the preceding 1.92 GB pack. New captures continue through the Lite pipeline and can be bundled later.

## Validation and limits

Development checks include native scene fixtures, captured model animation frames, archive-only replacement binding, texture dimension/coverage/CRC checks and focused geometry/worker tests. Scene sweeps sample selected entries; they do not establish that every event, boss phase, camera angle or hardware configuration has been exhaustively tested. Report regressions with a reproducible location and settings.

Stage effects shade eligible visible static geometry within bounded ranges. Water/floor reflections approximate an environment and do not include off-screen actors. Mist is a bounded layered approximation. HD models follow original rigid parts, so clothing and silhouette details can differ from the native model. Performance depends on the GPU and chosen generation/effect budget.

No ROM or player save data is included. Supply your own supported USA 1.0 ROM.
