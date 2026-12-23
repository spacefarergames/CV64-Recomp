# Castlevania 64 HD Recomp 2.0.3

Spacefarer Retro Remasters | Native PC HD remaster

Download **Castlevania64-HD-Recomp-2.0.3-Windows-x64.zip**, extract the entire ZIP to a writable folder, then run **Launch Castlevania 64 HD Recomp.cmd** or **CV64Recompiled.exe**. Import your own **Castlevania USA 1.0** ROM. No ROM or player saves are included. Back up saves, settings and custom overrides before updating; use a fresh folder for this distribution.

## New in this release

- **Atmospheric lighting without hardware ray tracing:** world-anchored, depth-occluded sun/moon shafts with native-clock day/night tint. Graphics > Atmospheric Light Shafts defaults to 40%; zero disables. Performance/Balanced/High use bounded sampling. Native dialogue/pause states suppress beams while retaining world-light tint; HUD areas and fades are protected.
- **Vulkan startup/capture crash repaired:** texture-to-buffer copies now use Vulkan image readback instead of dereferencing a nonexistent destination texture. Row pitch, source regions, mip/array selection and destination offsets are retained.
- **Steadier shadows:** world-space actor history avoids receiver-local coordinate jumps; map/normal and teleport guards reject stale history. Bounded distance-based bias reduces depth fighting. Symmetric local contact shading replaces the noisy projected-direction screen-space shadow test.
- **Complete bundled pack:** **16,832 HD replacements**, **140 more than 2.0.2**. The compressed RTZ is **1,009,316,091 bytes**, streams entries on demand and passes its manifest/CRC audit. Existing reviewed foliage hints and the scarf repair are preserved; new unreviewed surfaces receive conservative material hints.
- **Updated presentation:** actual 2.0.3 captures, refreshed README and notes, 2.0.3 branding and the 41-setting RecompLauncher profile. Earlier screenshot/model galleries remain available.

The pack, HD models, portable runtime and **Upscayl Lite** worker are bundled in the player ZIP. The backend corresponding-source archive is supplied separately for licensing. SHA256SUMS covers both archives.

## Validation and limits

See the included validation report and pack audit in docs. Direct3D12 and Vulkan native scene starts/camera movement, effect off/on, quality modes, dialogue, pause and fades are sampled. This is not an exhaustive playthrough or universal GPU/FPS guarantee. Screen-space shafts cannot account for off-screen occluders. Native fog, collision and game timing are unchanged.

RecompLauncher integration and cached ROM setup are included; the catalog listing remains subject to developer submission/moderation. Only Windows x64 is distributed.
