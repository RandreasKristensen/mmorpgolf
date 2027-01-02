# Update the dependencies

Versions were checked on 2026-12-31; look for newer patch releases before starting.
Read [development procedures](../development.md) first, and
[networking rules](../networking_rules.md) before step 5.

Do one step at a time and finish its checks before the next, so a failure points at
one update. Commands run from the repository root unless a step says otherwise.
Each step is a good point for the owner to commit. Remove a step when it is done, and
this file when all are.

| Dependency | Now | Target |
|---|---|---|
| Rust crates in `net/client_bridge/Cargo.lock` | locked | newest compatible |
| Pillow / numpy / scipy | 11.2.1 / 2.4.4 / 1.17.1 | 13.0.0 / 2.6.0 / 1.18.1 |
| SDL3 / SDL3_mixer | 3.4.20 / 3.2.4 | 3.4.22 / 3.2.6 |
| GLM (releases; MSYS2 already has 1.0.3) | 1.0.1 | 1.0.3 |
| nlohmann/json | 3.11.3 | 3.12.0 |
| PicoSHA2 | unversioned copy | 1.0.1 |
| SpacetimeDB CLI, C++ bindings, Rust SDK | 2.10.2 | 2.19.0 |
| Emscripten | 4.0.21 | 7.0.5 |
| keyring | 3.6.3 | 4.2.0 |
| Rust / CMake / Python | 1.99.0 / 4.3.2 / 3.13.2 | 1.101.0 / 4.5.2 / 3.13.18 |
| Inno Setup / LLD | 6.7.3 / 23.1.6 | 6.7.4 / newest in MSYS2 |

## 1. Rust crates (security)

The locked `rustls`, `rustls-webpki`, `webpki-roots`, `serde_json`, `tokio`, `url`
and `rustix` have published advisories.

1. In `net/client_bridge`, run `cargo update`. `spacetimedb-sdk` stays at 2.10.2,
   because `Cargo.toml` pins it.
2. Check that `Cargo.lock` has at least `rustls` 0.23.46, `rustls-webpki` 0.103.16,
   `webpki-roots` 1.0.10, `serde_json` 1.0.157, `tokio` 1.53.3, `url` 2.5.9 and
   `rustix` 1.1.6.
3. In the same folder, run `cargo test --locked`.
4. Start the game with `.\tooling\gb -r`. Sign in through the browser, restart, and
   check that it stays signed in.

`zbus` and `zvariant` also have advisories. They are in the lockfile, but
`cargo tree` shows the Linux build does not compile `zbus`.

## 2. Python tooling (security)

Pillow 11.2.1 has many advisories. Only the art and import tools use it.

1. Update Python to 3.13.18.
2. Run `py -3 -m pip install --upgrade pip pillow numpy scipy`.
3. In `tooling/osm_import`, run `py -3 -m unittest test_osm_golf_convert`,
   `py -3 -m unittest test_osm_terrain_quality`,
   `py -3 -m unittest test_osm_water_checks` and `py -3 verify_osm_import.py --all`.
4. Pillow moves two major versions. Run `tooling/art/preview_prop/preview_prop.py` on
   one prop, and `tooling/art/make_icon.py` and `export_logo.py`. Look at the results,
   and do not keep changed art that only differs by re-encoding.

## 3. Native libraries

1. In `tooling/release/build_deps.sh`, set these. The hashes were computed from the
   downloaded archives on 2026-12-31, not taken from a publisher's list:

   | Library | Version | SHA-256 |
   |---|---|---|
   | SDL3 | 3.4.22 | `60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427` |
   | SDL3_mixer | 3.2.6 | `21ae2d101350e0aae075383c01a51aa5a66f18bf87181fd83df1707926b50569` |
   | GLM | 1.0.3 | `6775e47231a446fd086d660ecc18bcd076531cfedd912fbd66e576b118607001` |

2. Update MSYS2 with `pacman -Syu` in its own shell, with no build running. This also
   brings SDL3, SDL3_mixer, LLD and zlib up to date. Run it again if it asks to restart.
3. Run `tooling\check.ps1`.
4. Playtest sound, mouse, touchpad and the PS5 controller.

## 4. Vendored headers

1. Replace `vendor/nlohmann/json.hpp` with the 3.12.0 release's single header
   (SHA-256 `aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63`).
2. Compare `vendor/picosha2.h` with 1.0.1: 19 lines differ. Find out whether any are
   our own changes before replacing it, and keep those that are.
