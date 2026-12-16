# Calm the picture while moving

Owner request (2026-12-13): investigate the noisy shimmer during first-person
walking and camera turns, including texel splatting. These are investigation
ideas, not a decision to replace the renderer. Read [rendering rules](../rendering_rules.md)
and [development procedures](../development.md) before implementation.

## Goal and first investigation

Keep the chunky 360-line picture and the 1989 camcorder character, with a calmer
world underneath. The owner sees repeated pixel jumps during walking and
turning both in fine vegetation (trees, leaves and grass) and along object and
material boundaries, notably fairway and bunker edges. Investigate both fine
coverage and large continuous edges; this is not only a texture-detail problem.
A capture is still needed to separate leaf cutouts, thin geometry, surface
shading, material-overlay boundaries and tree representations. The owner finds
the water reflections noticeably more stable: use those as an existing example.
Analog noise is a secondary diagnostic control, not the presumed cause.

- [ ] Start with close and distant leafy trees, bare twigs, rough blades and
  mown turf. Use slow walking and slow turns that reproduce repeated pixel
  changes; inspect details inside crowns as well as their outer silhouettes.
- [ ] Add diagonal and curved fairway/bunker borders, close and distant, viewed
  at grazing angles. Check whether the edge itself steps between pixels or its
  neighbouring grass/detail flickers; inspect material-overlay depth ordering
  only if captures show overlap artifacts. Do not assume z-fighting.
- [ ] Replay identical stationary, walking and turning views through the raw
  scene, camcorder, tape and final TV outputs. Use diagnostic captures rather
  than adding player-facing switches that bypass the required picture pipeline.
- [ ] Compare with interlace twitter, grain and wobble individually suppressed
  in the diagnostic output. `tape.twitter` currently deliberately flickers
  isolated one-line brightness detail, independently of tape wear.
- [ ] Separate geometry coverage (grass, foliage, branches, distant objects),
  surface shading (turf fibre, textures, wet highlights), representation changes
  (tree images and mirror ground levels), and intentional signal noise.
- [ ] Include a distant ball, flagsticks, a tree silhouette, rough, fairway and
  water; repeat with wind held still to distinguish camera instability from
  actual animation. Preserve a repeatable camera path for comparisons.

Entry points: `src/renderer/renderer_scene.cpp`, `framebuffer.h`,
`camcorder_pass.h`, `tape_pass.h`, `tv_pass.h`, `picture_size.h`,
`assets/picture/picture.json`, and `assets/picture/shaders/`.
Reuse `tooling/picture_check/picture_rig.h` and the existing motion checks.

## Existing water reflection work to reuse

Confirmed in `src/renderer/reflection_pass.cpp` and
`assets/picture/shaders/water.frag`:

- The reflection pass renders a source with twice the width and height of its
  destination, then resolves it with `glBlitFramebuffer(..., GL_LINEAR)`.
  This supplies four source samples per destination texel. The destination
  itself is quarter scene resolution in each dimension.
- `snap_reflection_crop` (`src/renderer/water_crop.cpp`) aligns capture crops to
  the full reflection image's texel grid. A changing crop does not arbitrarily
  change that grid's sampling density or phase. This is not a world-locked
  gameplay camera and cannot alone eliminate perspective shimmer.
- Reflection lookups integrate a bounded screen footprint as well as unresolved
  wave slopes. The resulting image is deliberately filtered and roughness can
  broaden it further.
- `tooling/picture_check/water_crop_check.cpp` already compares small camera
  movements against a finer reflection reference.

These mechanisms are verified in code; their individual contribution to the
owner's perceived improvement has not been isolated. Test them separately.
The transferable first experiment is finer source sampling followed by a resolve
at the existing scene resolution. Do not copy the quarter-resolution destination
or water's roughness blur into the main picture. The main view already has a
fixed framebuffer grid, so reflection crop snapping is not a missing camera snap.

## Candidate approaches, in suggested order

### 1. Reuse the reflection sampling approach, resolving to 360 lines

- [ ] Prototype spatial supersampling before the camcorder: draw a finer scene,
  average its coverage and colour into the existing scene-sized picture, then
  run the normal camcorder -> tape -> overlay -> TV pipeline.
- [ ] Start by comparing the existing reflection resolve approach with the main
  view on the same vegetation and fairway/bunker borders. Keep scene composition,
  camera path and final 360-line output matched; include the existing unsmoothed
  scene as a control.
- Expected benefit: material boundaries and thin edges contribute partial coverage instead of abruptly
  switching between present and absent. The displayed pixel grid stays chunky.
- Hard parts: extra shading, geometry and framebuffer cost; choosing a resolve
  filter that calms edges without washing out contrast or losing the ball.
  Zoom, cropped mirrors, screen derivatives and all pixel-size floors must use
  deliberately chosen sampling footprints. Simply raising `scene_lines` changes
  the art direction and is not this experiment.
