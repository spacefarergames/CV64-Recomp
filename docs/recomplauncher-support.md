# RecompLauncher integration

Profile: [`recomplauncher.json`](../recomplauncher.json). Repository: [spacefarergames/CV64-Recomp](https://github.com/spacefarergames/CV64-Recomp). Windows player release: [v2.0.4](https://github.com/spacefarergames/CV64-Recomp/releases/tag/v2.0.4).

## Installation and updates

The Windows player ZIP places the profile beside CV64Recompiled.exe and includes mods/Castlevania64-HD.rtz, models, runtime libraries and Upscayl Lite. No separate texture download or extraction step is needed. The backend corresponding-source ZIP is developer source, not a game distribution.

Easy Setup invokes `--prepare --game=PATH`, validates the supported USA 1.0 game and caches its normalized ROM. Later starts use `--play`. Successful repeated setup reuses the validated cached copy. Missing or incorrect inputs produce a useful setup error. The game does not include a ROM.

`RECOMPLAUNCHER_DATA` takes precedence over portable.txt. Managed saves use data/saves; settings and the cached ROM use data; mods use data/mods; renderer cache uses data/cache/rt64; live texture generation uses data/cache/hd; logs use data/logs. Installation assets are read-only at runtime. The bundled baseline archive loads directly, with generated and explicit user replacements following it. No old standalone data is silently moved. Back up existing standalone saves before copying them into a new managed installation.

The profile includes 41 settings, graphics API selection and folder actions. Launcher defaults select 60 Hz interpolation and Performance effects with After play upscaling and experimental lighting/shadows off; gameplay timing remains native. Big Picture requests fullscreen. The game contains no independent updater. Standalone no-argument launches retain their launcher and existing data path.

## Verification

The profile is checked against the current published JSON schema. Headless tests cover three ROM byte orders, ZIP imports, Unicode paths, repeat setup without the original file, incorrect inputs, interrupted setup recovery and traversal-safe ZIP handling. Worker tests cover baseline archive deduplication, explicit managed settings paths and retention of material classifications.

Native managed-startup and packaging results are recorded with the release validation. The audited 2.0 texture archive is the baseline; 2.0.1 repairs the scarf RGB while preserving its original entries; 2.0.4 bundles the complete 29,257-entry pack. This does not imply exhaustive scene, hardware or controller coverage.

## Scope and remaining standards

Only a Windows x64 build is distributed. Native Linux/macOS and Proton are untested and are not advertised as supported. This runtime uses SDL2 rather than SDL3. Recomp Achievements is not integrated. The profile identifies the supported N64 cartridge as ND3E; it does not claim Redump verification or invent CRCs. Optional achievements, additional platforms and controller API migration are separate future work.

## Catalog registration

The existing listing is [Castlevania 64 HD Recomp](https://recomplauncher.com/game/cv64-recomp), owned by [spacefarergames](https://recomplauncher.com/dev/spacefarergames). The README badge links directly to it. The release ships the updated profile beside the executable, including `start.opens: game`, all 41 settings and the complete texture pack. RecompLauncher reads release metadata from GitHub; its public catalog may refresh later than publication.

Suggested listing title: Castlevania 64 HD Recomp. Category: Nintendo 64 native recompilation. Summary: Native Castlevania 64 HD remaster with optional animated HD characters, a bundled HD texture library, reactive foliage, soft shadows, animated water, widescreen UI and modern camera controls. Requires the player's own USA 1.0 ROM. Use the existing repository screenshots and artwork; keep the original game credits.

Implementation follows [ADD-SUPPORT.md](https://github.com/elripalda/RecompLauncher/blob/main/docs/ADD-SUPPORT.md) and its developer guide.
