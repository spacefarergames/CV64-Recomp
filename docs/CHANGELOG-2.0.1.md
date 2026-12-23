# Castlevania 64 HD Recomp 2.0.1

- Add RecompLauncher installation, one-time ROM setup, direct launch and managed update support.
- Bundle the corrected 15,677-entry HD texture archive with the player download.
- Import USA 1.0 ROMs in z64, n64 or v64 byte order, including ZIPs and Unicode paths. Report incorrect inputs without opening the game.
- Keep managed saves, preferences, logs, user mods and asynchronous Upscayl Lite output outside replaceable installation files.
- Expose 39 launcher settings and Open Mods Folder / Open HD Cache actions.
- Load the bundled RTZ baseline without duplicating it into the player's mod folder; user overrides retain precedence.
- Default missing downsampling fields safely when loading partial launcher configuration files.
- Restore Reinhardt's red scarf texture: resizing no longer erases RGB when the native material intentionally ignores its zero alpha. Keep its original animated geometry.

No ROM or save data is included. Standalone launches keep their existing data location and preferences.