3. Check that both licence texts in `tooling/release/licenses/` still match.
4. Run `tooling\check.ps1`, then `tooling\net\check_determinism.ps1 -Emsdk <emsdk>`:
   the server module compiles these headers too.

`vendor/doctest.h` is our own small test runner, not the real doctest. Leave it.

## 5. SpacetimeDB 2.19.0

The CLI, C++ bindings and Rust SDK must move together.

1. Stop the local server and back up its data folder. Its progress must survive.
2. Run `spacetime version install 2.19.0`, then `spacetime version use 2.19.0`.
3. Replace 2.10.2 with 2.19.0 in:
   - `net/client_bridge/Cargo.toml` (`spacetimedb-sdk`)
   - `server/mmorpgolf_module/CMakeLists.txt` (`SPACETIMEDB_CPP_VERSION`)
   - `server/README.md` and `server/hosting.md`
4. In `net/client_bridge`, run `cargo update -p spacetimedb-sdk`.
5. Build the module and regenerate the Rust bindings with the commands in
   [development procedures](../development.md).
6. Fix what the Rust SDK changed in 2.18, in `client.rs` and `course_upload_main.rs`:
   - Connection callbacks are now `FnMut`.
   - The SDK reconnects by itself, resuming the session and replaying subscriptions.
     Choose one owner for reconnecting, ours or the SDK's. Two at once could leave a
     retired connection alive. A reconnect must still adopt complete room snapshots
     only.
7. Try replacing `connection_jwt_payload` in `server/mmorpgolf_module/src/lib.cpp` with
   `AuthCtx::get_jwt`. The bug it works around looks fixed in the 2.19.0 bindings.
   Remove it only if browser sign-in and anonymous login both work without it.
8. Run `tooling\check.ps1`, `cargo test --locked` in `net/client_bridge`, and
   `tooling/net/online_check` on a new disposable database.
9. Run `tooling\net\dev.ps1` without `-DeleteData`, and check that existing progress
   is still there.
10. Playtest with `.\tooling\gb -m`: stop and restart the server mid-round, and check
    that both clients recover with the right ball, seat and group.

Custom migrations, new in 2.19, are for Rust modules only so far. Ours is C++, so the
additive-change rules stay as they are.

## 6. Emscripten 7.0.5

Do this after step 5. SpacetimeDB 2.19 fixes a module loading problem with `wasm-opt`
that a newer Emscripten may trigger. Whether its C++ bindings support Emscripten 7 is
not confirmed.

1. Run `tooling\net\check_determinism.ps1 -Emsdk <emsdk>` on 4.0.21 first. It must pass
   before the update means anything.
2. In the emsdk folder, run `git pull`, `emsdk install 7.0.5` and `emsdk activate 7.0.5`.
3. Delete the module's build folder, `server/mmorpgolf_module/build`, and rebuild it.
4. Run the determinism check again. If any row differs, go back with
   `emsdk activate 4.0.21` and find out why. Never update the golden shots to make it pass.
5. Publish locally with `tooling\net\dev.ps1` and play a hole online.
6. In `server/README.md`, replace `latest` with the version that passed, so every setup
   uses the same compiler.

If 7.0.5 does not work, try the newest 6.x and write the reason in `server/README.md`.

## 7. keyring 4

Not urgent: no advisory was found for 3.6.3.

1. Read the 4.x changes first. The feature names in `Cargo.toml` and the `Entry` calls
   in `net/client_bridge/src/login.rs` may need changing.
2. Update it, then run `cargo test --locked` in `net/client_bridge`.
3. Check that a player signed in with the old build is still signed in with the new one
   on Windows. macOS and Linux need the same check on real machines.

## 8. Build tools

1. Run `rustup update stable`.
2. Update CMake to 4.5.2 and Inno Setup to 6.7.4. Inno Setup 7 is a new major version,
   and only 6 is approved.
3. Run `tooling\check.ps1`.

## 9. Final check

1. Build a full release with `tooling\release\build_release.ps1`. Install it, then play
   offline and online.
2. Ask the owner to push, then run the release workflow by hand with
   `release_destination: none` to test macOS and Linux.
3. Check the licence list in the release covers the crates that were added.

## Later

- Ubuntu 22.04 builds the Linux release so it runs on older systems. Its standard
  support ends around April 2027: choose a replacement before then.
- Rasterio and pyosmium are approved for the
  [global course pipeline](global_course_pipeline.md), but no code uses them yet.
