More courses

Each needs an invented display name before import (`--display-name`).
Each config chooses tee mats (`world.tee_mats`) and made cart paths
(`cart_paths.made`; false for pure par-3 courses).

Imported 2026-12-29 (OSM ordering inferred where unnumbered; tag refs and pars in OSM,
then re-import): Grassy Field, Quiet Clearing, Bigger Leagues, Middleton, Wide Winds,
Sea Land, Cold Shower, Eastsouthwest, Holiday Park.

Before they ship: picture checks and blip sweeps, and a look at the ponds the
import warns about (`WATER_SHORE_RELIEF`): Bigger Leagues hole 15 (6.1 m),
Cold Shower hole 18 (2.6 m), Sea Land hole 18 (7.6 m), Wide Winds hole 6 (3.1 m).
Accept each real one in its config's `checks.reviewed_water_shores`.

Blocked on the owner:

- [ ] Ledreborg Palace 18 holes (configured as `unnamed_07`): decide whether
  `BUS_STOP_PATH`'s 6 m door reach should allow for the made path's 5.5 m bus
  clearance plus grid rounding on a diagonal bus (its path ends 7.4 m from the door),
  or pick its bus stop another way. Then name it.
- [ ] Ledreborg's 9-hole par 3: map its golf=hole lines (ref, par) in OSM.
- [ ] Lübker's 9-hole Academy: map its golf=hole lines in OSM (the nine unnumbered
  lines in the boundary are the Forest loop).
- [ ] Simon's 6-hole par 3: map its golf=hole lines in OSM.
- [ ] Silkeborg's 6-hole par 3: map its golf=hole lines in OSM.
- [ ] Sæby's 12-hole par 3 (named Yellowgrass): map its golf=hole lines in OSM
  (12 tees on 6 greens: one line per hole, tee to its green).
- [ ] Himmerland Old Course: map its golf=hole lines in OSM.
- [ ] Tag `ref` and `par` on the golf=hole lines of Quiet Clearing (Odder's par 3),
  Middleton (Great Northern's Academy) and Holiday Park (Sæby) in OSM from each club's
  scorecard and course map. Their play order and pars are inferred until then.
- [ ] Map Quiet Clearing and Middleton as their own `leisure=golf_course` areas in OSM,
  apart from their main course's boundary, so each imports from its own boundary with
  plain refs. Then drop their and Holiday Park's `holes` lists from
  `osm_golf_config.json` and re-import them by the new boundaries' ids.
