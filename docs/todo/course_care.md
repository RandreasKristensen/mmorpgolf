# Course care: divots, pitch marks, cart tracks, bunker sand

The owner asked for this on 2026-12-21: play leaves marks on the world, and other
players' shots meet them. Swings take divots, and sometimes the turf comes out in
one piece that can be picked up and put back. A sand bottle on the cart fills
divot holes. Pitch marks on greens can be repaired. Carts can drive on greens and
leave tyre marks that affect putts for everyone in that room until they fade.
Bunkers take footprints, cart ruts and shot craters, and can be raked. A cart
stuck in a bunker can be pushed out, with the same requirement as standing a
tipped cart up. How marks form and how long they last depends on the weather.

Read [gameplay rules](../gameplay_rules.md), [networking rules](../networking_rules.md),
[rendering rules](../rendering_rules.md) and [content rules](../content_rules.md)
first. This plan comes before `reputation.md` (`skills.md` section 12): Rep will
later read whether marks were repaired, but this plan does not build Rep.

## Real golf, and the owner's departures

What real golf decides (sources at the end):

- **A ball in a divot hole, a footprint, a rut or a pitch mark is played as it
  lies.** There is no free relief for it (Rule 8 and Rule 12).
- **Replacing a divot is altering the ground (Rule 8.1a(3)).** Doing it where it
  improves the conditions for my next stroke (where I will stand, my swing, or my
  line off the green) costs the general penalty. Anywhere else it is just looking
  after the course. A divot counts as replaced when most of it is in a divot hole
  with its roots down, even if it is not the same divot.
- **Bunker sand may be smoothed to look after the course at any time (Rule
  12.2b).** Smoothing that improves the conditions for my stroke costs the general
  penalty (Rule 8.1a). This includes raking a footprint behind my ball before I
  play it. Once my ball is out of the bunker, I may rake freely.
- **Damage on the putting green may be repaired at any time (Rule 13.1c(2)).**
  That covers ball marks, shoe damage, and scrapes or dents made by equipment. It
  does not cover natural imperfections.
- **Marks change with the weather.** Wet, soft greens take deeper pitch marks.
  Wet sand is firmer and holds footprints more sharply. Moist cool-season turf
  (bent, rye, fescue: Danish courses) comes out as one piece; dry or sandy turf
  breaks up. Each number gets a real source when it is built, or it is called an
  estimate where it lives.

Owner departures. Each needs a name in code or data, documentation where it
lives, and tests:

1. **Carts may be driven onto greens and into bunkers** (`cart.drives_on_greens`).
   Real courses forbid both. The cost is the marks this plan adds, and later Rep.
2. **Tyre marks on a green fade after `marks.green_tyre_seconds`.** Real turf
   takes days to recover. Marks exist only in the room where they were made, and
   offline only until I leave the course.
3. **Pushing a cart out of a bunker needs the cart-righting requirement**
   (`cart_righting.h`: two golfers, or one with Strength level 30 or higher).
4. **Online, marks never outlive their room or their expiry.** They are never
   saved to a course's revision.
5. **Tyre marks on greens cannot be repaired**, although Rule 13.1c allows
   repairing dents from equipment (`marks.tyre_repairable`, false).

## Design

**One mark list, one rule.** A pure module, `src/game/ground_marks.h`, shared with
the server. It holds:

- the `ground_mark` struct: kind, centre, yaw, length, width, depth, when it was
  made, when it expires, and who made it;
- the marks a shot makes (`marks_from_shot`);
- the marks a movement step makes (`marks_from_step`);
- what a mark does to the ground at a point (`mark_at`).

Mark kinds:

| Kind | Made by | Where |
|---|---|---|
| `divot_hole` | a strike that takes turf | fairway, rough |
| `filled_divot` | sand from the bottle | where a divot hole was |
| `pitch_mark` | a landing that dents the green | green |
| `tyre_rut` | a cart's wheels | greens and bunkers in play; elsewhere, wet turf only and drawn only |
| `footprint` | a step | bunker |
| `sand_crater` | a bunker shot, or a ball plugging | bunker |

A raked or repaired mark is deleted, not kept as a new kind.

**Marks change how the ground plays, never its height.** `sample_area` stays the
one surface query, and the ground keeps one height rule. A mark only changes how
the ground plays:

- **Lies.** `ball_on_lie` gains the mark under the ball. The lies grow by data,
  not by new `ball_lie` values:
  - A divot hole is a bare, tight lie (`lies.divot_*`): the face meets the ball
    low and less of it.
  - A filled divot plays like thin sand.
  - A footprint, rut or crater sits the ball down, more sand between face and
    ball (`lies.sand_mark_*`).
