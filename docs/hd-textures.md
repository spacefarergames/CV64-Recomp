# Automatic HD textures

Upscayl Lite 4x captures and replaces textures while the game runs. The first encounter with an asset uses the original until its replacement finishes. World cutouts retain their original coverage. Identified HUD tiles use bilinear coverage and real edge-color padding to soften stair steps and avoid black fringes; AI does not invent their alpha masks.

Graphics > Upscayl GPU Budget defaults to Background: small tiles, below-normal priority and an adaptive pause when frame or audio deadlines slip. Fast finishes sooner but uses more GPU time. After play waits for the game to close. The worker never blocks game rendering on a GPU upscale.

The portable release keeps its configuration and `hd` cache beside the executable. Without `portable.txt`, the application uses `%LOCALAPPDATA%/Castlevania64HDRecomp`. The release includes a prepared RTZ library; locally captured originals, ROMs and saves are not part of the distribution.

Material hints are generated from original decoded texels. A texture is not excluded just because its first capture was used by a 2D draw; hashes can be shared with world geometry. The renderer still requires a gameplay camera, depth-tested perspective geometry and a near-horizontal surface before generating grass. `hd/material-overrides.json` accepts per-hash `turf`, `leaves`, `tree`, `stone`, `water` or `none` overrides. Green alone cannot identify every painted prop or every water surface, so level profiles need native visual review.

Lighting, AO and contact shadows use the visible scene depth. Water reflections approximate the environment and do not reflect off-screen objects. All effects have individual graphics settings.


HUD capture hints are stored as `*.v5.hud.json`. An offline HUD-only refresh uses:

```text
python tools/hd_textures.py --root HD_FOLDER --binary UPSCAYL_BINARY --models UPSCAYL_MODELS --model upscayl-lite-4x --hud-only
```

Existing upscales are reused when their source/model fingerprint matches. Coverage upgrades do not rerun the GPU model. State and replacement manifests are published per completed batch; a busy Windows reader defers publication for retry. Background coverage migrations are bounded to eight assets per scan. The RTZ is regenerated from the committed manifest. Unsupported raw-TMEM fallback layouts remain native to avoid invalid replacements.

Supported raw-TMEM captures use separate replacement identities for each palette, tile layout and sample size. Older captures migrate through `raw-view-aliases.json`; their original bytes remain intact. A decoded HD view is selected only when its exact replacement is available, otherwise the renderer continues using the native raw texture. This prevents one palette's artwork from appearing in a different view.

Reviewed `stone` textures drive **Stone Floor Sheen** only on horizontal perspective geometry; matching wall textures stay matte. The lookup accepts the texture cache hash for raw TMEM tiles as well as decoded material hashes. **Wet Ground** applies patchy restrained sheen to reviewed outdoor ground. Both preserve alpha, blending and depth and avoid sampling frame history. Water profiles include the reviewed Underground Waterway caustic surface; colour-only classification does not reliably recognise it. Water/stone reflections are environment approximations, without reflected actors or off-screen geometry.

**Forest Ground Mist** is independent of grass/particle toggles and uses soft intersecting, depth-tested terrain-local layers in map 0 (Forest of Silence). Quality caps are 32/64/96 patches. Drift is slow, density fades near the player and at distance, no depth is written, and world layers are inserted before HUD/UI. This approximates a fog volume with bounded raster geometry. Zero strength disables it. Balanced/High AO adds four diagonal samples at a second radius to bring out recesses; Low retains the original four-neighbor path.

## Startup and live streaming

Generated packs use explicit manifest paths. Manifest parsing and path preparation run in the background; the renderer adopts that prepared database without rereading the pack or recursively scanning every texture. Recently visible textures take priority over unrelated metadata during live updates, with bounded batches and nonblocking cache locks. Original textures stay visible while replacements stream. Separate user-installed mods keep their existing priority and loading path.

Actor atlases include precomputed BC3 mip chains. A source-content fingerprint rejects stale DDS caches and falls back to PNG. Only the selected player model is loaded; enemy and cutscene assets load when needed. These changes reduce startup work and transfer size, but first-time GPU upscaling and hardware contention can still cause delays.


The opening lake is identified separately from gameplay water. It uses slow UV ripples, a restrained night-sky Fresnel tint and soft warm highlights. The existing mirrored castle draw receives a small animated distortion, preserving the native reflection, water alpha, blending and depth. No reflected-view render pass or ray tracing is added. Water Effects and Water Strength control these additions.

The native normal and outlined fullscreen fade paths anchor their rectangle and scissor edges to the widescreen viewport. Their original fade colors, opacity calculation and timing remain native; alignment is restored after drawing.


## Native menus

Replacement descriptors, dimensions, UV scale, mip flags and half-texel shifts use one render-frame cache snapshot. Background streaming can publish a completed texture without mixing its metadata with an earlier descriptor.

