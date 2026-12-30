# Graphics stability and slowdown fallback

Included in the 2.0.4 release.

Repeated camera-motion flicker reports mean the experimental lighting and shadow
paths are not suitable defaults. New profiles use Performance quality and start
with atmospheric shafts, dynamic depth lighting, contact shadows, ambient
occlusion, actor planar shadows and stage planar shadows disabled. Native game
lighting/shadows, HD models and the texture pack provide the default presentation.

Existing profiles receive the same settings once. Their previous graphics file is
backed up as `graphics.before-stability-v1.json` in the profile directory. The
`hd-stability-defaults-v1` marker preserves later deliberate opt-ins instead of
overwriting preferences at every launch. Other display/model/texture settings are
retained.

Shafts no longer rotate actor shadows or select a different surface-light
direction/tint. Optional actor-shadow history is projected onto the current
receiving plane before interpolation, preventing a previous height or slope from
pulling its vertices above/below that geometry. Stage shadows still depend on the
visible geometry set and remain experimental and disabled by default.

Performance mode uses smaller leaf/canopy budgets and a stable spatial subset of
leaf roots. Root positions do not change with the camera or frame number. The
foliage lattice cache now evicts old entries individually instead of clearing and
rebuilding the entire cache when full. This reduces rebuild bursts during camera
movement.

Native checks compare the released 2.0.3 settings with the migrated profile in the
Forest of Silence and Maze Garden, then restart with deliberate opt-ins. Sampling
does not constitute a universal FPS or whole-game stability guarantee. The stable
default is the supported fallback; optional effects can still depend on view
coverage.

GPU upscaling now defaults to After play. A separate one-time migration backs up settings as `graphics.before-upscale-stability-v1.json`; its marker preserves later preferences. Fast also waits until exit. Background batches pause during active gameplay or stale telemetry. The bundled pack loads independently of the worker. Unchanged material profiles no longer rebuild every two seconds, and incremental texture merges avoid rescanning all existing menu mappings.