- **Roll.** `turf` gains the mark's resistance and pull. A pitch mark or a rut on
  a green slows the ball and turns it with the dent's slope (`marks.*_pull`); a
  rut pulls along itself. This uses the same `(5/7) g sin` term as a slope, with
  a slope taken from the mark's shape, so a rolling ball meets it in the existing
  fixed steps.
- **Landing.** A ball landing in sand marks plugs more readily (`plug_speed`
  scaled by data).

**A shot plays against the marks as they were when it was hit.**
`shot_record` gains `marks`: the room's marks near the hole in play, capped by
`marks.record_max` and ordered by distance from the ball. The server writes this
list as it already writes the snapshot, and clients replay from the record.
`shot_course` carries the list to `simulate_ball`. Marks the shot itself makes
come from its result and its seed (a dice stream of their own,
`shot_dice.h`). The client and the server therefore get the same divot, the same
pitch mark and the same crater. `check_determinism.ps1` gains shots through
marks.

**What decides a divot.** It comes from the delivery: a downward strike whose low
point is past the ball, on fairway or rough, and not off a tee or with the putter.

- **Size** comes from the club's loft, the angle of attack and the swing speed,
  scaled by the turf (`marks.divot_*`).
- **Whether the turf comes out whole** comes from a chance that depends on the
  surface and how wet it is (`marks.divot_whole_*`): wetter holds together, very
  dry breaks up. The shot's seed decides it.
- **A whole divot becomes a `turf_piece`**, a small loose object thrown forward
  along the swing path at a seeded speed. It is a short pure fall onto
  `sample_area`, with no other contacts.
- **A broken divot** is clods, drawn only, which fade out.

**What weather decides.** Every rate reads `weather_state::wetness` (and
temperature where real data supports it) at the time the mark is made:

- divot size and whether it holds together;
- whether a landing leaves a pitch mark, and how deep;
- footprint and rut depth;
- whether cart tracks appear on fairway and rough (wet turf only, drawn only).

Rain wears sand marks away faster (`marks.rain_smooth_*`). Every mark still has a
fixed latest expiry, so rows never pile up.

## Parts

Each part ends green and playtested (see the checkpoints memory). Offline comes
first. Online follows in part 7, built on the same pure rules.

### 0. Owner decisions (2026-12-21)

- **Offline marks are saved, like bodies.** Each mark and turf piece keeps its
  real-time expiry in the save, per course, as `save_data::bodies` does. The
  field is additive, so old saves read it as empty with no version bump.
- **The sand bottle is unlimited, and only on carts.** There is none at par-3
  tees. A golfer who carries their bag can replace whole divots but cannot fill
  holes.
- **Rakes lie beside each bunker, placed by the importer.**
- **Tyre marks on greens only fade.** Repairing them is refused, by the owner's
  decision (`marks.tyre_repairable` stays false). Rule 13.1c would allow it, so
  this is departure 5.
- **Course care pays Fitness XP.** Replacing a divot, filling a hole, repairing a
  pitch mark and raking a mark each pay data XP (`course_care` in `rewards.json`,
  skill `fitness`), through the same award path as walking. Online each award is
  keyed by the mark and the action, so a replay pays nothing. Only marks made by
  someone else, or by me before the current stroke, pay, so nobody farms XP by
  making and fixing their own marks. The amounts are set by the owner.
- **Improving my own lie costs the real penalty (Rule 8.1a, two strokes).**
  Nothing is refused. Replacing, filling or raking within the area of my stance,
  my swing or my line of play from my ball in play adds two strokes to my scored
  ball. The area comes from the same rule geometry as relief. Practice and
  warmup balls carry no penalty.

### 1. The mark model and its effect on play (offline)

- [ ] `src/game/ground_marks.h/.cpp`: the struct, `mark_at`, expiry, the cap, and
  a small spatial lookup. Pure, with no globals.
- [ ] `game_state::marks`. Marks expire in real time. Offline they are kept in
  the save per course with their expiry (`save_data::marks`, `turf_pieces`; an
  additive field). Online they come from the room's rows.
- [ ] Lies: extend `ball_on_lie`, `lie_delivery` and `lie_contact_for` with the
  mark under the ball. Add the tuning (`lies.divot_*`, `lies.sand_mark_*`) to
  `game_tuning.h`, `player.json` and the frozen golden-shot content.
- [ ] Roll and landing: give `turf` a mark's resistance, pull and plug scale.
  `simulate_ball` reads the marks through `shot_course`.
- [ ] Tests: a ball in a divot hole comes off lower and shorter than the same
  shot from fairway; a putt across a rut bends towards it (check both
  directions, so a wrong sign fails); a footprint lie digs more sand; marks
  change nothing once expired.

### 2. Shots make marks

- [ ] `marks_from_shot`: the divot hole from the strike, the `turf_piece` or
  clods, the pitch mark from the first landing on a green over
  `marks.pitch_speed` (scaled by wetness), and the sand crater from a bunker
  strike or a plug. Uses its own dice stream.
