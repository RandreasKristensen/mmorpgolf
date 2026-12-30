# Next deploy: the live database becomes `mmorpgolf`

The Maincloud database keeps its old name, `golfpp`, until the next release, so
the released game (which asks for `golfpp`) keeps working (owner, 2026-12-07).
A database has one name, so the switch happens with the deploy itself:

1. Build the release from this tree with `assets/play/online.json` `database`
   set to `mmorpgolf`, and the same name in `server/README.md` and
   `server/hosting.md`.
2. Publish the module to the live database under its current name `golfpp`.
3. Rename it: `spacetime rename --to mmorpgolf <identity> --server maincloud`
   (the identity from `spacetime list --server maincloud`); its data and
   accounts stay.
4. Release the build. Older builds can no longer reach the server.

The game's PRIVACY opens https://mmorpgolf.com/privacy/, so deploy the website
first (`mmorpgolf-website/docs/operations.md`), once support@mmorpgolf.com receives
mail. Repeating deletions made before the rename takes `--deleted-on golfpp`
([privacy](../privacy.md)).
