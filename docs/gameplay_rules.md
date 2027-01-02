# Gameplay and simulation rules

Read before changing the corresponding systems, including callers and content.
Paths are relative to the repository root.

**Physics (`src/physics/`) is pure.** Inputs by value or const reference, a new
value out: no mutated parameters, globals, `static` locals, I/O or profiling.
`simulate_shot` keeps the same rules and runs a whole shot in fixed steps;
`game_state` only plays the result back. Nothing that affects results depends
on frame `dt`. Everything builds with `-ffp-contract=off`, so native and WASM
round the same. The shot path (and everything a shot's result depends on: the
area's build, aim, launch, flight, the weather) and walking and driving
(`src/game/movement_step.h`, `cart_dynamics`, `cart_fall`) use
`src/physics/det_math.h`, never the C library's trigonometry, exp, log or
pow, whose last bits differ between platforms;
`tooling/net/check_determinism.ps1` proves it on golden shots, cart drives
and walks. Walking and driving run in fixed steps (`move_step_seconds`)
whatever the frame, so the server can step a player's inputs exactly as
their game did.

**One list of solids.** Anything solid is a solid (`src/physics/solid.h`) in
`play_area::solids`, built once with the area on its grid, or a dynamic solid
built from game state (carts, people); its flags say what it stops. Nothing
keeps a collision list of its own: the ball, walking, driving and the
rangefinder's sight line all read the same list. Nothing has a height rule
of its own either: the surface is the ground or a walkable solid's top
(`sample_area`), and people and carts step up onto it within their
`step_up`, fall off what is higher and land. A braked cart at rest is
immovable: overlapping people or carts do not push it (`step_cart_mover`).

**Gravity always applies on foot.** In the air (a hop with Space, or off an
edge) nothing is begun: F, its release and moving my bag wait for me to land
and then act (`landed_press`), a hold pauses, and walking into a cart door
steps in only once on the ground. Whatever holds me where I stand (a dap, my
bag open, a hub screen online) still steps me down through the one walking
step (`hold_on_foot`), so the server plays the same fall.

**Bunny hopping (owner departure from real golf, `player.bunny_hop`).** A hop
taken within `landing_window_seconds` of landing, after an air time strafing
Source-style (A or D held while turning the view the same way, through at
least `strafe_turn_radians`), adds `gain` to my speed, up to `ceiling`, just
above a cart's top speed in the game; the first hop of a chain starts it from
my speed then. A late hop, or one without the strafe, drops back to walking
speed, as does walking on past the window. It is part of the shared walking
step (`hop_chain` in `src/game/movement_step.h`), so the server steps it from
its own `motion_state` row.

**A shot is decided by its setup, the golfer's skills and dice.** No aim arc
and no distance read-out: the swing dial shows the backswing dialled and the
swipe's meter, which times the strike (early or late of its on-time window,
`game/swing.h`), and the player sees the preview's start line (the shot as
set up, in still air, its first `start_line_share` of the shot's carry, at
least `start_line_min_meters`, a chip's only as far as it first comes down,
fading out on the way); distances are learnt by playing. The backswing dial steps finer
the shorter the swing (`stepped_backswing`, the tuning's
`backswing_step_short` and `backswing_step_full`). Every random thing about a shot
comes from its seed (`src/game/shot_dice.h`); the spreads are the golfer's
(`src/game/shot_ability.h`), designed as if every skill is 99. Reference
fixtures are the oracle. The established departures from real are `cup_leniency`,
the greens' flattened relief, cart paths 3 m wide (the importer's
`cart_paths.width_meters`, against 8 ft) and their grip under the cart's static
stability factor (`surfaces.cart.path.grip`, against asphalt's 0.8), so a hard
turn on a flat path slides wide rather than tipping the cart; further departures
require an explicit owner design decision, documentation where they live, and tests.

**Paths cross water on bridges (`src/game/cart_bridge.h`).** Over a pond, or
along a bank cut away under it, a cart path is a deck, not the ground: level
across, no steeper than `cart_path.bridge_grade`, starting at the uncut bank.
A kerb stops carts and balls wherever its edge is a drop; people step over it.

**Carts slide before they tip (`cart_dynamics`).** The side force the ground gives
(a turn's pull and the side slope's) is capped by the tyres' grip, and only that
force can lift the uphill wheels against the static stability factor (SSF =
track / 2 cg height, 0.74 here; real carts: front track 0.90 m, rear 1.02 m,
ANSI Z130.1 tilt table at least 33 degrees, sources in
`tests/fixtures/reference/carts.json`). Every surface's grip is under the SSF, so
a cart slides wide or down a slope and tips only on tyres that grip more than
the SSF (a tilt table's, or an effect raising `cart.drift`). The ground's normal is the
plane through the four wheel contacts (`cart_ground_under`), not one point under
the seat, so a 2 m terrain edge cannot kick it sideways. Tipping needs the lift
held `tip_seconds`, a body's roll time.

**Carts mostly go over tripped (a modelling decision).** In real single-vehicle
rollovers most are tripped, by soil or an obstacle stopping a sideways slide
(NHTSA, Special Report 265 and ESV papers; soil trips cause most of them).
A cart sliding sideways (down a side slope steeper than its tyres hold) faster
than its critical sliding speed trips toward the side it slides when (a) the
cart mover's contact with a solid takes that sideways speed off it
(`cart_contact_trip`), or (b) its wheels on that side are on ground that digs
in (`digs_in` in `surfaces.json` `cart`: rough, heavy rough and bunker sand dig
in; fairway, green, path and water slide). The critical sliding speed
(`cart_critical_sliding_speed`, NHTSA's CSV: the sideways speed that, stopped
dead at the wheels, carries the cg over the wheel line) comes from the cart
spec by angular momentum about the wheel line and energy, with the roll inertia
`cart_fall` turns the box with: about 2.5 m/s. Which surfaces dig in is the
owner-delegated choice; no number is invented. The slide is what the tyres'
grip cannot supply of the turn's side force and the slope's together (a turn on
flat ground never slides; a full-lock turn at top speed uses all the grip, so a
side slope of a few degrees then slides it).

**A tipped cart falls as a rigid box and lies where it comes to rest
(`physics/cart_fall.h`, `game/cart_toppling.h`).** Its mass sits at the middle of
a box the track wide, twice the cg height tall and its body long (`cart.body_*`).
The step it goes over in (`step_cart_mover`) runs the whole fall on the area's one
surface (`sample_area`, so the ground or a walkable top) in 1/240 s steps: every
box corner under the ground is pushed out, bounces by `cart.fall_restitution`
and rubs with `cart.fall_friction` (Coulomb; one number for every surface, a
modelling choice: dry grass against plastic and steel panels is 0.4 to 0.6),
solved in four passes, until every corner is slower than `fall_rest_speed` for
`fall_rest_seconds` or `fall_max_seconds` have passed (a cart still rolling then
is stopped where it is). It ends with its lowest corner exactly on the ground. A fall ending on its wheels restores driving when the fall finishes, however many flips preceded it (owner). Wheels-down means its bottom faces the supporting wheel plane more directly than its sides or ends; side-down and roof-down landings still need righting. Occupants are still thrown out.
It starts as its wheels sit on the ground (the plane through them), with the
speed and turn it had and a roll about its wheel line on the side it goes over
to: `cart_tip_roll_rate` for wheels lifted (just beyond what carries the cg over
the tipping point), `cart_trip_roll_rate` for a trip (the sideways speed
lost at the wheels, as angular momentum about the wheel line). Nothing about
where it lies is coded as a case: on flat ground it lies on its side; its side-lying
box stays there on ground up to atan(cg height / half track) = about
53 degrees, and rolls on to its roof only on steeper ground or when thrown over
much faster than the critical sliding speed (most real rollovers are tripped:
NHTSA, Special Report 265). The fall runs in real
seconds, not `cart.time_scale`, so the cart's physics speed is not carried into
it. Its resting pose (the frame's origin, its orientation and yaw) is the
cart's one truth; the start pose is no longer anywhere: its solid
(`cart_solid`, the enclosing box of the body lying), F's reach
(`cart_reach_distance`, to the footprint within `cart.board_reach`), a bag on it
(`bag_spot` through its orientation) and whoever it throws out (put beside where
it began going over, then clear of where it lies) all use the lying pose. Standing it back up
(`righted_pose`) stands it on its wheels over the middle of where it lies, yaw
kept, on the ground, moved to the nearest spot clear of every solid, and the
cart turns back upright over `cart.right_turn_seconds` (shown only). Holding F at
a tipped cart (its bag strapped near it in reach is taken with B) stands it up
for the cart's `right_seconds` only with enough strength, a named departure
from a golfer lifting a 450 kg cart alone (`src/game/cart_righting.h`, one rule
for the server and offline): **two different golfers** holding F within reach
together, any two in the room, not only the owner; or **one golfer of
Strength level `cart.lone_right_strength_level`** (30, data) or more, alone,
online and offline. It is held only from the side its roof faces (owner,
2026-12-28; `at_roof_side` in `src/game/cart_seats.h`, any side lying on its
roof): a cart is lifted by its lowest roof edge, never pulled over from its
underside, and the server refuses a hold from there (`cart_roof_side`).
Letting go or walking out of reach withdraws the hold and
the timer restarts only when enough hold again. One golfer below that holds
and nothing moves: their figure strains against the cart (squatting under
its lowest roof edge, hands under it), seen alike by everyone, with no
message. While it is truly being lifted the cart rises slowly towards its
tipping point over its `right_seconds`, the holders lifting it as a log is
cleaned and pressed (owner): up from the squat to the waist, the grip turned
over there still on that lowest edge, then pressed up and away
(`renderer/figure_shape.h`). In first person my eyes squat and bend with my
figure, looking down at my hands under the edge. It sinks back faster when let go, and once stood up it turns upright from
where it had risen to (`righting_lift`, shown only). Online that is seen when
two golfers hold it, or I alone with the Strength; a strong golfer lifting
another's cart alone is seen only once it stands. Offline below that level
F does nothing (no prompt) and the cart stays down until the course is left
(it parks again on the next start). The server reads the Strength level from
the golfer's own rows, never from the client. This is a temporary use of the
Strength skill (`docs/todo/skills.md` section 13). Balls and the shot snapshot meet a lying cart as the upright body box
standing over its footprint (`upright_over`), a deliberate simplification.

**A cart seats four (owner, 2026-12-19).** The cart is a 1990s Club Car DS
with a rear-facing flip seat: behind each front seat, facing back, a rear seat
over that seat's bag spot (`game/cart_seats.h`, `cart.rear_seat_behind`). A
rear seat takes a rider only while no bag is strapped in its spot, and a bag
straps there only while nobody sits in it (`board_cart` and `place_bag`
check both). Anyone may ride in another's passenger or rear seats; at my own
cart the doors lead to the wheel.

**Effects change numbers only through `effective_value`.** Items and event
effects (`assets/play/effects/`, e.g. dazed) are one system: an effect has a
source, an item or an event. Gameplay reads every number an effect can change
(`src/game/effects.h`: XP, walking speed, the cart's speed, …) through
`effective_value` on the shared clock, offline and on the server alike, never
an item's raw numbers. A final value is `(base + Σ flat) ×
(1 + Σ increased) × Π (1 + more)`. Looks (a model) and rules (an item) are
separate files. Hub model collision points are also compiled into the server
(`game/hub_scene.h`).

**A ball that hits a person plays as it lies, with no penalty (Rule 11.1);
what it does to them is seeded data** (`src/game/ball_hit_rules.h`, tuning
`ball_hits` in `player.json`). The shot records each contact (`person_hit`: the
snapshot entry, time, the ball's speed in m/s and the contact height in metres).
Under `min_speed_mps` nothing happens (a putt rolling into a foot); above it the
person is dazed (the `dazed` event effect). A head hit (the top `head_band_share`
of their height) can knock out instead, with `head_knockout_max` (1 in 3) times a
speed share that is 0 at a putt's speed and 1 at a full drive's. The roll is the
shot's seed in its own dice stream, so replays agree and clients cannot predict
it. **The shooter hit by their own ball (a ricochet) is dazed, never knocked out**
(owner decision; offline only lightning will).
Online the roll is made once per golfer per flight, on their first contact (owner
decision 2026-11-23): later contacts with the same golfer only bounce.

**A flown shot can be resumed and played on from a contact, through one stepping
path.** `simulate_ball` steps a `flight_cursor` (`src/game/flight_cursor.h`: the
ball's full state and everything the next step depends on) with `advance_flight`,
and so does everything else that flies a ball. A stored flight (`ball_flight.h`)
keeps the cursor every `flight_checkpoint_steps` (10 steps, 1/12 s) and a box
round the path every `flight_chunk_steps` (30 steps, 1/4 s); resuming from a
checkpoint gives the original's steps to the bit. A mover (a golfer on foot or a
cart, `mover_path.h`) that meets the ball is found by comparing its path's time
span and swept box with the chunk boxes, then the ball's segment per step with its
solid at that time, and confirmed by stepping the ball once with that solid in the
course (`ball_contact.h`: `first_contact`); `replay_after_contact` flies the ball on
from the checkpoint before it with the solid present while the ball keeps striking
it, then on the static course. A client rebuilds the same flight from the shot's
record and its contacts (`replay_contacts`). Movement steps carry shared-clock times
(`step_timeline.h`), and a contact is final once settled (`contact_settle.h`,
`server.contact_rewind_seconds`). These are pure building blocks; the server rows
that use them are described in the networking rules.

**A knocked-out golfer leaves a body that lies for an hour of real time**
(`src/game/fallen_body.h`; tuning `knockout`: `body_minutes` 60, the lying box's
width and height; its length is a standing person's height). The body is a thing
in the world, not the player: it stays where they fell even after they log in
again, and is gone at exactly 60 minutes (`body_expired`). It is one low
dynamic solid (`snapshot_kind::body`, `solid_kind::body`) in the same lists as
people and carts, so it stops balls (a thud, `board_hit`), walkers and carts
through the shot snapshot and the walking and driving obstacles, in the game
and in the server's `play_move`. It is never a target of `hit_outcome`: only
people standing are hit. Knocked out online, the golfer is logged out as a
disconnect does (the hole in play abandoned, completed scores and the booking
kept, a cart seat freed). Offline only lightning knocks you out
(`knock_out_offline` in `game/knockout.h`): the body lies in that place, kept
in the save (`save_data::bodies`, save version 10) with its real-time expiry,
and I return to the main menu. A second knockout leaves a second body.

**Lightning strikes golfers, in the hub and on courses**
(`src/game/lightning_rules.h`, tuning `lightning` in `player.json`). Thunder above
the thunderstorm level (`thunderstorm_thunder`, 0.5) gives each golfer a strike
chance per second: in the open at full thunder one per `open_strike_hours` (24 storm-hours),
rising linearly from 0 at the level, times the cover and the club. Real lightning
safety: only a building's roof shelters (`building_factor` 0.02); a tree's canopy is
worse than the open (`tree_factor` 1.5, side flash); a cart is no shelter (open);
a club in hand at address or in the swing is worse (`address_factor` 2). Cover is the
nearest solid overhead in the one solids list: a canopy (`leaves`, its underside
over the head) is a tree, a `board` box with its underside over the head a building's roof;
a building's body box standing on the ground shelters nobody beside it, and no shipped
building has a roof anyone can stand under (the rule serves one that does). A struck
golfer is dazed, or knocked out with probability `knockout_share` (1 in 10). A check
runs every `check_seconds` of the shared clock, each golfer rolling their own dice from
the check's seed (the server's secret online, so no client can predict it; a session
seed offline); a strike is never a decision of the client. Offline it is the only
knockout (`game/lightning_play.h`).

**The weather is shared, replayable and in play.** A course's weather is a pure
function of the course and UTC time (`weather_at`), the same for everyone: no
row, no save field. A shot flies in the weather at `shot_input::shot_at`; the
server checks that time against its clock and works the weather out itself.
The weather code is plain arithmetic (no sine, cosine or powers) so WASM
matches. Its temperature, with the course's elevation, sets how thin the air
a shot flies through is. The god menu's weather is offline only.

**Each course has its own time of day.** Its clock runs a fixed
`sky.clock_shift_hours` ahead of the shared sky clock, the shipped courses'
spread round the day, so at any moment one is at sunrise and another at
night; the hub's tee book shows each course's time and part of the day, its
season (`trees.seasons`, set against the trees' leaf-out, autumn colour and bare
days), its holes, par and play length (tee to green, summed per hole). Its
weather (wind, temperature) runs on that clock too, the same on the server.

**Each course has one day of the year, and its season is in play.** The
course file's date (`course_sky`, never changing) moves its weather by the
month (`weather_season_tuning`: Danish autumn and winter rainier, windier
and foggier, thunder only in the warm months), sets its air's normals, and
sets how much of each tree is in leaf (`game/tree_season.h`): a bare crown
slows a ball as `bare_crown_density` of a leafy one. Beech and oak keep a
share of their leaves withered through winter (`withered_share`, the hub's
clipped beech hedges most), and those slow a ball as live leaves do. The
shares are estimates for mixed-age crowns: marcescence is strongest on young
trees, hedges and low in the crown and the last leaves fall at bud break
([Hamburg 2026](https://www.uni-hamburg.de/en/newsroom/forschung/2026/0304-fv-ha-gw-marzeszenz.html),
[Clemson](https://hgic.clemson.edu/when-leaves-dont-let-go-marcescence/),
[Svendsen 2001, Denmark](https://alcesjournal.org/index.php/alces/article/view/607)). Heavy rough and bushes
are real golf's: heavy rough takes more speed and spin off a strike and
shuts the face more (`lies.heavy_rough_*`), and lets a ball roll less; a
bush's tangle catches a ball (`solids.bush_density`).

**Stances are read from footprints, and the golfer absorbs part of the slope.**
A golfer stands as far from the ball as the club makes them, as real golfers
do: the club soled at its lie, the hands over the toes
(`stance_ball_distance_meters`, `lies.hands_below_butt_meters`): about 0.7 m
with the driver, 0.5 m with a wedge, 0.4 m putting. A shot reads the slope
under the feet over that standard golfer's distance.

**Golfers are 1.40 to 2.10 m tall, with one set of clubs (owner, 2026-12-07).**
The height setting scales the whole body (`game/body_shape.h`); online the
player row carries it (`set_golfer`, 0 for the standard golfer) and the server
stands each golfer to their own height. The clubs fit the standard golfer, so
at address a golfer stands as their height makes them, and looks as silly as
clubs that do not fit make them (`game/address_view.h` `address_posture`,
`player.address_posture`): a tall one hunched over close to the ball, the shaft
upright and toe down; a short one standing straight, far from the ball, the
long club held out flat and toe up. A club head never goes through the ground:
at address it lies on the slope under it, swung it clears it
(`core/render_club.cpp`), and carried every head hangs the same height over the
ground whatever the golfer's height, rising along a bank ahead
(`core/render_held.h`). Height is drawn and stood to only: it never changes a
shot, its slope or its numbers. Fitted clubs that would are planned
(`docs/todo/skills.md`).
Sat in a cart, everyone's thighs are on its cushion and their feet on its
floor, short legs hanging; a golfer too tall for the roof (from about 1.81 m)
hunches forward under it, eyes and all, and is never shrunk (owner,
2026-12-31, `game/seated_body.h`; the cart's own heights are `cart.seat_height_meters`,
`floor_height_meters`, `roof_underside_meters` and `footwell_meters`).
Each foot's height is the mean of the ground under four corners of its
footprint (`lies.foot_*`); in sand the feet dig in 3 cm (about an inch, the
usual instruction, `lies.bunker_feet_dig_meters`). The club takes
`lies.stance_tilt_share` of a slope capped at `lies.max_stance_degrees`, on
both axes (`stance_played`, also the sand's ground slope). That is an owner
departure from real golf: a real golfer adjusts posture, and nobody stands on
a 40° bank. The share is set so a 10° ball-above-feet slope turns the shipped
pitching wedge's face about 5° left, as coaching data from TrackMan sessions
reports; no comparable measured uphill figure was found, so the one share
serves both axes. The stock bunker setup aims the path left by the face's
share of its opening (`stock_path_offset`), so the stock explosion starts at
the aim, while sidehill lies keep their push. `impact` treats a spin loft
near 90° as a glancing blow: speed collapses, and the ball is never launched
down or backwards. The preview's start line, which includes the lie, runs a
share of the shot's carry (`shot_preview.start_line_share`), so its length
hints at how far the shot goes (owner decision).

**Time of day is visual only, but for the air's temperature.** It never
changes scoring or rewards, and physics only through the air's temperature,
which follows the day (`temperature_at` in `src/game/weather.h`, by
`game_day_at`, plain arithmetic, so the server replays it): a cool morning
drive flies a little shorter.
It is the `sky_clock` timeline at UTC now (online, the server clock estimate,
`shared_unix_ms`); each course stays on its course file's date. No save field,
no row. A gameplay rule that ever depends on it uses `game_day_at`, never the
sun's trigonometry.

**One world.** A course is one continuous place. Teeing up, holing out and
giving up transition the state of my ball (`game_state::ball`: in my pocket, teed,
at rest, in flight, in its cup). Anything in reach can be used at any time, through the one
interaction list. Teeing up, holing out and giving up change only the ball, its
strokes and the shot, never the player's seat, an item in use or its effects,
the area or its meshes. A hole is given up at a tee (owner, 2026-12-05): F at
another unplayed tee with my ball in play gives that hole up and tees off
there, with no question; the prompt says so. Holing out is one transition, `complete_current_hole`,
on the hub and on a course: `place_rules::scored` decides whether the hole's
strokes are recorded. Online the ball row is the server's word on my ball.

Online groups form only from UTC tee-time slots, up to five (owner departure
from four-player real-golf groups, `server.group_capacity`). Bus lead, expiry,
spacing and booking horizon live in `network.json`. Warmup balls never count as
round starts or scores; the authoritative first-tee audit records the actual
first strike, with no lateness penalty. See networking rules for row lifecycle.

Course warmup stations lie `server.warmup_distance_meters` from each cup, on its
near side; F reach is `server.warmup_reach_meters`. The shared helper chooses the
same point for the client and server. A warmup ball is on a practice green, so it accepts only putters: preparing
or addressing it puts the putter in hand, while the bag stays open for any club. A prepared first scored ball cannot be given up before its first
accepted strike (leave the group to cancel an unstarted booking). Practice
ground stations retain every club. The first scored preparation is always
`start_booked_round` at the first tee; tee_up cannot replace it before the first
accepted strike. Later holes retain free order. Online results never reset an
unrestricted scored round: a completed reservation/card remains until the bus back to the hub.

A course warmup ball by a green does not occupy that hole's tee. Practice-ground
station balls still reserve their station until struck (`tee_in_use`).

**Social daps (owner design).** A dap is asked, never forced. F on another
online golfer in reach (the same nearest interaction list) offers one; the
target sees "<name> WANTS TO DAP: F" over the asker and accepts with F while the
offer stands (`dap.offer_seconds`, 5 s). Ignoring it or walking out of reach
declines: nothing is left behind and no cooldown follows. An offer to a busy
golfer is refused at once, never queued. Idle/walking, grounded golfers are
eligible; seats, address/swing, shots in flight and item uses are busy. An
offer holds nobody; only an accepted pair briefly holds walking, never the
camera, ball, strokes or effects, and accepting checks both golfers again
(reach, busy, room). Both participants earn the data reward once per accepted
pair, including hub and course warmup. Only the animation's server-clock
duration limits repeats; no daily cap, XP quota or extra cooldown. Offline solo
has no synthetic partners or Social awards.

**Places.** The hub and scored courses share a world loader, one ground,
`play_area::solids` and `sample_area`. The hub manifest (`world/hub/hub.json`)
has tee mats, range targets and practice cups, never holes, hole signs, way signs
or a round. `game_state::round` exists only on courses. Practice balls have no
hole; warmup and scored balls name their course hole (`ball_kind`). Hub cups
hold a ball for pickup and award no score or XP. Arrivals use `enter_place`.
What play there counts for is the manifest's `rules` (`place_rules`, every field
required): `scored` (strokes, holes, a round), `drops` (G), `shot_xp` and
`stations` (mats that tee a fresh ball) and `balls_out` (how many balls a player may
have out, the ball in play included: 10 in the hub, 1 on a course). Code asks the
rule, not the place kind.

**Shot XP.** A scored shot where `shot_xp` holds pays every skill listed in
`rewards.json`'s `shot_xp` the same XP (today Golf Swing and Strength, 25 each),
through `award_shot_xp` offline and on the server alike. Online each skill is its
own `xp_award` keyed by the shot and the skill, so a replay pays nothing. Strength
is a deliberately simple first version (owner, 2026-11-30); its full plan is
section 13 of `docs/todo/skills.md`.

**Handicap: the World Handicap System (2024 Rules of Handicapping),
`game/handicap.h`.** A finished round of 9 to 18 holes posts a Score
Differential: each hole at most net double bogey (par plus five without a
Handicap Index), against the course's Course Rating and Slope Rating; a 9 to
17-hole course adds the expected score for the holes it lacks. The Handicap
Index is Rule 5.2a's lowest of the latest 20, at most 54.0, with Exceptional
Score Reduction. Online a round counts only when its group had someone else
in it at the end (Rule 2.1); offline every round counts, there being no one
to attest it (owner departure, `offline_rounds_attested`). Ratings come from
the holes' lengths alone, by the USGA yardage ratings (scratch length / 220
+ 40.9, bogey length / 160 + 50.7, men's Slope 5.381 x their difference),
before obstacles; a course shorter than 1,500 yards a nine is unrated and
posts nothing. Stroke indexes rank the holes by the bogey golfer's expected
strokes over par. Not yet: obstacle values, the Playing Conditions
Calculation, the soft and hard caps, posting unfinished rounds, the
expected-score table (a straight line through it, 1.04 x index + 2.4 over
18 holes).

Every place has a parked bus (`world.bus_stop`). In the hub F in reach of its door
boards it, with no menu, for the booked course (without a booking it is not offered),
in both modes; cart or carry was chosen with the booking in the tee book (a course
without carts offers only carry). On a course F at the bus offers RETURN TO PRACTICE
GROUND. Travel is a camcorder cut (a fade to black and a burst of tracking noise),
never a drive: the hub's bus is always parked. Boarding is heard, never shown as text
(`src/game/boarding.h`): from `server.bus_early_minutes` before a departure the PA
chimes and calls and the bus's doors stand open with its engine idling, and
`server.last_call_seconds` before it leaves the horn sounds. They are per departure,
not per listener (a starter calls every group): the board's groups and my booking
(offline the bus is open for as long as I have one). The pause menu on a course
offers HOME at any time, leaving the round; online the completed holes' scores stay.
Its MAIN MENU leaves the place for the main menu (owner request 2026-12-23),
saving progress first; online it leaves the room but stays signed in.

In the hub, G drops a practice ball at the golfer's feet, on whatever surface
is there, whatever they are doing (owner decision: the hub is for fooling
about, so the drop is never refused). A golfer has one ball in play
(`game_state::ball`, the ball row: the one addressed and struck, so the whole shot
path stays one-ball) and any number of spares (`game_state::spare_balls`, online
`practice_ball` rows), balls at rest where they were put. Every ball out is one
running array capped at `rules.balls_out`: a new ball (G, or teeing at a bay)
that would exceed it removes the oldest first (by when it was first put on the
ground, kept through swaps), never the new ball in play. G and a bay put the
practice ball in play among the spares, at rest or still moving: a moving one's
shot plays on to its rest (`game/loose_shots.h`, for everyone watching, its
contacts too), and until it stops it is not in the snapshot and cannot be struck,
swapped or lifted (Rule 10.1d). Spares
are resting balls in the shot snapshot (`spares_in_snapshot`, mine too: a chip
can hit an earlier ball, except one lying where the struck ball starts), drawn
like others' balls, not saved, and the bus clears them. The decisions are pure,
in `game/my_balls_rules.cpp`, shared with the server; the same mechanism will
serve a provisional ball (Rule 18.3) and two balls (Rule 20.1c(3)), not built yet.
F at a ball in a course cup picks it up immediately. Otherwise, on a course
and in the hub, F tapped at my ball steps up to address it, at a spare plays it (it
swaps with my ball in play when that lies at rest). Address always aims where I
face; teeing up puts me beside the ball without turning me. Stepping back up to
the ball I last stepped away from or swung at, with the same club, keeps that
setup's face, ball position and backswing (`game_state::kept_setup`, one at
most); a club swap forgets it. A ball already in a cup,
including a holed spare, lifts on a tap in every place. A green's flag is
never a tap's (owner, 2026-12-06): F held where the hold lifts no ball acts on
flags, so a tap at the cup is always the ball's. Taken out, a flag is in my
hands (owner, 2026-12-09, `game/green_flags.h`): I carry it anywhere, in a cart
too; F held lays it at my feet, or at its own cup on its green puts it back.
Anyone picks up a lying flag; one flag in hand at a time. Holding one I do not
address or play a spare; lying, only the ball meets it (it travels in the shot
snapshot); leaving the room puts a carried flag back in its cup.

**Clubs are carried in one hand, everything else in the other (owner).** A
flag, a divot's turf, a sand bottle or a rake is held in the hand the golfer's
clubs are not in: a right-hander's left. On foot a rake and a flag are carried
level across that hand, never along the arm; turf lies on the open palm. A carried club hangs at one fixed
angle for its golfer's height, whatever the ground or a hop does.

**Course care is easy and shown (owner, `game/care_rules.h`,
`game/course_care.h`).** F held puts a divot's turf back, fills a hole with
sand, repairs a mark or rakes: once begun it finishes by itself in its own time
(`marks.fill_seconds`, `repair_seconds`, `rake_seconds`; `rake_take_seconds` to pick a rake up), the golfer down at the
hole or drawing the rake to and fro, unless they walk off. A pass of the rake
smooths every sand mark within `marks.rake_radius_meters` of where they look;
holding on rakes again, F with nothing left to rake lays it down, and it is
taken from `marks.rake_take_reach_meters` off. Walking with a rake leaves no
footprints. Each divot hole put right and each pass of the rake pays course care
XP (Fitness), one's own fresh marks too; a pitch mark does not when made since
one's last stroke.

F held
(`player.ball_pickup_hold_seconds`) lifts the nearest practice ball or spare
in reach and, held on, the next one after another hold time, so a cluster
clears one by one. Space swings at address and jumps
otherwise, never addressing. Neither drop, swap nor pickup
moves the golfer, bag, items, effects or meshes, or changes progress. Online
drop, swap and pickup wait for the complete authoritative rows; refusals restore them.

**Flags handled while a ball moves** (`game/flight_flags.h`). The flight takes
each change from the step its ball has reached: a flag taken out or picked up
is gone and the ball goes on through (Rules 13.2, 11.3 Exception); one laid
down or put back is met. A ball that strikes a flag put in its way this way
was deflected (Rule 11.2; owner, 2026-12-09: whether meant or not): whoever
put it there gets two strokes on their scored ball in play, and the ball,
having bounced off it, is played from where it would have rested without
that flag or, struck from a putting green, the stroke is replayed and does
not count (11.2c). A flag that was already there at the stroke is met with
no penalty and played as it lies. Offline the shot plays the change at once;
online see the networking rules.

**Carried clubs (owner, 2026-12-06).** A golfer takes up to three clubs out of
the bag (Rule 4.1b caps only the bag at 14): one at first, two from a total
skill level of 100 and three from 250 (`player.club_carry`, the same total the
book shows; offline and the server alike, `game/club_carry_rules.h`). The
wheel and E switch the club in hand among those carried, walking or standing;
at address the wheel dials the backswing. Choices are value updates
(`game/club_inventory.h`) applied as membership plus the club in hand
(`game/carried_clubs.h`); empty hands are allowed and kept. The club display
lists every carry slot, so it teaches the cap: carried clubs, clubs laid down
(DOWN, until picked up), free hands, and slots still locked with their level.
Spares are carried in the same hand as the club, fanned, seen by everyone.

**At address the spares are laid down, on purpose (owner).** Nobody swings
holding three clubs: stepping up to the ball lays the others in a row in front
of the golfer, beyond the ball where they are in plain sight and hard to forget
(owner, 2026-12-19), each shaft pointing away across the line of play, never
along it, where it could be an alignment aid (Rules of Golf 10.2b(3))
(`game/left_clubs.h`, `club_carry.laid_ahead`, `laid_apart`). They
stay there indefinitely, missing from the bag, until their owner picks them up
with F in reach (`pickup_reach`, offered only while the hands have room) and
are drawn to everyone in that room. Offline the save keeps them
(`save_data::clubs.left`, save version 12); online the `left_club` rows. A
warmup station still hands its putter, in place of the club in hand.

**The bag is looked into (owner).** F at my bag (on a cart, set down, or after
setting it down with B) turns the view down into it (`game/bag_view.h`);
movement waits while it is open and Esc closes it. The wheel, W and S or the
arrows move along the clubs, or the cursor (free while the bag is open) picks
the one under it; F or a left click takes it in place of the club in hand by
default. Taking an extra club is explicit: mark a free slot in the club
display. The mark can also select another carried club to replace (Q and E,
back and on as they page everywhere else (owner, 2026-12-19), the left and
right arrows, or Shift+wheel). Left-clicking a carried or free row also selects the
destination slot; right-clicking a carried row returns it directly. Down and
locked rows cannot be selected. A club already carried goes back. The prompt says which:
PRESS F TO ADD, SWAP ... FOR ..., or PUT BACK. The view eases to one framing
from the bag's strap side above its mouth (`player.bag_view.frame_*`), however
the golfer walked up. The setup stays open after taking or returning clubs;
Esc closes it. Taking one plays a handling (`game/bag_handling.h`); a club alone, put
back or drawn, takes the whole handling's time.
While the bag is open Q pages the mark rather than raising the watch, which
is read once the bag is closed.

**A touchpad can do everything the right button does (owner).** The touchpad
is a first-class way to play on a laptop with no mouse. Two fingers moving
are the right button held and dragged, made in one place before any input is
read (`src/core/touchpad_drag.h`), so every right-button action has the
two-finger equivalent with no work of its own. The button stays held
`setup.touchpad_grace_seconds` after they stop, and a two-finger touch is
always a drag, never a right-click. Each gesture keeps to the axis it has
gone furthest along after `setup.touchpad_axis_lock_amount`:
- Sideways travel is the mouse's, scaled so two fingers across
  `setup.swipe_wheel_amount` are a mouse's `swipe_drag_counts`: the swipe, or
  the stance turn looking up.
- Up and down are wheel steps, one per scroll unit, away positive: at
  address, looking down or up, they set the backswing (owner). A mouse's
  right-drag up and down never does: the mouse has its wheel, which scrolls
  as it does on a web page.
- Looking into my bag, up and down step the highlighted club and sideways
  the swap mark, like W/S and Q/E.
- Where the right button frees the cursor (on foot or in a cart's seat), the
  two fingers move the cursor both ways instead. A one-finger move or a held
  left button then keeps it free `setup.touchpad_cursor_grace_seconds`, so a
  one-finger tap clicks the radio or the effect shelf.

- Over the open course map they zoom it; zoomed in they drag it, and with Ctrl
  zoom. A gesture does to its end what it began as.

The gesture consumes its scroll deltas: it never also turns the
club-selection wheel.

**A PS5 controller plays as the keyboard, mouse and touchpad (owner,
2026-12-22).** For couch play on a TV. Every button, stick and the touchpad
becomes the key, mouse button or movement it stands for before any input is
read (`src/core/gamepad.h`), so every screen and action takes the controller
with no work of its own and feels as the keys do: the left stick is WASD (not
analog walking), the right stick is the mouse (its counts, under the mouse
sensitivity setting), R2 and L2 are the right and left buttons, and the
touchpad is only clicked: a touch never drags (owner, 2026-12-28; the sticks
and buttons already do all a drag did). A button keeps the key it
pressed until let go. Numbers in `assets/interface/gamepad.json`.

| Control | On foot / in a cart | Over the ball | Book, bag open | Menus |
|---|---|---|---|---|
| Left stick | WASD; all the way: Shift (run) | W/S backswing, A/D aim | W/S steps the bag | arrows |
| Right stick | look; map zoomed in: moves the map (L2 or cross held: drags it) | look | moves the cursor | moves the cursor |
| R2 | right button: held frees the cursor (shelf, radio) | tap: aim at the view (T); held, flick right: swing back, flick left: swing down | right click | right click |
| L2 | Ctrl (rangefinder) | left button: held, the right stick pulls face and ball | left click | left click |
| Cross | Space (jump, address); cursor shown: left click | Space (swing back, swing down) | left click | Enter |
| Square | F (interact; hold at a ball to lift it) | F | F (take the club) | |
| Circle, Options | Esc | Esc | Esc | Esc |
| Triangle | V (book) | V | V | R (refresh the tee book) |
| L1 / R1 | Q (hold: watch) / E (next club) | Q / E | Q / E (swap mark, pages) | Q / E (tabs, pages) |
| D-pad | up B (bag), down G (practice ball), left 1 (smoke), right 2 (beer); map open: up/down zoom | arrows (face, ball) | arrows | arrows |
| L3 | C (hold: crouch) | X (reset setup) | C | |
| R3 | Caps Lock (pace it off) | R (look down / up) | Caps Lock | |
| Create | M (course map) | M | M | |
| Touchpad, clicked | left half Tab (scorecard), right half N (compass); cursor shown: left click | Tab / N | left click | left click |

At a cart's wheel (driving, nothing open) R2 is W (throttle), L2 is S (slowing,
then reverse) and R1 the right button (the radio), so the left stick only
steers (A/D, no run). The triggers drive even with the cursor freed for the
radio (R1 held): cross clicks it. The rangefinder is not at hand at the wheel.
Choosing relief, the D-pad is the arrows. The flick swing reads only the
stick going out from rest (`flick_swipes` swipes at full tilt), so its spring
back is never a swipe back. Text fields still need the keyboard. The
controls screen has a page for the controller beside the mouse's and the
touchpad's (`controls.*` in `en.json`): a binding changed here changes its
line there too. Prompts and hints name the keys or
buttons of whichever was played last (`pad_frame::used`; no setting): with the
controller each `pad.<id>` in `en.json` stands in for `<id>` (`with_pad_prompts`). A key with no button is
kept keyboard-only by name, with its reason, in `tests/gamepad_tests.cpp`.


**A shot never relocates its golfer (owner, 2026-12-10).** F at a ball
starts a short approach using ordinary collision-aware walking steps, then
settles into address. At impact the eyes remain at the address eye and turn
smoothly towards the ball. Body position and facing remain the stance's.
At rest control returns without moving or recentering the view. Deliberate
movement releases the held finish and eases back upright, the body and the
eyes in it as one (`body_after_shot`). Both hands use
`address_facing_yaw`; walking heading and head direction are separate.

**Relief is a choice, not an automatic water return.** `game/relief.h` is
the shared authority for stroke-and-distance replay (+1), unplayable lateral
relief (two club-lengths, no nearer the hole, +1), back-on-line relief (+1),
and unplayable bunker back-on-line relief outside the bunker (+2). Ordinary
bunker lateral/back-on-line relief stays in that same bunker. A water zone
is a red penalty area unless its optional `penalty_area` is `yellow`:
yellow has no lateral option. Water relief uses the last crossing, never
the submerged resting point. Lost balls stay where their flight ends until
relief; the penalty is applied only on confirmation. Replay is always
available after a stroke. An unplayable lie is the player's decision.

BALL RELIEF in the Escape menu opens relief anywhere with a played ball; G also opens it
on a scored course. F at that hole's tee opens the same picker. Wheel or
Up/Down selects a rule, looking chooses the drop point (projected onto the
line for back-on-line), F confirms, Escape cancels. The cost is shown before
confirmation. Relief moves the ball only. The previous stroke still counts;
a first tee shot replayed under stroke-and-distance makes the next stroke
the third. Practice retries are free (owner's practice rule), without
scored-round mulligans. A ball still in its teeing area can be re-teed
without an extra penalty, retaining the stroke made (Rule 6.2b).

The current relief geometry covers water and unplayable lies. Ground under
repair, temporary water, animal holes and out-of-bounds need authored rule
geometry before their distinct relief can be offered; visual course edges
are not out-of-bounds markers. The rules reference is R&A Rules 6, 14,
16-19: https://www.randa.org/en/rog/the-rules-of-golf .

Relief drops use the ordinary ball simulator from the standard simulation
body's knee (like stance footprints, independent of visual height). A drop
must finish in its relief area; after two failures it is placed at the
second drop point. Replays from a tee or putting green are placed. The
picker previews the contact point; confirmation and the server compute the
same settled position (`game/relief_drop.h`).