- [ ] `turf_piece` as state: its pose, whole or not, and its expiry
  (`marks.turf_piece_seconds`).
- [ ] Tests: same seed, same marks; wetter turf comes out whole more often over a
  seeded sample; tee shots and putts make no divot; and the divot's size grows
  with loft and with a steeper attack.

### 3. Drawing the marks

- [ ] A ground decal batch on the lit path, drawn after the terrain. Small
  instanced quads draped on the ground through `sample_area`, as cart paths are
  draped. This is not a static mesh rebuild: marks are per frame, and the static
  meshes still rebuild only on course load. Each kind is drawn by code: soil for
  a divot hole, sand colour for a filled divot, a ring and dent for a pitch mark,
  flattened stripes for ruts, shoe outlines and craters in sand.
- [ ] Models in `assets/world/props/`, drawn in code (no external art):
  `turf_piece` (a grass top over soil), clods, the sand bottle mounted on the
  cart (`golf_cart.json`), and the rake.
- [ ] Placement tests through the camera: a mark appears where it lies, a rut
  follows the wheel line, and a divot hole is in front of the ball's old spot
  along the line of play.

### 4. Hands: picking up, replacing, filling, repairing, raking

These use the one interaction list (`interactables.h`) and the existing
one-thing-in-hand rule, as for flags (`green_flags.h`). Holding any of these, I
do not address a ball.

- [ ] `turf_piece`: F picks it up. F at a divot hole puts it back, with its roots
  down, as a `filled_divot` that plays like fairway; the hole is deleted. A piece
  can go into any divot hole, as the rules allow. F held lays it down.
- [ ] The sand bottle, unlimited and only on carts: F at any cart's holder takes it. F at a divot hole fills it.
  F at the cart puts it back. Leaving the room puts it back.
- [ ] Repairing a pitch mark: F held at the mark, with the repair tool from my
  pocket, for `marks.repair_seconds`, plays a handling and deletes the mark. Tyre
  marks are not offered (departure 5).
- [ ] Fitness XP for each care action (`course_care` in `rewards.json`), paid
  through `mode_dispatch` offline and by the reducer online. My own marks made
  since my last stroke pay nothing.
- [ ] The rake: F takes it from beside its bunker. While I hold it, walking in
  the bunker with F held smooths every sand mark within `marks.rake_radius`. F
  held outside the bunker lays it down.
- [ ] The Rule 8.1a check (`ground_marks.h`, shared): replacing, filling or
  raking in the area of my stance, swing or line of play from my scored ball in
  play adds two strokes, and nothing is refused. Online the reducer adds them to
  the ball row. Test both sides of the area's edge.
- [ ] The importer places a rake by each bunker (`tooling/osm_import/`). Fix the
  importer, not the generated output. Verify the import with zero errors.
- [ ] Prompts in `en.json`. Sounds made by `tooling/audio/` scripts: a turf
  thump, sand pouring, a rake scraping, a repair tool tapping.

### 5. Movement makes marks: footprints and tyres

- [ ] `marks_from_step` in the shared movement step (`movement_step.h`), so the
  server's `play_move` and my prediction make the same marks:
  - footprints in sand at each stride;
  - tyre ruts where a wheel is on a green or in sand, merged into segments up to
    `marks.rut_segment_meters`, so a pass is a few marks, not one per step;
  - fairway and rough tracks only when wet, and drawn only.
- [ ] Depth comes from wetness and, for tyres, from the cart's speed and how much
  it is sliding (`cart_dynamics`'s slide, so a spinning or sliding cart cuts
  deeper).
- [ ] `cart.drives_on_greens` (departure 1): check nothing refuses a cart on a
  green or in a bunker today, and document it.
- [ ] Tests: driving across a green leaves ruts that a later putt meets; tracks on
  dry fairway do not affect play; one bunker crossing gives a bounded number of
  marks.

### 6. Stuck in a bunker, and pushing out

Built offline (`game/cart_push.h`, `cart_controls::push_n`). A cart is stuck
up a bunker's side, where soft sand's rolling resistance and the slope beat
its motor; on flat sand it still crawls, as `cart_dynamics_tests` requires.
No breakaway resistance was added. Pushing works on any ground (owner,
2026-12-28), so a cart half out of a bunker is pushed the rest of the way;
at its back a tap of F still opens my bag. My figure pushes with both hands
on the roof's end edge, seen in first person.

- [x] F held at my cart pushes it along its heading, up to
  `cart.push_speed_mps`, with offline the righting requirement (Strength 30).
- [ ] Pushing leaves ruts and footprints (it does now through the ordinary
  trails; check it in the playtest).
- [ ] Two golfers pushing: online only (part 7).

### 6b. Playtest fixes (owner, 2026-12-21)

