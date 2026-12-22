# HD dependency changes

The gitlinks retain the selected DankZoneStudios upstream revisions. `apply.cmake` adds the HD changes as reviewable patches, checks already-applied patches in reverse, and fails on conflicts rather than resetting local work.

- `rt64-hd.patch`: bounded texture capture, live replacement merge, scene-depth snapshots, lighting/AO/bloom/contact shadows, native terrain details, water and optional frame export.
- `RecompFrontend-hd.patch`: background pack preparation, HD settings plumbing and animated artwork-based menus.
- `N64ModernRuntime-hd.patch`: validated immutable embedded-ROM registration for optional local builds.
- `cv64-hd.patch`: preserve assembler include paths containing spaces in the old-compiler build.

Run from the root: `cmake -P runtime-patches/apply.cmake`. CMake and the generation script run this automatically. ROMs, generated game C/ELF files and texture caches are deliberately excluded from source control.