- Alternative to assess: multisample anti-aliasing for geometric edge coverage.
  Ordinary MSAA does not by itself filter all procedural shading or alpha-cutout
  detail, so it may leave much of the grass and foliage noise intact.

### 2. Filter unresolved vegetation detail where it is generated

- [ ] Inspect leaf/twig cutouts, grass coverage and turf fibre against their
  projected pixel footprints first. Check texture minification and tree-image
  sampling separately from mesh edges. Reuse and improve existing filtering
  before introducing another representation; water is secondary here.
- [ ] Check whether small motion repeatedly crosses binary cutout/hash thresholds
  or changes which tree representation/view is sampled. These are hypotheses
  to test, not established causes. Aim for stable average foliage coverage as
  detail becomes too fine to resolve, without thinning crowns or removing grass.
- Expected benefit: remove sparkle at its source, retaining detail when the
  picture can resolve it. Keep sample positions and procedural seeds fixed in
  the world; camera movement must not regenerate them.
- Hard parts: oblique ground footprints, foliage transparency and thin coverage,
  wind, and preserving brightness as details become unresolved. Specular detail
  needs its energy spread into a broader highlight rather than simply removed.
  A world-fixed hash alone does not guarantee stable screen coverage.
- Existing work to examine: `terrain.frag`'s `turf_fibre`, `grass_blade.vert`,
  `tree_leaf.glsl`, `tree_impostor_renderer.h`, and `water.frag`. Existing grass
  and tree walking checks compare against finer reference renders.

### 3. Accumulate scene samples across frames

- [ ] Consider temporal anti-aliasing only after measuring the spatial options.
  Reproject earlier scene samples into the current view and reject invalid
  history. Apply this before the analog effects; do not accumulate tape grain,
  twitter, HUD or menus.
- Expected benefit: steadier edges and shading without paying for every spatial
  sample in the same frame.
- Hard parts: depth/history rejection when surfaces become visible, camera cuts,
  course loads, independent zoom/mirror histories, and motion of golfers, carts,
  wind-blown foliage and the ball. Camera motion alone cannot describe all of
  those movements. Avoid ghost trails, smeared pixels and a disappearing ball.
  Projection jitter must also agree with culling, picking and overlays.

### 4. Texel splatting as a separate feasibility experiment

[Dylan Ebert's paper](https://arxiv.org/html/2603.14587v1) and
[reference implementation](https://github.com/dylanebert/texel-splatting)
render cubemaps from fixed probe origins and project their texels as world-space
quads. Stable sampling from those origins addresses perspective pixel creep.
A single snapped gameplay camera cannot stabilize every depth in perspective.

- [ ] Assess whether this look suits a recorded golf course before planning a
  renderer replacement. Start with a bounded static scene if pursued.
- Potential benefit: shading texels remain anchored while the player turns and
  moves inside a probe cell; a stronger change than filtering screen pixels.
- Hard parts documented by the paper: surfaces hidden from a fixed probe must
  come from another view, where shimmer can return; probe-cell transitions need
  blending. Animated geometry, specular materials and probe level of detail
  remain further work in the paper.
- Project-specific difficulties: large outdoor visibility, foliage coverage,
  moving balls and golfers, water reflections, haze, zoom and mirror views,
  repeated scene captures, probe storage and invalidation. The reference uses
  compute shading; it is not directly compatible with our OpenGL 3.3-only
  requirement. A compatible implementation needs its own design and profiling.
- Multiple cameras are only part of the method. The stable probe origins,
  sampling, reconstruction and handling of newly visible surfaces are essential.

## Acceptance and decisions

- [ ] Judge success by fewer distracting pixel changes in vegetation and less
  crawling along fairway, bunker and object edges during the same slow movement,
  while retaining crown density, grass detail and the true boundary positions.
  Include movement within one tree representation so passing a distance-switch
  check alone cannot count as fixing the complaint.
- [ ] Show matched motion comparisons to the owner, not only still screenshots.
  A calmer image must retain readable balls and pins, foliage coverage, wet
  highlights, the intended chunky grid and the camcorder character.
- [ ] Measure GPU time, frame-time consistency and memory on the owner's machine;
  report the visual benefit beside its cost. Test main, zoom and mirror views.
- [ ] Extend existing rendered motion checks for the component actually changed.
  Include newly revealed surfaces, camera turns, moving objects and history resets
  if a temporal or probe-based method is introduced.
- [ ] Choose the smallest approach that gives a convincing improvement. Twitter
  strength is a separate art-direction decision; filtering cannot be judged
  fairly while deliberate flicker is mistaken for unstable geometry.

When implemented, record the chosen behavior beside its rendering code and in
rendering rules, remove rejected experiments, and delete this todo once resolved.
