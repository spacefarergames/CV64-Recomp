# Castlevania 64 HD Recomp 2.0.4

Spacefarer Retro Remasters | Stability and performance update

Download **Castlevania64-HD-Recomp-2.0.4-Windows-x64.zip**, extract the whole ZIP to a writable folder and run **Launch Castlevania 64 HD Recomp.cmd** or **CV64Recompiled.exe**. Import your own **Castlevania USA 1.0** ROM. No ROM or player saves are distributed. The complete HD pack, models, portable runtime and **Upscayl Lite** worker are bundled.

## Stability and slowdown fixes

- **Conservative defaults:** Performance quality; experimental shafts, depth lighting, contact shading, AO and added actor/stage shadows disabled. Native game lighting/shadows provide the supported default.
- **Existing profiles updated once:** old settings are backed up as `graphics.before-stability-v1.json`. A marker preserves later deliberate opt-ins. Other display/model/texture preferences are retained. Back up your full saves/settings folder before upgrading.
- **Geometry attachment:** actor-shadow interpolation removes movement normal to the current receiver plane. Previous heights/slopes no longer pull the interpolated grid away from that plane.
- **Shafts separated from shadows:** enabling shafts no longer rotates actor shadows or changes surface-light direction/tint. View-dependent stage shadows remain experimental and off by default.
- **GPU contention safeguards:** Upscayl defaults to After play, including a one-time upgrade of existing profiles with a settings backup. Fast jobs wait until exit; Background mode pauses during gameplay or missing/stale performance telemetry. Already bundled replacements remain available. Material profiles rebuild only when files change; replacement updates avoid rescanning the full menu map for every batch.
- **Reduced rebuild spikes:** foliage lattices are evicted individually rather than clearing the whole cache. Performance mode reduces leaf/canopy work using stable spatial roots.
- **Complete updated pack:** **29,257 replacements**, **12,425 more than 2.0.3**. The RTZ is **1,194,195,598 bytes**, uses per-entry Deflate/streaming, and passes its complete manifest/CRC audit. All 2.0.3 entries and the scarf repair are preserved.
- **Presentation:** actual 2.0.4 default-profile screenshots, refreshed README/notes and version branding; earlier galleries retained. The 41-setting RecompLauncher profile includes the new defaults.

## Upgrading and validation

Extract to a fresh folder; preserve a backup of saves, settings and custom overrides. Portable users can transfer their own data after backup. Managed profiles retain their data directory. No separate texture-pack download is needed.

Native scene/camera and migration checks are sampled on Direct3D12 and Vulkan; see `docs/release-validation-2.0.4.json` and the stability guide. Earlier sparse monitoring measured 18 ms versus 17 ms median present intervals and removal of added shadow-generation work in the tested scenes. These are limited observations, not a controlled FPS benchmark or universal performance guarantee. Optional effects are not claimed to be stable throughout every level/view.

The Vulkan texture-to-buffer readback repair from 2.0.3 is retained. Native fog, collision and game timing are unchanged. RecompLauncher integration is included; the published launcher profile targets [the existing catalog page](https://recomplauncher.com/game/cv64-recomp); catalog refresh timing is controlled by RecompLauncher. Only Windows x64 is distributed.

Players need the Windows player ZIP. The backend corresponding-source archive is supplied separately for licensing/source purposes. SHA256SUMS covers both archives.
