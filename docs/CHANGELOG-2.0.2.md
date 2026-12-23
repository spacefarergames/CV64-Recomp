# Castlevania 64 HD Recomp 2.0.2 - local development build

- Launcher branding now uses the actual runtime version, matching the bottom version label. The command-line help uses that same version string.
- Analyze the complete current 16,692-entry texture library and ship its material profile. Review 59 changed vegetation candidates, approve six grass/shrub/ivy surfaces and exclude 53 green stone/UI/prop false positives.
- Read RGBA32, intensity-alpha and palette formats correctly when matching procedural foliage color and coverage to native surfaces. Preserve original world geometry and collision.
- Grow grass only on green portions of mixed grass/dirt textures. Evaluate that mask before lighting so night-time shading does not make roots flicker. Exclude character/enemy/effect owners from vegetation.
- Apply updated release material hints to existing caches, preserve explicit player overrides and recover from malformed profile layers without losing valid defaults.
- Reuse seeded material classifications and limit background classification to 16 new textures per scan. Retry busy material-file writes instead of losing an update.
- Copy the current texture worker with each native build, preventing stale worker scripts after recompiling.

Validation: 43 worker tests, native texel/palette and material-layer regression checks, a rendered launcher inspection and eight native scene fixtures with HD Carrie/Reinhardt. Foliage anchor drift was zero in the sampled camera checks. Full-pack classification includes 40 further nonvegetation captures made after the initial 16,652-texture snapshot.

These checks sample scene starts and camera movement; they do not establish that every boss, event, animation or GPU is bug-free. The latest GitHub release remains 2.0.1 until 2.0.2 is published.

## Native captures

![Launcher showing the actual version](images/2.0.2/launcher.jpg)

![Grass follows the painted vegetation in the villa yard](images/2.0.2/villa-foliage.jpg)

![Maze vegetation remains separate from the stone entryway](images/2.0.2/maze-foliage.jpg)
