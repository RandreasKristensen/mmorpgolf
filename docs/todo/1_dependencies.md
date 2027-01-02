# Finish the dependency update

The updates are in, except Inno Setup. What is left needs the owner, or other machines.
Remove an item when it is done, and this file when all are.

## By hand on Windows

- [ ] Update Inno Setup to 6.7.4 (it needs the administrator prompt). Inno Setup 7 is a
      new major version, and only 6 is approved.
- [ ] Start the game with `.\tooling\gb -r`. Check that a player signed in with the old
      build is still signed in, then sign in through the browser, restart, and check
      that it stays signed in.
- [ ] Playtest sound, mouse, touchpad and the PS5 controller.
- [ ] Playtest with `.\tooling\gb -m`: stop and restart the server mid-round, and check
      that both clients recover with the right ball, seat and group.
- [ ] Install the release from `build/dist`, then play offline and online.

## macOS and Linux

- [ ] After a push, run the release workflow by hand with `release_destination: none`.
- [ ] On real machines, check that a player signed in with the old build is still signed
      in with the new one (keyring 4 keeps the sign-in).

## Later

- Emscripten stays at 5.0.7 until SpacetimeDB's CLI finds `emcc.exe` on Windows
  (`server/README.md`). Determinism already passes on 7.0.5.
- Ubuntu 22.04 builds the Linux release so it runs on older systems. Its standard
  support ends around April 2027: choose a replacement before then.
- Rasterio and pyosmium are approved for the
  [global course pipeline](global_course_pipeline.md), but no code uses them yet.