Built: pushing from an end (F braces, W pushes, `cart.push_reach`); the sand
bottle in a holder on the cart's nose, driver's side (`cart.sand_bottle_at`,
the model's `sand_bottle_holder` part; the rear put it beside the bags, where
F would have taken it instead of opening the bag); marks drawn at
`ground_marks_layer` forward of the material overlay (`renderer/depth_layers.h`)
and lifted with distance as the overlay is; greens take divots, repaired by hand.
Tyre tracks (owner, 2026-12-28): ruts come from the rear axle and split where
the cart turns `marks.rut_turn_degrees`; the drawing joins each wheel's ruts
into one smooth strip, so turns have no overlap or notch. On a green a
track is pressed grass with softer shoulders, darker in the wet, and torn turf
where a tyre slid faster than `marks.rut_tear_slide_mps` (`ground_mark::torn`).
It fades in `ground_fade_steps` over its life (the colours are in `lighting.json`).

- [ ] Online pushing: two golfers, or one strong; one weak golfer strains, seen
  by everyone (part 7).
- [ ] Placement test of the bottle through the camera (today the model's holder
  and the data are checked to agree, and the spot to lie against the nose).
- [ ] Picture check for flicker of ruts, pitch marks and footprints near and far.

### 7. Online

- [ ] Server tables (Public, room-scoped, indexed by room), with an expiry
  schedule like `body_expiry`:
  - `ground_mark`: id, room, kind, x, y, z, yaw, length, width, depth,
    `made_at`, `expires_at`, account;
  - `turf_piece`: plus `whole`, and who holds it, or 0.

  Adding a column goes at the end, with `FIELD_Default`.
- [ ] The server writes marks:
  - `finish_shot` writes the shot's marks from `marks_from_shot`;
  - `play_move` writes footprints and ruts from accepted steps;
  - expiry deletes them;
  - leaving a room's last player clears its marks.
- [ ] Reducers, each taking `expected_room`, with refusal restoring the whole
  rows: `pick_up_turf`, `replace_divot`, `take_sand_bottle`, `fill_divot`,
  `return_sand_bottle`, `repair_mark`, `take_rake`, `rake` (marks raked over a
  span of accepted movement), `push_cart` (alongside `hold_cart`, with the same
  holder rows as righting).
- [ ] The shot snapshot gains the room's marks, written into the shot's row and
  replayed by clients.
- [ ] Clients adopt only complete room snapshots: footprints and ruts I am
  predicting are drawn at once and adopted from the rows.
- [ ] Row budget (see [performance](../performance.md)): the cap per room
  (`marks.room_max`; the oldest are dropped first), merged rut segments, and how
  often footprints are written (`marks.footprint_every_steps`). Measure with the
  six headless clients in `tooling/net/online_check/`, walking and driving
  through a bunker.
- [ ] Bump `protocol_version`, regenerate the bindings, and update both sides of
  the bridge structs (`net/client_bridge/`). The content hash covers the new
  tuning.

### 8. Close out

- [ ] Record the outcomes: the rules and departures in gameplay rules, the tables
  and reducers in networking rules, the decal batch in rendering rules, and
  entry points in the code map. Mark `course_care.md` done in `skills.md`'s
  table. Then delete this file.
- [ ] The full `tooling\check.ps1` once, after testing filtered (`"marks"`,
  `"divot"`, `"cart"`) while iterating. Also run `check_determinism.ps1`, the
  online check, and a playtest on a wet and a dry course.

## Risks

- **Rows.** Footprints and ruts made from every player's movement are the
  largest new source of writes. Merging, the caps and the footprint stride are
  the safeguards. Measure before tuning them.
- **Determinism.** Marks entering the shot path must use `det_math.h` and the
  shot's own record, never the client's current rows.
- **Scope.** If the work runs long, the line to split at is between parts 1 to 4
  (shots and hands) and parts 5 to 7 (movement, pushing, online).

## Sources

- R&A Rule 8, Rule 12 and Rule 13: https://www.randa.org/rog/the-rules-of-golf/rule-8 ,
  https://www.randa.org/rog/the-rules-of-golf/rule-12 , https://www.randa.org/rog/the-rules-of-golf/rule-13
- USGA, Rule 8 interpretations (divots and stroke types):
  https://usga.org/content/usga/home-page/custom-search-pages/rules/2019-golf-rules-and-interpretations/rule-8-interpretations.html
- USGA, Rule 12 interpretations (smoothing sand to look after the course):
  https://usga.org/content/usga/home-page/custom-search-pages/rules/2019-golf-rules-and-interpretations/rule-12-interpretations.html
- USGA, repairing damage on the putting green (2019):
  https://www.usga.org/content/usga/home-page/rules-hub/rules-modernization/major-changes/repairing-damage-on-the-putting-green.html
