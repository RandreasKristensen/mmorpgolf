# The mmorpgolf server

Online mmorpgolf talks to a SpacetimeDB database built from `server/mmorpgolf_module`.
The official one is `golfpp` on Maincloud (renamed `mmorpgolf` with the next deploy, `docs/todo/next_deploy.md`). Owners run their own from the
release's server package (`mmorpgolf-server-<version>.zip`, built by
`tooling/release/build_release.ps1`), whose README is `hosting.md`: starting
a server, choosing who may sign in, pointing the game at it, watching it and
browser sign-in are there. This file is building the module and running the
official server.

The server plays by the game's own rules (it compiles the game's code and
content in), decides shots, scores, XP and collectibles, and keeps every
account's online progress. Online and offline progress never mix.

## What you need

- **The SpacetimeDB CLI, version 2.19.0**, the version of the module's bindings
  (`SPACETIMEDB_CPP_VERSION` in `mmorpgolf_module/CMakeLists.txt`); `hosting.md`
  names it too. Install and pick it as `hosting.md` says.
- **The Emscripten SDK, 5.0.7**, which builds the module to WebAssembly. Newer
  ones cannot build it on Windows: SpacetimeDB 2.19's CLI looks for `emcc.bat`,
  which Emscripten 6 no longer ships.

  ```
  git clone https://github.com/emscripten-core/emsdk
  cd emsdk
  emsdk install 5.0.7
  emsdk activate 5.0.7
  ```

Commands below run from the repository root. Where they differ, PowerShell is
shown first, then Bash.

## Build and publish the module

```powershell
. <emsdk>\emsdk_env.ps1
spacetime build --module-path server/mmorpgolf_module
spacetime publish mmorpgolf --server local --bin-path server/mmorpgolf_module/build/lib.wasm
```
```bash
source <emsdk>/emsdk_env.sh
spacetime build --module-path server/mmorpgolf_module
spacetime publish mmorpgolf --server local --bin-path server/mmorpgolf_module/build/lib.wasm
```

with a local server started (`spacetime start`) and set up as `hosting.md`
says. The module embeds core tuning, rewards and the scripted hub. Imported
courses are immutable table packages; changing or adding a course requires an
owner SDK upload rather than republishing the module. Native CMake builds
compile retained packages without GIS acquisition. Seed after publication:

```powershell
python tooling/course_package/seed.py --server http://127.0.0.1:3000 --database mmorpgolf --packages assets/world/course_packages --uploader build/release/client_bridge/x86_64-pc-windows-gnu/release/mmorpgolf-course-upload.exe
```

The seeder uses the existing CLI owner login without printing its token. Local
`tooling/net/dev.ps1` runs compilation and seeding automatically. Core/protocol
changes still require a matching module and client release.

## Maincloud

The official server:

```
spacetime login
spacetime publish golfpp --server maincloud --bin-path server/mmorpgolf_module/build/lib.wasm
spacetime call golfpp admin_set_config <issuer> <client id> false <secret> false --server maincloud
```

with SpacetimeAuth's issuer, the game's client id and a link secret of its own
(the last `false` is `allow_god`: never `true` here; each a quoted string, written as in `hosting.md`, step 3),
never the local one. Republishing keeps its settings and progress: the secret
is set once per database, not per release. Usage and energy are on the
database's Maincloud dashboard (`docs/performance.md`).

A release: publish the module, then hand out the installer and the server
package built from the same commit (`tooling/release/build_release.ps1`,
`tooling/README.md`). Players with an older game are told to update it (below).

## After changing tables or reducers

A game plays only on a server with the same `protocol_version`
(`src/game/net_types.h`), which the module reports in its `server_protocol`
view; on any other it shows "UPDATE THE GAME". So bump `protocol_version`
with every change to the module's tables, views or reducers, and generate the
game's client bindings from the module:

```
spacetime generate --lang rust --bin-path server/mmorpgolf_module/build/lib.wasm --out-dir net/client_bridge/src/module_bindings
```

then rebuild the game. Players need the build that matches the server.

The next check is `server_content_hash`, a separate view so `server_protocol`
stays readable by older games. Before account or room subscriptions, the game
compares its startup gameplay fingerprint with the module's embedded content.
Different tuning, progression, items, fonts or course JSON shows "THIS SERVER
USES DIFFERENT CONTENT" and disconnects. CRLF and LF agree. Republish the
module after changing gameplay content and give players the same files;
restart the game after editing them. Presentation assets and `online.json`
do not affect compatibility; offline play does not need a matching server.

## For mmorpgolf development

`.\tooling\gb -m` starts a local server, publishes the module with anonymous
logins on and opens two anonymous clients; `.\tooling\gb -x` stops them and
the server (`tooling/README.md`).