`assets/hd-ui-preload.json` lists reviewed book and pause-menu hashes. Available replacements preload asynchronously and retain at most 64 MiB of menu assets, with a 256-path cap. Other pack textures continue to stream normally. Missing replacements remain native until generated; the renderer does not block on upscaling. An invalid optional preload profile is ignored without disabling the texture pack.

The native Data/Options book, page bones and backdrop expand horizontally with the selected viewport aspect ratio. The book spine stays shared during page turns; menu text and selection transforms stay native. Original 4:3 mode preserves the original book geometry. This does not stretch gameplay geometry.


## Smooth menu rendering

Native menu logic keeps its original 30 Hz timing. Menu geometry uses stable figure IDs and vertex interpolation, and the renderer interpolates matched UI colors, highlight fades, fullscreen fade opacity and small rectangle movements at the selected display rate. Use Display or Manual 60 in Graphics for 60 FPS on a 60 Hz display. Original refresh mode preserves native presentation.

Matching checks the geometry/render state and source texture hashes. Changed atlas frames and framebuffer-copy textures stay discrete; unmatched, newly created or substantially rearranged text snaps to its correct content. This preserves sharp glyphs and avoids crossfading unrelated menu content. No extra scene render pass or game-logic updates are added.

Fullscreen fades retain a native-sized logical scissor with viewport-relative left/right anchors. Only the fade rectangle overscans. Enlarging the logical scissor would change RT64's full-width viewport detection and temporarily crop world geometry to 4:3 during partial fades.


HUD health/clock/subweapon parts and the independent dialogue-lens pieces have stable interpolation IDs during gameplay. Dialogue/text rectangles use the same guarded display-frame matching; bounded clip changes interpolate with their content. Native health changes, dialogue reveal speed, input handling and gameplay timers keep their original update cadence.

Forest of Silence retains its nearest foliage budgets and adds a deterministic sparse far tier. Grass tiers end at 30/36/45 scene metres, leaf patches at 55 and canopy at 110, subject to visible native source geometry and fog. Extra canopy cards taper with distance, retaining two crossed cards at long range. Quality controls the bounded far-canopy allowance; other maps retain their original range policy.

`tools/refine_hd_textures.py` performs one resumable **Upscayl Lite 4x** pass over the committed HD images, including newly captured assets prepared before the pass. Original inputs remain available; replacement paths and state publish only after completed batches. Source transparency and HUD edge padding are restored after AI color processing. The separate job pauses or restarts its own temporary GPU batch when a game session starts. It rebuilds the RTZ from the committed manifest and verifies archive CRCs before reporting completion. The refinement helper uses Python, Pillow and NumPy; ordinary bundled background capture/upscaling keeps its existing standard-library worker.

`tools/audit_hd_refinement.py --root HD_FOLDER --archive --output audit.json` verifies decoded-dump coverage, completed second passes, exact 4x dimensions against retained HD inputs, manifest equality and RTZ CRCs. Scene sweeps cover selected map entries and day/night views; assets used only by unvisited events or animation states still enter the normal live capture pipeline.

Offline refinement accepts `--batch-size 512 --tile 256 --jobs 2:2:4 --restore-workers 4` for larger batches and parallel loading, GPU processing, saving and coverage restoration. Measure these settings on the target GPU; more processing threads do not always improve throughput. Coverage tasks are grouped within a 32-megapixel output budget, and larger atlases run alone. Completed batches survive a restart; changing these scheduling options does not rerun completed textures or change the Lite model. The ordinary in-game worker retains its smaller background budgets.

Publisher artwork is prepared by `tools/prepare_publisher_logos.py` with the Lite model. It preserves each supplied logo's proportions and recovers transparency from its white matte so the native screen fades do not expose an opaque rectangle. Both logo assets prewarm before character models. Original boot timing and skip behavior remain native.


## Version 2.0 pack and stage shadows

The included pack has 15,677 replacement entries. `tools/resize_hd_pack.py` resized committed images to 70% width and height, restored native transparency and rebuilt a Deflate-compressed RTZ of 1,001,493,220 bytes. Model atlases are separate and unchanged. RT64 memory-maps the archive and decompresses individual entries on request. It does not unpack the complete library at startup. Ordinary background capture adds replacements for assets absent from that library. Not every entry has the same refinement history.

Stage Planar Shadows adds structural projections and soft contact shading at intersecting walls, cliffs and ground. It accepts solid terrain even when coverage-alpha is enabled for antialiasing, and rejects classified water and foliage. Anonymous/static map owners are eligible; actor and item meshes do not become stage casters. Contact strips are world anchored, depth tested, faded by distance and clipped to native receivers. Quality caps patch count and resolution. Cached static masks avoid full rasterization every frame. Actors use the separate Planar Actor Shadows option. No collision or game lighting state is changed.
