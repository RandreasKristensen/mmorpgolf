# Playing in the browser

A web build: the same C++ client compiled with Emscripten, drawing through
WebGL2 (OpenGL ES 3.0 in the browser). Read
[rendering rules](../rendering_rules.md), [content rules](../content_rules.md),
[networking rules](../networking_rules.md) and
[development procedures](../development.md) first.

Most of the work is already done: the server module already compiles `physics`
and `game` with Emscripten, and `tooling/net/check_determinism.ps1` proves its
shots match native ones, so a web client agrees with the server shot for shot.
What is left is the platform layer.

## Decide first (owner)

- [ ] Whether and when. First step if yes: an offline build that boots only
  the hub (`MMORPGOLF_COURSE=practice_ground`, 2.2 MB of assets), to prove the
  shader port and see how memory behaves before the online bridge.
- [ ] Online bridge: SpacetimeDB's TypeScript SDK behind `src/net/stdb_bridge.h`
  (a new dependency to approve), or no online play on the web.
- [ ] The cart radio on the web: drop it, or let the player pick files with
  the browser's file picker.
- [ ] Threads: single-threaded (simplest), or pthreads, which need the page
  served with COOP/COEP headers.

## Why WebGL2 and not WebGPU (settled 2026-12-09)

There is no WebGL3: Khronos has stopped developing WebGL, and WebGPU is its
successor. SDL_GPU has a WebGPU backend in SDL's development branch
([issue #10768](https://github.com/libsdl-org/SDL/issues/10768), closed
2026-11-30), planned for SDL 3.6.0, which has no release date. SDL 3.4.22
(2026-12-01) doesn't include it. Using it means first moving the whole renderer
to SDL_GPU ([sdl_gpu.md](sdl_gpu.md)) and rewriting the shaders, probably in
WGSL, since browsers don't accept SPIR-V. WebGL2 keeps today's GL 3.3 renderer
and runs in every browser now. Look at SDL_GPU again once 3.6.0 has shipped and
been out a few months, as a question about the whole renderer.

## Parts

1. **Build and loop.** An Emscripten preset (SDL3 and SDL3_mixer support it,
   and Emscripten is already approved). The blocking `while (running_)` in
   `src/core/app_loop.cpp` becomes one call per frame
   (`emscripten_set_main_loop` or SDL3's `SDL_AppIterate`), not `-sASYNCIFY`.
2. **Shaders to GLSL ES 3.00.** `shader_source.cpp` swaps `#version 330 core`
   for `#version 300 es` plus precision lines in one place; fix whatever the 69
   shaders then fail on.
3. **GL 3.3 features WebGL2 lacks:**
   - `glBeginConditionalRender` with `GL_SAMPLES_PASSED` (`water_renderer.cpp`,
     `reflection_pass.cpp`): read `ANY_SAMPLES_PASSED_CONSERVATIVE` a frame late,
     or draw without skipping.
   - `glDrawBuffer(GL_NONE)` (`shadow_map_pass.cpp`, `lamp_shadow_pass.cpp`)
     becomes `glDrawBuffers`.
   - `GL_R16` (`grass_tile_store.cpp`) needs an extension not every browser
     has: switch to `R16F` or `R16UI`.
   - `GL_RGB32F` can't be rendered to; float targets need
     `EXT_color_buffer_float`.
   - Timer queries (`gl_timer.cpp`) are mostly missing: the profiler's GPU
     column goes empty on the web.
4. **Files and saves.** Fetch assets per course rather than one bundle
   (courses are 90 MB). Saves go to IDBFS or OPFS with an explicit flush.
   Browsers can evict that storage, so decide how the rule that unreadable
   saves are backed up applies.
5. **Audio.** SDL3_mixer as today. Change the radio's folder and worker thread
   (`radio_feed.h`) to whatever was decided above.
6. **Online.** `net/client_bridge` (Rust, `spacetimedb-sdk` on tokio, `keyring`,
   `open`) won't build for the browser. Implement the same C API in JavaScript
   and call it from C++ through Emscripten. Sign-in becomes a browser redirect,
   and the refresh token moves to browser storage.
7. **Input.** Pointer lock for the mouse. Esc always releases pointer lock and
   fullscreen. Touchpad pinch arrives as ctrl+wheel and has to be stopped from
   zooming the page. Some F-keys belong to the browser.

## Risks to measure

- **Memory:** up to 1.3 GB peak at load (Hedensted) and 471 MiB of GPU memory
  for grass ([performance](../performance.md)). Browser tabs top out around
  2-4 GB, and less on laptops, so large courses may crash a tab until grass
  and meshes get leaner.
- **Draw calls:** each WebGL2 call costs more than native GL. Scene submission
  is already the main CPU cost natively, so crowded online scenes are the
  weak spot.
- **Load:** Himmerland's render-mesh bake takes about 20 s natively; single-
  threaded WASM will be slower. Pre-baked course data or threads.
- **Water:** without conditional rendering, scenes with ponds pay for the
  reflection pass more often.

Fill rate is not a risk: the scene is 640x360 at any window size.

## Done when

The hub and every course run in current Chrome, Firefox and Safari offline
(and online if decided), the visual tour matches the native picture, and frame
times and memory are measured per course in [performance](../performance.md).
