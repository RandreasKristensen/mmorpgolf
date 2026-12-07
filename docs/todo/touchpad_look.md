# R looking at what I aim at

From the owner (2026-12-01). Read [gameplay rules](../gameplay_rules.md) (the address
look) first.

## Orchestration

One Opus orchestrator owns this file, gives each part to a Sonnet implementer
(one writer at a time in its tree; read-only reviewers alongside), reviews
every diff against AGENTS.md and runs the checks. When built, record the outcomes in the gameplay rules and delete this file.

- Owns: `src/game/address_view.*`, the look half of `src/game/address_play.cpp`.
- Shared: `src/game/game_tuning.h` and `assets/play/tuning/player.json`
  (other todos add fields there), the content hash.

## R looks at what I aim at

**Today:** R turns between two fixed framings (`target_look`, `down_look`):
up is 90 degrees down the line at -6 degrees pitch whatever the club. For a
putt that is far over the hole and the ball is out of view; a putter never
needs to look up like that.

**Change (owner, 2026-12-01):** no putter special case and no flag. R looks
along the stance's aim line at the point it would send the ball: the nearer of
the club's stock carry and the hole's distance along that line. The pitch
follows from the eye height and that point. When the ball and that point both
fit in the view, it frames both with the ball near the bottom edge; when they
do not (any full shot), the point wins. So a putt looks at the hole with the
ball in view, a wedge into a green looks at the green, and a drive looks down
its landing area. A golfer laying up, playing a dogleg or aiming off for wind
or break looks where they aim; T and the right-click aim at the view's
centre, so the look never undoes the aim. `address_target_yaw_degrees` and
`address_target_pitch_degrees` go if nothing else reads them.

Tests project through the address camera: on a fixture green, R on a 5 m
putt puts the hole near the screen centre and the ball on screen; a full shot
centres the point at the club's carry; a wrong sign of pitch or yaw must fail.

## Checks

The test triad from AGENTS.md.
