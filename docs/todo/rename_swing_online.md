# Project rename (internal names pending)

The in-game title is MMORPGOLF, using the owner-approved grass-hill logo
(2026-12-07). The bulk project and repository rename remains on hold; the
SWING ONLINE identifiers below are the original proposal and must be replaced
with the final identifiers before executing those steps. Swing Online was
rejected after its .com and .net redirected to an adult dating site.
A candidate passes when its .com and .net are
free, for sale at a sane price, or at least not pointing anywhere embarrassing,
and its trademark search is clear; pair the title with "golf" where it is
searched. Commit pending work first so the rename lands as its own change.

## Names

| Was | Becomes |
|---|---|
| `golf++` / `GOLF++` (player-facing) | `SWING ONLINE` (logo, titles), `Swing Online` (prose) |
| `golfpp` (targets, files, server, database) | `swing_online` in code and CMake, `swing-online` for files, repo and database |
| `GOLFPP_*` (CMake options, environment) | `SWING_*` |
| `golfplusplus` (repo, folder, pref path, bundle id) | `swing-online` |
| `golf++.exe` / `golf++.app` | `Swing Online.exe` / `Swing Online.app` |

## Trademark

TMview (EU, Denmark): one lapsed MYSWINGONLINE, nothing live. Trademarkia (US):
no SWINGONLINE; SWING ONLINE finds only plain SWING marks, none for games on the
first page. Still to check: tmsearch.uspto.gov (classes 9 and 41, and SWING by
Swing Sports Inc., serial 98777297) and branddb.wipo.int. Before launch, a
lawyer's clearance search and an EU filing (classes 9 and 41) go on
`launch_todo.md`.

## Branding still to do

The grass-hill MMORPGOLF logo is implemented on the main menu and loading
screen; its drawing rules live in `docs/rendering_rules.md`. The name is
`menu.logo.name` in `en.json`, with no subtitle. Website PNGs are exported by
`tooling/art/export_logo.py` (see `tooling/README.md`).

- Confirm the final name and its internal identifiers before the bulk rename.

## Main menu

- The logo sits at the top of the screen.
- Done: the logo's grass fills the whole screen below it, the ground behind
  PLAY, PLAY ONLINE, QUIT and the icons (`draw_menu_ground`); the top of the
  screen is left clear.
- The divot is the words' ground (owner): soil dug out of the grass, lit from
  the upper left like the ball; a ball on a tee marks the selected word.
- Everything on the menu is shaded in blocks of the menu text's font pixel.

## Rename steps

1. Player text in `assets/interface/text/en.json` (title, sign-in pages).
2. `CMakeLists.txt`, `CMakePresets.json`: project, targets, `GOLFPP_*` options,
   the macOS icon.
3. Environment variables read in `src/core/main.cpp`, `startup_options.h`,
   `app.cpp`, `window.cpp`, `gl_loader.h/.cpp`; window and tool titles.
4. Pref path `SDL_GetPrefPath` in `src/core/app.cpp`: saves and settings start
   fresh (move the owner's by hand).
5. Keyring service in `net/client_bridge/src/login.rs`: everyone signs in again.
6. Bridge crate name `golfpp_client_bridge`; regenerate bindings.
7. `server/golfpp_module/` -> `server/swing_online_module/`, `golfpp.wasm`,
   `assets/play/online.json` `database`; bump `protocol_version`.
8. `src/platform/macos/Info.plist.in` (bundle id), `src/platform/windows/golfpp.rc`.
9. Release: `tooling/release/golfpp.iss` (keep its `AppId` so it upgrades),
   `build_release.*`, `build_deps.sh`, `third_party*`, `.github/workflows/release.yml`.
10. Tooling, tests (temp paths, names) and docs: `AGENTS.md`, `README.md`,
    `LICENSE`, `server/*.md`, `docs/*`. Not `docs/ideas.md`.
11. `tooling\check.ps1`, then search for `golf++`, `golfpp`, `golfplusplus`,
    `GOLFPP`: none left.

## Outside the repo

1. Maincloud: publish `swing-online`, then delete `golfpp`. Republish the
   local database.
2. SpacetimeAuth dashboard: the app's display name (client id unchanged).
3. GitHub: rename the repo to `swing-online`, then
   `git remote set-url origin https://github.com/RandreasKristensen/swing-online.git`.
4. Last, with T3, editors and builds closed: rename the folder to
   `swing-online`, delete `build/` and the bridge's `target/` (absolute paths),
   update the T3 project path and move the agents' memory folder.
5. Retake README screenshots that show the old title.
