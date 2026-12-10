# Rendering fault prevention

Follow-ups to the tree-image zero-normal fault: catch invalid shader values
before more courses and content are added. Read [rendering rules](../rendering_rules.md)
and [development procedures](../development.md) before implementation.
The current blip investigation remains in [white_blip.md](white_blip.md).

## 1. Sweep every new course before shipping

- [ ] Make `mmorpgolf-picture-check <courses> --blip-sweep` part of course
  acceptance, alongside the existing import and picture checks.
- [ ] Cover the course's holes and representative lighting/weather; retain
  failing views for reproduction with `--capture` and regression with `--captures`.
- [ ] Fail acceptance on non-finite scene pixels. Investigate excessive brightness
  separately so legitimate sun and sky highlights are not treated as faults.
- [ ] Document the command, output and acceptance criteria in development procedures.

## 2. Always-on detection and logging

- [ ] Detect NaN and infinity in scene pixels during normal play and god mode.
  Use an explicit invalid-value reduction; verify that texture formats, filtering
  and mip generation cannot discard a fault before it reaches the detector.
- [ ] Read a small result asynchronously through buffered GPU readback, without
  stalling the render thread. Measure CPU/GPU cost before and after.
- [ ] Log actionable context: course, camera, renderer clock, lighting/weather,
  affected frame and fault count. Rate-limit repeated reports while retaining
  occurrence counts. Keep diagnostic real-world times out of the player UI.
- [ ] In god mode, automatically save a replayable capture of the offending frame,
  using the existing capture path. Match delayed results to that frame's state;
  do not capture a later view and label it as the failure.
- [ ] Test injected NaN/infinity, one-frame faults, repeated faults and clean scenes.

## 3. Shader audit and lint checks

- [ ] Audit normalization, division, roots and powers, especially inputs decoded
  from packed textures or derived from interpolation. Reuse shared guarded
  arithmetic where appropriate and give fallbacks a meaningful direction/value.
- [ ] Add targeted lint checks for enforceable unsafe patterns, with documented
  assumptions for safe uses. Text searches support review; they cannot prove
  arbitrary shader arithmetic safe.
- [ ] Back critical guards with numerical boundary tests and rendered regression
  cases, including zero/near-zero decoded normals and low coverage quantization.

## 4. Contain invalid pixels before spreading effects

- [ ] Resolve the rendering rule's current instruction to fix faults at the source
  and not hide them in the camcorder before adding containment. Recording this
  proposal does not settle that design decision.
- [ ] Proposed behavior: detect/count invalid scene pixels first, then replace
  them with a finite fallback before bloom, smear and exposure can spread them.
  Preserve the original diagnostic evidence and continue fixing source shaders.
- [ ] Test that one injected invalid pixel is reported and cannot contaminate
  neighboring pixels, a column, exposure history or later frames; verify that
  valid HDR highlights remain unchanged.
- [ ] Keep the implementation within the shared OpenGL 3.3 path and measure its
  cost against the rendering budget.

Complete with the applicable unit and rendered checks, retained-capture replays,
and course sweeps. Record implemented behavior in the rendering/development rules
and remove this plan when finished.
