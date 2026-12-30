# Atmospheric lighting without hardware ray tracing

Optional experimental effect, introduced in 2.0.3 and disabled by default in 2.0.4.

The [0.8.1 reference](https://github.com/DankZoneStudios/CV64Recomp/releases/tag/0.8.1)
combines directional light, shadows and atmospheric shafts. This implementation
recreates the atmospheric appearance using the ordinary raster renderer.

Graphics → **Atmospheric Light Shafts** controls the effect (default 0% in 2.0.4; zero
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
Actor shadows use their independent direction; shafts no longer change shadow projection.
Large actors retain the bounded original projection. Interpolated scene-camera
reconstruction also accounts for the static world transform.

This is a screen-space approximation. Off-screen occluders are unavailable, and
the effect cannot reproduce complete ray-traced lighting or every reference view.
Beams depend on a visible sky opening along the projected source direction.
[Validation results](release-validation-2.0.3.json) cover native scenes, camera movement,
quality modes, dialogue/fades and pause menus on Direct3D12 and Vulkan. The earlier
Vulkan crash was traced to missing texture-to-buffer readback used by capture,
rather than model preloading. Version 2.0.3 implements the copy, including padded
rows, source regions and destination offsets.

![Native Forest of Silence capture with rasterized moonlight shafts](images/lighting/forest-moonlight.jpg)
