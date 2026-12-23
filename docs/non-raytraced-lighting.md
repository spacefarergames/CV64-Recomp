# Atmospheric lighting without hardware ray tracing

Working-tree addition after 2.0.2. This is not part of the already-published 2.0.2 download.

The [0.8.1 reference](https://github.com/DankZoneStudios/CV64Recomp/releases/tag/0.8.1)
combines directional light, shadows and atmospheric shafts. This implementation
recreates the atmospheric appearance using the ordinary raster renderer.

Graphics → **Atmospheric Light Shafts** controls the effect (default 40%; zero
disables it). **HD Effects Quality** selects 6, 10 or 16 integration samples.
Dynamic Lighting controls the surface fill, and the existing actor/stage shadow
options remain independent. No ray-query or hardware ray-tracing feature is used.

The source is a fixed world-space direction, projected through the camera paired
with the rendered frame. The original game clock blends cool moonlight and warmer
daylight gradually. Source visibility fades continuously as the camera turns.
Visible scene depth masks sky openings; symmetric filtering softens the beams.
There is no animated sampling noise or previous-frame accumulation. Native fog,
game timing and collision are unchanged. Native HUD regions and the lower dialogue
band are excluded. Native dialogue/pause states additionally suppress beams while retaining the clock and world-light tint, and black fades do not generate their own light.

Outdoor profiles cover Forest of Silence, Castle Wall, Villa Yard, Maze Garden,
Castle Keep Stairs and Castle Keep. Enclosed or unreviewed maps have no sky profile.
The existing soft planar actor shadows use the atmospheric direction outdoors;
large actors retain the bounded original projection. Interpolated scene-camera
reconstruction also accounts for the static world transform.

This is a screen-space approximation. Off-screen occluders are unavailable, and
the effect cannot reproduce complete ray-traced lighting or every reference view.
Beams depend on a visible sky opening along the projected source direction.
[Validation results](non-raytraced-lighting-validation.json) record sampled native checks on AMD Radeon graphics with Direct3D12, all quality modes, dialogue/fades and the pause menu. Vulkan currently crashes during model preloading on this machine; the same crash reproduces in the unchanged 2.0.2 build before gameplay. Vulkan runtime compatibility is not claimed.

![Native Forest of Silence capture with rasterized moonlight shafts](images/lighting/forest-moonlight.jpg)
