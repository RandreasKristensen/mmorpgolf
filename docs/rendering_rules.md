# Rendering, UI and sound rules

Read before changing the corresponding systems, including callers and content.
Paths are relative to the repository root.

**One world to draw (owner decision, 2026-11-17).** Everything drawn is
fixed by the world (course data, clock, weather), built at course load. The
eye only chooses the projection. A distance switch may draw the same thing
more cheaply; it never draws something different, and a test shows the look
matches across the switch. Water reflections are always real. Static geometry
and the grass field are built with the course; the clock and weather animate
them without regrowing them.

**One OpenGL version (owner decision, 2026-11-20).** Every target runs the
same OpenGL 3.3 core / GLSL 330 path, which macOS supports. No faster path
for newer GL on some platforms: anything not in 3.3 (base-instance or
indirect draws, compute, persistent mapping, bindless textures) is out.
Lines are one pixel wide in core GL (macOS) and in SDL_GPU, so anything
wider is triangles: the flight line is a camera-facing ribbon
(`renderer/flight_ribbon.h`), its width a share of the picture's height.

**One lighting path.** All scene light and haze come from
`assets/picture/shaders/lighting.glsl` and its `frame_lighting` block, uploaded
once per scene view; no shader has a light or haze uniform of its own, and the
clock moving changes uniforms only, never a mesh. Nothing glows at night
unless the palette gives it a glow floor, it is a lit lamp's face or a night
light reaches it. Light after dark comes from something visible holding it
(the ball, headlights, a floodlight, a lit window's `window` glow floor), never a point in the air. A new light is
a candidate in `src/core/light_frame.h` with its numbers in `lighting.json`.
Everything drawn in the world (ground, trees, props, markers, the ball, tee
boxes) fades into the same haze, `hazed` or `faded` per vertex with
`scattered_light` per pixel, so nothing shows through the haze before the
ground round it; `tests/shader_tests.cpp` lists every scene program. The
haze takes the low mist with it (`haze_over`): thickest on the area's
lowest ground and thinning with height by the palette key's
`mist_height_meters`, integrated in closed form along the ray, so no shader
hazes by distance alone.
Terrain-dependent, time-independent light (sky visibility, horizons) is baked
with the area's render meshes, never per frame. Every model (a cart, a club,
what is held, mine pinned to the camera too) is drawn by the one lit prop path
(`src/renderer/prop_renderer.h`, `prop.vert`, `prop.frag`): lit where it is in the world by
the sun, the shadow map and the night lights on the side facing them; a new
model file needs no shader or drawing code. Everything standing in the world
casts the sun's shadow: a model casts from the prop path's own uploads
(`prop_frame.h`), anything drawn outside it (flags, signs, fence posts,
figures) from the world markers' upload or the static caster list
(`src/renderer/shadow_casters.h`); a flagstick's pole casts exactly, outside the
map (below). What never moves is uploaded once per course
(placed models, sign and fence casters, tee boxes, cups) and carries its glow
floors as slots (`prop_glow.h`) the frame fills, so night glow is never baked
into it; what moves is built and uploaded once a frame (`stage_frame_geometry`),
only when it changed, and every view and the shadow map draw the parts they
show from that upload.

**A knocked-out golfer's body is the golfer's figure lying on its back**
(`src/renderer/lying_body.h`, instances in the markers' avatars part), head
at its yaw's end, every part inside the body's solid box and resting on the
ground under it; its bag lies beside it (`lying_bag_frame`). Presentation only:
`core/render_bodies.h` reads `bodies_in_world`.

**One animation, seen alike by everyone (owner decision, 2026-11-30).** What a
golfer visibly does (smoking, drinking, a dap, checking the watch, a swing,
handling the bag) is seen by every player online, not only by its owner. Each
animation is one pose function of the holder's frame and the time since the
action started, used by my first-person view, my figure, other players'
figures and shadows. A view may change only the holder's frame and scale,
never the grip, path or timing, so no view keeps its own copy of the numbers.
Online the start time comes from the action's server row (as the dap's
does), so client and server agree on where each animation is. A test for each
animation poses it in the first-person and figure frames and fails when the
two differ, compared in the holder's frame.

**My own view is my figure, cut to what eyes see (owner, 2026-12-07).** One
pose, two ways of looking at it (`figure_view`). Others, mirrors and shadows
see my whole figure. From my eyes, through a picture far narrower than real
sight, only what is out in front is drawn (`world_marker_batch`'s `my_body`):
my forearms (an arm without an elbow from halfway down), the hands and what
they hold, my watch, and over the ball my shoes where the stance puts them,
the golfer's check of where the ball sits. Never shoulders, upper arms,
torso, head or legs, and never a first-person copy of any part. At address
the camera is my figure's eye (`figure_eye`), with the body scaled to my height
and bent by `posture_at_address`. The swing leaves that eye still. Tests
hold the camera at the figure's eyes for every club and both height extremes,
and sight the ball and the clubhead past my arms. At address the drawn face's
centre from heel to toe lines up with the ball's centre, its plane touching
the ball and its sole on the support, for both hands and every height and setup.
The club fit reads the face panel itself, including its loft.
The standard golfer soles the club at its lie; other heights use the shared
posture's shaft angle, and on a slope the club tips with the ground. Only the
watch is enlarged in my view, and only as it comes up. It is worn as a real
watch: on the back of the wrist, `from_wrist_meters` up the forearm from the hand,
square to it, its strap drawn round that arm's own thickness (`watch_pose.h`);
raised, the forearm crosses the line of sight level on screen. Holding N raises
my compass (`renderer/compass_pose.h`, `player.compass`) in the hand without the
clubs (the watch's, so the two take turns): flat in the open palm in front of the chest, the view tilting down to
it, its needle turned to true north (world -Z) whichever way it is held;
everyone sees it raised, on the watch's shared timeline. A carried club, rake, flag or sand bottle
lies against the palm inside the curled fingers (`held_bar`, `hand_round`),
never through the hand. At a cart's wheel the
driver's hands hold the rim at ten and two and turn with it (`cart_wheel_grips`):
each fist closes round the rim, the palm against it and the fingers curled
back round it as far as its thickness lets them, the thumb along it towards
the top, and the forearm ends where the hand starts. As the wheel turns each
fist rolls round the rim in line with its forearm, so the wrist stays straight
even across the top; turned further than the arm reaches, it slides back
along the rim to the nearest place it does rather than stretch the arm. A
hand going from one pose to another (the wheel, the lap, the seat back, the
raised watch) turns as a whole the shortest way on the same easing as its
wrist, never by blending directions, so it cannot snap or spin; where that
turn would be more than a forearm makes directly, it passes through the hand
relaxed onto its forearm first, so the wrist never bends back (the watch
raised from a wheel turned to full lock). The raised watch is held where I
look but no further round from the chest than an arm reaches, so looking
back from a seat it comes round with the body. `tests/hand_motion_tests.cpp`
bounds every such change per frame and keeps the arm from stretching or the
wrist from folding back.
Every arm ends in a hand, seen by everyone and in first person (owner, 2026-12-16):
where no grip, dap or raised watch gives it one, it is the watch's fist at the
arm's end (`renderer/figure_arms.h`, one arm path for the figure, my forearms,
the arm the watch rises from and the hands). Looking back from either seat past
`cart.look_back_degrees` (`game/seat_look.h`), the torso turns round on the seat
by `look_twist_degrees`, far enough that the seat back is before the chest, and
the arm on that side lifts clear and rests its wrist on the seat back's top on
that side of the body as turned round: turning right, the right hand is on the
cart's left and the screen's right (the cart model's `seat_back_*_wrist`, and
`rear_seat_back_*_wrist` from the rear seat behind the driver, mirrored on the
passenger's side). The hand lets go, is drawn in before the chest and
carried round as the body turns, then swings round beside the shoulder the way
the body turns, arcing over the seat back clear of it and down onto the top
in one movement before the fingers settle over it: the
elbow below the hand and in front of the chest, never behind the back or in
the seat back, and the fingers over the top. The driver's other hand slides to the wheel's top and holds it there; the
head follows the view; the pelvis stays seated, and a tall golfer hunched
under the roof (`game/seated_body.h`) turns about the leaning spine, never back through the seat.
Changing shoulders lifts the planted hand, unwinds, then reaches with the other
arm, and near directly behind the shoulder looked over holds until the view is
`look_cross_degrees` past it. Others see it from the gaze in my motion, sent
seated in `net.seated_gaze_send_radians` steps. These shapes stand
until the figure's rig (`docs/todo/figure_cart_covers.md`) replaces them.

The swing's arms (`renderer/swing_pose.h`) follow the club's actual grip
and shaft, with bent elbows and two hands, from the same takeback share in
first person and on a figure. The figure's arms cast its shadow; its hands
and club use the shared prop upload. A stronger shot takes those arms
further back. After impact it continues through to a held finish, as a real
swing does: the hands high on the target side and the club over the head and
down behind it (`swing_club.cpp`). How far is `finish_by_backswing`: a chip's
finish is short, from a three-quarter swing up it is full. Putts mirror their
backswing in a short through-stroke. `swing.json` owns the through-stroke timing, and
`swing_club_raise` supplies the same curve to my figure, mirrors, shadows
and other players. My finish has its own presentation clock, so a short putt
stopping does not cut it off; moving away or beginning another action ends it.
An idle motion likewise preserves another golfer's finish until they act or move.
The shot camera remains at that golfer's address eye; only gaze tracks the ball.
Returning walking control preserves both the eye and the gaze.
The can and cigarette share `item_use_grip` and the can's
tip-to-pour timeline; a figure supplies only a mouth-anchored frame and scale.

**The dap** (`src/renderer/dap_pose.h`) is a right-hand greeting for everyone,
whatever their golf handedness: the hand raised thumb up with the fingers at
the partner, swung in faster and faster until the palms slap side by side at
the pair's contact point (where `dap_slap` sounds, once per pair, never for a
pair first seen after the contact), the fingers and thumb curled round the
other's hand, held, then let go. The hand is seven blocks (palm, the four
fingers as one band per joint, the thumb's three; box faces from
`prop_pieces.h`), and the arm is bent at a ball elbow, the same limb for a
figure and in first person; other hands are the resting fists above. Its placement tests project both hands for
first person, the partner and an observer; `mmorpgolf-picture-check --dap=<label>`
writes review frames of all three.

**Every bag holds its clubs' heads** (`renderer/bag_batch.h`
`append_bag_clubs`): the club models themselves, one per club still in the bag
(not carried, not laid down), each through its own opening in the bag's
divider top (the bag model's `slot_N` points: rows from the pocket side, the
longest clubs standing highest, to the strap side), leant out of the bag's
middle with its toe pointing that way, so the heads spread like a bunch of
flowers with their soles up to a golfer looking down in; a bag on its way
(`handled_props`) keeps them. Each club has its own model, its family's head
(driver, fairway wood, hybrid, iron, wedge, putter; `tooling/art/make_club_props.py`)
as `base` and its sole's `stamp` (`3`, `7`, `PW`), its letters alone (the face
clear round them) painted like a prop board and turned to read left to right
from the eye on clubs near it (`renderer/club_stamp_display.h`). **Looking into my bag**
(`game/bag_view.h`) the view eases down to its mouth
(`player.bag_view.ease_seconds`, `frame_back_meters`, `frame_above_meters`) and the highlighted club lifts
`bag_view.lift` out. The freed cursor picks by zones, not by hitting a head
(`bag_club_at` in `core/render_gear.h`): each head at rest owns a square
zone on the screen out to where the next head's begins, so the zones tile the
bag with no gaps and never move as a club lifts or the view settles; the
highlighted club keeps a border until another head is clearly nearer; only
a moving or clicking cursor changes the highlight, so it never fights the keys;
a click takes what is highlighted, and a click off the bag takes nothing. The lifted head has its short label (such as SW) above it; the destination carry row uses bright text. Carried clubs leave selectable empty openings for putting them back. The prompt names the club and
whether F adds, swaps or puts it back; no carry distances or recommendations. Clubs laid down
lie on the ground, face up (`lying_club_frame`), drawn to everyone in their
owner's room.

**The crowd is instances, never rebuilt vertices.** Every piece of a model,
and every part of a figure and its ball, is a `mesh_instance`
(`src/renderer/mesh_instance.h`): the matrix that places one of the canonical
meshes (a unit cylinder, sphere, quad, dome or torus, uploaded once by
`instance_meshes.h`), its colour, alpha, glow floor and tube, 72 bytes. The
torus is its ring's centre line with the tube's normals; the shader pushes each
vertex out along its normal by the instance's tube, so any ring and tube
thickness (the steering wheel's rim) is one closed mesh, never jointed rods. The vertex shaders (`prop.vert`,
`world_marker.vert` with `INSTANCED`, `shadow_map.vert` with `MODEL_CASTER`,
all through `mesh_instance.glsl`) place the mesh, so no placed vertex is built
on the CPU or uploaded: forty walking players cost about 300 KB a frame, not
12 MB. A view draws each part as one instanced draw per mesh, by
`glDrawArraysInstanced` with the attribute pointers moved to the first instance
(OpenGL 3.3: no base instance). A new moving thing is drawn by appending
instances to the prop batch or the marker batch, never by transforming vertices;
the marker batch's world-space triangles (cups, flags, poles, collectibles,
feet, tee boxes) are the exception, kept as vertices because they are not a
placed canonical mesh or are uploaded once. A draw is by mesh, not in the order
appended (blended pieces only ever mix spheres, which stay in order). The
shadow map's tracking of moving casters follows the corners of each instance's
mesh box (`placed_corners`), never fewer movements than its vertices make.
Tests and the one geometry query that needs placed vertices (a rolled cart's
lowest point) use `opaque_vertices()` and `instanced_vertices()`, which place the
canonical mesh by the same matrix; a placement test projects those, so a wrong
sign fails.

The sun shadow map's reach and its fade are centred on the camera's position, never offset by its
look direction: turning the camera must not move the coverage or its fade
through the world. Only the sun and moving casters move shadows: the map's
grid lies in the sun's frame, so the map keeps one sun until the real one has
turned `map_sun_degrees`, whatever draws it again, and fades from the old sun's
map over `map_fade_seconds`; its square moves by whole texels once the camera
is `map_recenter_meters` from where it was centred (`shadow_map_schedule.h`).
It is a cached image, drawn again only when it can look
different (`shadow_map_pass.h`): a caster, the map's sun or square, or
sway moved a leaf more than
`map_pose_texels` of a map texel from where the image drew it
(`tree_pose_drift.h`, `caster_motion.h`). Moving casters (figures, carts,
flags) are not in it: they cast from a map of their own over
`map_moving_extent` round the camera at the held sun, drawn when one of them
moves that share of its texel, so a walk or a drive never draws the trees
again; beyond it they cast no map shadow. The SHADOWS setting doubles both
maps' texels per step from `map_resolution`. A model looks itself up on the map
`map_normal_offset_texels` out along its normal (`prop.vert`), so a texel's
depth across its face never shades the face itself; the ground keeps the
depth bias alone, as an offset would slide its shadows at a low sun. The wind changes the cached image,
never the static buffers. Every shader that includes `shadow_map_light.glsl` is
told its texture unit by `shadow_map_pass::bind` (the one place);
`mmorpgolf-picture-check` reads it back from every linked program.
A flagstick's pole is thinner than a texel, so it is never drawn into the map: its
sun shadow is an exact term inside `shadow_map_light` (`flagstick_shadow.h` mirrors
it for tests): a point is shaded where the ray to the sun passes within the shadow's
half-width of the pole, that is its real radius or half a pixel where wider, the pixel
measured on the receiving surface in the way the shadow's edge faces (from the screen
derivatives of its world position, so the picture, the zoom and the mirrors each have
their own and a shadow lying across a grazing view is still a pixel thick), for every
standing pin of the area (a uniform block the shadow pass holds, `max_shadow_flagsticks`, which a
content test holds every shipped area to) and with no map reach or edge fade. The
sun shafts read the map alone.

**Light in the air is real, never boosted.** The air's light all lives in
`lighting.glsl` (on the CPU for tests: `src/renderer/scattered_light.h`):
the haze glows toward the sun (Henyey-Greenstein, `sun_glow_at_sun`,
`sun_glow_spread`), thick as real visibility says (Koschmieder: 3.912 /
visibility); the night lights' beams scatter by the real inverse square,
softened over the lamp's housing (`beam_core_meters`), as bright as a surface
at `beam_near_share` of the reach; the low mist is exponential height fog
integrated in closed form. Every shader hazes as if the air in front were in
sun; the sun shaft pass (`sun_shaft_pass.h`) then takes out the glow of the
air in the shadow map's shadow, and the trees' and floodlights' shadows out of
the nearest floodlights' beams (`lamp_shadow_pass.h`, maps drawn when a
lamp, the casters or their wind pose change by `map_pose_texels`). A thin mist lies all day, so the view fades out
within a kilometre and shafts are faint in clear noon air, strong in mist and
fog, and a beam is bright at the lamp and faint by the ground. Not
done: a 3D grid of light cells (froxels) needs compute shaders, which macOS's
GL 4.1 lacks, and costs too much as fragment shaders; screen-space god rays
work only with the sun on screen and read as a lens trick. Tune the air by eye
in the visual tour with the F2 panel (`docs/development.md`).

**Words in the world are sign faces.** Hole signs, way signs and prop boards (the
bus's destination, the tee book's title) are painted with the pixel font into
small textures (`renderer/hole_sign_batch.h`), rebuilt only when what they say or
where they stand changes (the hub's clocks, once a game minute); never letters made of geometry. Board placement is the
model's `board_center`/`board_size`/`board_normal` points. Way-sign lettering is one
fixed scale (the `way_sign_number` style) at one texel density: the board's length
grows with its label (`way_board_length`, `way_sign` tuning), never the text shrinks.

**Maps are drawn from game surfaces, never render meshes.** The paper course map
and the hole signs' faces classify the ground by `surface_at`
(`src/game/area_surface.h`, the one rule `sample_area` plays by: zone, else the
hole's ribbon, else rough) and print it in the maps' own inks (`lighting.json`
`map`, `src/renderer/map_ink.h`), never the 3D ground's colours, as flat ink. A
hole sign's map (`renderer/hole_sign_map.h`) prints a zone's or a hole's ground
on the sign's own dark ground (`sign_ground`), turned as the hole is played up
the upright board (tee at the bottom, pin at the top, a north arrow in the
corner that hides least of the hole) and drawn to be read at a glance: greens,
bunkers, water and the hole's fairway outlined (`sign_outline`), the tee box
and an arrow the way it points, the line of play dashed up to the green
(`sign_aim`), and a big flag on the pin (owner, 2026-12-21); the course map prints every texel with ground in the surface's ink, the rough
included, and shows paper only where there is no ground. Trees on the course
map are canopy discs of the crown's real radius (at least `least_tree_radius`
texels) with a shadow to the lower right and a one-texel outline round the wood
they form; a flag marks every pin (`src/renderer/map_texels.h` is the printing
they share). The course map is always north up (owner, 2026-12-21), on paper
shaped to the course: as much wider than tall as the course, from square to
`course_map_most_aspect`, so it is as large as fits; the importer's
`world_box` shapes the land the same way. Open, the wheel or a touchpad's two
fingers up and down zoom it about the point under the cursor, out to the whole
course and in to `setup.map_zoom_most` (`game/course_map_view.h`). Zoomed in, a
left-drag, two fingers, the arrows or the right stick move it; the sheet is
magnified, not repainted, and what lies off the paper is not drawn. The course map's
sheet (`src/renderer/course_map_sheet.h`) is built from the `play_area` alone once per
course load and painted with `overlay_raster.h`; it is static, never picking out
the hole played or drawing lines of play (only the player, ball, bag and left-club icons
move); everything it prints (cart paths, fences, trees, pins) comes from
the area's data. My clubs left in this place use their existing club-class
icons at their ground positions, with edge arrows like the ball when off paper;
hole numbers keep clear of them. Picked-up clubs disappear from the map.
No map reads a render mesh, vertex colour, material overlay, turf,
grass, pond-bed mud, chunk, cull or GPU buffer, so changing how the 3D ground is
drawn cannot change a map. Tests print every shipped course's map and check its pin
on green, its tee, its greens' area and that the paper's ground has no gaps.

The tee book's course cards show the placed holes as a simplified whole-course
map (`renderer/menu_card.h`), fitted to the card without mirroring. Fairway
ribbons, zone triangles and tee/pin marks are clipped to its frame. Their
time, weather and wind badges show current conditions at the course, not a
forecast for a tee time. The pixel icons are agent-drawn placeholders marked
`ai_generated: true`; the owner intends to replace them.

**The ball, cup and flag stay readable at every time of day.** Contrast tests
in `tests/content_tests.cpp` check them at every palette key and at night:
when one fails, fix the palette, not the check.

**Sound comes from where it happens.** Every sound in the world (a strike, a
landing, a cart, a bump, a use, mine and others') is pushed with its
position (`src/game/world_sounds.h`) and heard from the camera as drawn,
quieter with distance by inverse distance and panned by direction
(`src/audio/sound_placement.h`), carrying as far as its manifest entry says.
Menus, the HUD, thunder and the ambience say `placed: false`. Birds and the
terrace's chatter are placed loops (`hub.json` `ambience`, category `world`); the PA
call, the bus's horn and its idling engine come from the hub's model points
(`play_area::hub_sounds`). Range strikes of other players reuse the club's hit
sound, which carries as far as its `max_distance`. The hub bus's door leaf (part tag
`door`) swings about the model's `door_hinge` while it boards, over the model's
`numbers` `door_swing_seconds` to `door_open_degrees`. The open state is the game's
(`bus_doors_open`); the renderer only advances the swing with frame time and draws
the leaf each frame (`append_bus_doors`), so the static props never rebuild for it.
A new course, or a clock not yet known online, stands the doors at the state.

**The cart radio is heard from its cart and played from its face** (owner
decisions, 2026-12-03). It plays the player's own songs (`game/radio_playlist.h`;
listing and loading on a worker thread, `audio/radio_feed.h`) on its own track
and group, clean, placed at the radio in the cart it was last pressed in, so
it fades as I walk off and keeps playing; `radio` in `sounds.json` says how far
it carries, `radio_volume` how loud. Offline nobody else hears it; online it is
shared by song hash (networking rules, **Shared cart radios**): listeners play
their own identical file, and the display says when their folder lacks the song. In
either seat, the right button frees the cursor (`core/effect_cursor.h`) and a
click on the dash radio's back, play/stop, next or mix button, or the volume
knob's left or right half, works it (`core/cart_radio.h`, projected through the
camera as drawn). Radio controls affect only the in-game radio; they never
send system media keys or control other applications. Holding next or back
searches the song like a CD player: short fragments heard between jumps, faster
after a while, the display showing the time into the song (`search` in
`sounds.json`'s `radio`). Its display's dots are lit in the
model's `radio_lit` at the `display` glow floor, the song scrolling when longer
than the display. It stops when I leave the course.

**Text always goes in a box.** Draw with `draw_label` / `layout_text`
(`src/renderer/pixel_font.h`) into a `ui_rect` cut from its panel, never at a
free point or a hand-picked size; the layout picks a whole-number scale, wraps
or shrinks, then ellipsizes. A test draws every screen at 4:3, 16:9 and 21:9
and fails on any cut-off label: make the box bigger or the string shorter.

**The camcorder, tape and TV passes are never optional.** Scene (low-res HDR)
→ camcorder (`camcorder.frag`: iris, white balance, tone curve, bloom, smear,
gain noise; the rangefinder's eyepiece is part of the scene) → tape
(`tape.frag`) → overlay (HUD, menus, never bloomed or noisy) → TV
(`crt.frag`, window resolution, last; nearest vertically, soft horizontally).
The camcorder doesn't repeat what the tape owns. Paused, the scene and
camcorder hold their last frame while the tape plays on. The tape wear setting
blends the tape wear between `picture.json`'s fresh and worn. Isolated one-line
luma detail twitters between fields (`tape.twitter`, independent of wear,
0..0.3); two-line bars and step edges stay still. The field clock advances at
signal rate, capped to one change per presented frame to avoid stationary
parity at 30 fps. HUD and menus are added afterwards. The line count is art direction (`picture.json`'s `scene_lines`, 360), never a
setting (owner, 2026-12-06: the earlier finer preset was removed because the
standard picture looks better). Each scene line is a whole
number of window rows (`picture_size.h`); square pixels and even scaling hold at
every window size. The factor never leaves the UI fewer than `ui_lines` rows, so a
window between whole multiples (a maximized window) gets a finer scene, not a cramped UI. Effect sizes keep their size on screen: tape effects (grain, blur, wobble,
dropouts, tracking, head switch), bloom, smear and halation are fractions of the
picture height; the HUD, text, the camcorder's gain grain and the TV's
horizontal beam blur are in "UI pixels", blocks of `unit` scene pixels
(`picture_size::unit`, about `scene lines / ui_lines`), so they keep their size if
the line count changes; scanlines fade with window rows per scene line (none at one). Deliberately
fixed in scene pixels instead: anti-aliasing floors (`blade_min_pixels`, flagpole
width, the eyepiece mask margin), so a finer scene shows finer detail. Layout
tests cover the UI grid at 4:3, 16:9 and 21:9. Nothing flashes the whole screen during play
(never at address or during a shot; lightning only while walking). The
renderer's clock never reaches gameplay. For every rendering decision, ask
whether it looks more like a consumer camcorder tape from 1989 or less.

**A scene pixel that is not finite is a fault, fixed where it is made (owner,
2026-12-16).** One NaN or infinity spreads in the camcorder: the smear sums
its whole column and the bloom a box round it (the white blip). The camcorder
never replaces or hides one. Every frame the scene is drawn, in play and god
mode alike, `scene_fault_pass` counts the pixels of what the camcorder records
that are not finite and reads the count back by transform feedback, a few
frames later, never waiting on the GPU (`FLT` in the profiler, about 0.07 ms).
`scene_fault_watch` logs a fault with the view of the frame that drew it
(course, camera, renderer clock, hour, weather, frame, count) at most once per
`scene_fault_report_seconds`, counting the rest; in god mode it saves that view
as `captures/fault_<time>_<frame>.json` for `mmorpgolf-picture-check --capture`.
Shaders keep their arithmetic finite: no `normalize` but `unit_or`
(`guarded.glsl`, included before anything that calls it) with a meaningful
fallback (up for a surface, the normal for a view); `pow`, `sqrt`, `log`,
`asin` and `acos` take clamped arguments and `atan` one argument, or the call
is listed with its reason in `tests/shader_guard_tests.cpp`. A division is
reviewed by its denominator's range. `--faults` checks the count against
injected NaN and infinity, and the guards at their edges, on the GPU.

**The eyepiece's throwaway is not shaded.** With the rangefinder up, the circle
of the main picture and the corners of the zoom's square are replaced, so the
renderer writes the nearest depth there first (`eyepiece_mask.frag`,
`eyepiece_pass::mask_scene`, `begin_zoom`) and the depth test rejects
everything, and a terrain chunk, tree cell or grass block whose bounds project
wholly inside the circle is not submitted (`frustum_hides_aabb`; shadow maps
and mirrors never carry the disc). The mask stops `eyepiece_mask_margin_pixels`
short of the edge, past the sun shafts' two-pixel depth reads, so every pixel
the eyepiece keeps is bit-identical (`mmorpgolf-picture-check --eyepiece`). With a
pond in either view, or the eye under water, nothing is masked: water reads
what lies beside its pixel (`water.frag`). The trees' depth-first decision
still counts the hidden ones, so the draw mode never changes.

**Names follow the zoom.** With the rangefinder up, a name tag whose figure the
eyepiece's disc covers is projected through the eyepiece's zoom
(`project_through_eyepiece`) and drawn only if that lands inside the disc, its
font-pixel quads clipped to the disc (`clip_to_eyepiece_view`); outside the disc
it is as without the rangefinder. The flag brackets use the same zoom; other
overlay items placed in the world still project with the main view.

**Water reflects the real scene.** Each visible water level gets a mirrored
scene pass, clipped at its surface, with a 2x2 supersampled source resolved to
quarter scene resolution (`reflection_pass.h`,
`water_reflection.h`). Current-frame depth queries reject occluded water
planes before drawing; no previous frame decides visibility. The pass is cropped
to the picture rectangle the water's lookups reach (`water_crop.h`): a crop matrix
on its projection, aligned to the full picture's texel grid, so terrain, trees,
grass and props are selected by the crop's tighter frustum. The rectangle is the
water's clipped footprint widened by the most `water.frag` can move a lookup
(its tilt, smear and slopes, from the style and weather: `water_reflection_reach`
mirrors the shader, and a test reads its constants from `water.frag`); where it
cannot be bounded the whole picture is captured. Change that lookup and the
reach together. The whole-picture capture is the test oracle, not a path. It draws the ordinary backdrop, ground, grass, full
trees, props, figures (mine too, with my gear) and flags through the same lighting path. The reflected
low mist follows the two physical legs above the surface. Water samples that
image, distorted by its world-fixed waves; there is no screen march or sky
fallback. The sky disc is integrated by the filtered glint, so it is not also
painted into the reflected backdrop. Ripples too small to resolve pass their slope to reflection blur,
projected-area Fresnel filtering and the broadened sun glint in `water.frag`
(`water_light.h` mirrors Fresnel for tests). Rough water also streaks the
reflection down the picture, by its roughness (`streak_spread`), as real
ripples do. The lookup integrates the smear densely and a bounded pixel
footprint; its one-texel crop guard includes that footprint and every tap clamps
inside captured texels, never the unused part of a pooled target. Quarter-scale
reflection textures are retained. Reflections continue all the way to the pond's
outline: there is no shoreline mask or reflection-free band. Unresolved projected
wave frequencies transfer their slope to smear. Fading normals must never turn a
windy pond into a flat mirror. Wave faces pointing into the next wave see the
water's own light, as the share of the undrawn slopes that tilt the ray down
(`water_masked_share`), never a per-pixel noise pick, which speckles far water. Shallow angles reflect more; never fix a pale pond with
exposure, a distance fade or a reflection cap. `GPU REF` measures the extra
scene passes separately. Lower their resolution if needed, never substitute
a different scene. The rendered water check includes an off-screen tree and
compares every cropped mirror with the whole-picture one, and compares frozen-wave
camera motion with a
twice-resolution mirror.

**The cart's rear-view mirror reflects the real scene too.** Its glass is the
cart model's one `mirror_glass` panel; the ponds' plane-mirror path
(`plane_mirror.h`, `reflection_pass.h`) captures it at the same quarter scale,
cropped to the glass, with the haze and low mist following the physical path
in front of the glass (the lighting block's `mirror` plane). One glass is
captured per view: the nearest within the model's `mirror_reach` whose face
the eye is in front of (`cart_mirror.h`); every other glass shows its lit
`mirror` colour. The prop shader draws the captured glass from its capture
times `mirror_reflectance`, the one exception to every prop being lit the same
way. A pond's reflection shows the glass in its lit colour; the glass's own
view leaves it out. Ponds are not drawn inside the cart mirror's view, as in a
pond's (owner, 2026-12-21: left out until nested reflections are worth their cost).

**The ground has coarser levels for mirrors.** At course load each terrain chunk gets `terrain_lod.levels`
index lists on the same vertices (`render_mesh_lod.h`), thinned by collapsing vertices that touch no other
chunk and no mesh edge, so a chunk's border never changes and chunks at different levels meet without a
crack. Turf and blade kind never move (a vertex that differs from a neighbour is kept) and colour, normal and
sky values move by at most `attribute_error`. Level k is within `finest_error_meters * error_ratio^(k-1)` of
the full mesh, which stays the oracle and the only ground in the picture and zoom.
A mirror draws a chunk as the coarsest level whose error, at the chunk's nearest point to the mirrored eye,
spans at most `mirror_max_error_pixels` of the mirror's own picture, as the trees' `max_error_pixels` does.
The material overlay and cart paths stay full detail and are lifted over a coarse ground by that error
(`u_lift_per_depth`, `terrain.vert`), so a coarse ground that rises over the full one never buries a green or
bunker; the grass field, tee boxes and props are placed on the full ground and sit at most that far
(sub-pixel) off the coarse one. The levels are built only when a course loads, and cost index memory
(the ledger counts it): keep it inside the 256 MiB logical cap. `mmorpgolf-picture-check --water` compares
pond mirrors through the whole renderer with the full ground, and draws them at 8 pixels, which must fail.

**The ground's vertex is 32 bytes** (`render_terrain_vertex`, `terrain_vertex.h`): position as floats, the normal as
`GL_INT_2_10_10_10_REV`, colour, rough, paved and sky as normalized bytes, turf and blade kind in steps of 1/127
(0, 1, 2 exact) and the eight horizon sines as bytes. Every setter rounds the way the GPU reads the value back, so the
coarse levels' attribute error, the grass field and the cart paths see the vertex as drawn; the rounding is fixed steps of
the value (0.1 degrees of normal, 0.002 of colour), never of the view. Add an attribute through the setters, not a field.
A pond's bed is the zones' overlay inside its outline (the ground under it is the bank's grass, so no mud shows past
the outline on a ground triangle across it): the normal's spare bits mark it and its rough byte holds its depth under
the pond's level (`set_pond_depth`), which is linear across a flat triangle, so `terrain.frag` turns it to mud per
pixel (`pond_bed_fade_meters`) and the brown band follows the true outline, not the ground's cells.

**The rough grows only on the rough.** The zones' overlay alone draws their
shapes: the ground under it is drawn in what `sample_area` finds there with
no zone (`make_ground_render_mesh`), so no zone colour leaks past its outline.
At course load, `bake_grass_field` samples the actual ground and the exact bare
triangles of zones (ponds included), paths and tee footprints on one
world-fixed 0.5 m field, one 32 m tile at a time (`grass_baker.h`): the dense
field never exists, a tile's nodes are what one dense raster gives (later
triangles decide height ties) and no tile is rerasterized when the eye crosses
a cache window. A pond bed may keep the bank's grass colour without
growing blades.
A spatial index of the exact bare edges keeps the bake local. It keeps
height, grass kind and distance to bare ground (capped at 32 m, beyond the largest accepted blade reach).
Tiles are kept packed (`grass_pack.h`): height a whole number of 1 mm steps on
one global step from a per-tile integer base (so a shared border node decodes
identically; float heights where relief exceeds 65 m), clearance and kind in
their GPU encodings, five bytes a node at most; a tile no accepted blade can
grow in is not kept. The packed tiles (164 MiB at Hedensted) live in a
disposable cache file (`grass_cache.h`, `<pref>/cache/grass`, keyed by a hash of
every input of the bake and the format, rebuilt when stale or damaged, no
migration), so the next load skips the bake; if no file can be made the field
stays in memory (over the RAM budget, reported as `grass_storage=memory`). A
tile that cannot be read is not drawn and is retried after a wait.
A root grows only where interpolated distance clears its maximum blade reach
plus half the field cell's diagonal (0.354 m). The same clearance holds in every
ring. No blade grows over a cell with a node that has no ground.
The GPU holds the field as fixed 32 m tiles (64 cells and a shared closing node)
on that one global lattice: height R32F, clearance R16 rounded down (never up),
kind R8_SNORM, one array layer per resident tile, a tile table, and no
filtering across tiles. Clearance is interpolated in the shader from its texels,
so rounding down is the only error beyond the 0.354 m (its margin is 4.5e-4 m;
a step is 4.9e-4 m, and rounding down only removes blades). Residency (an LRU
cache of at most 7 MiB of layers, `grass_tile_store.h`) chooses which immutable
samples are stored, never which roots exist: a draw first makes the tiles its
visible blocks stand in resident, so no frame shows missing grass; each frame a few tiles round the eye are
fetched ahead (all of them when the field or the eye jumped, before the views),
only into layers no draw used recently, so turning finds them resident; tuning
asking for more tiles than fit is drawn in batches, each tuft in the batch that
holds its tile. Tile bounds select blocks; nothing scans the terrain per view. Thin bare slivers are included even between field nodes. Each tuft's
root, yaw, height and lean come from its finest world cell; coarser aligned
blocks retain their lowest-ranked member. A retained tuft is drawn once,
widens continuously with distance, and thins by width; its drawn width never
falls below `blade_min_pixels` (the blade fades in proportion, alpha blended),
so blades finer than a pixel keep their coverage as the eye moves. Nothing remaps or
reseeds as the eye walks. `tooling/picture_check` checks bare-ground exclusion,
retained root identity while walking, ground-level fairway views and the
rendered rough's motion (`--motion`: scene against a twice-the-lines
reference, by distance band); the
`GRASS_DEBUG_RINGS` shader define colours the density levels.

**Messages say how serious they are.** A failed request, lost connection or
unexpected invalid action is an error (`game/message_severity.h`), named by
its producer and carried through `game_notice::severity`,
`render_data::notice_severity` and `render_startup_menu::severity`. `set_message`
replaces text and severity together; never infer severity from wording or ids.
Only errors use the red text, border and background. Ordinary preparation is
silent until `net.notice_seconds` has passed, then a neutral status says it is
still waiting. Travel has its own screen; a connected room handoff says nothing.
The scorecard owns a group's wait.

Consequences are short world words (`game/world_word.h`), rising and fading
at their event's position through the shot-number drawing path: `+1 WATER`,
`+2 BALL HIT`, `EARLY`, `LATE`, `TAKEN`, and `BAG ON BACK`. They share the
shot-number lifetime, rise distance, size and fade tuning. Repeated attempts
at the same obstruction share one word while it lives. A server race still
restores the complete authoritative row before showing its word. Prompts do
not offer occupied tees or an unbooked hub bus, or address with a bag on the
golfer's back; holding F to lift a practice ball remains available.

**Prompts are actions, never controls.** A prompt line says what a key does
here now (`game/prompts.h`): `PRESS F TO <ACTION>`, `HOLD F TO <ACTION>` or
`WALK IN TO <ACTION>`, one text style in one box at the bottom centre, stacked
when there are more, the first what F does. Only what can be done is offered
(a taken seat offers nothing). Controls that always work (G, B, C, Caps Lock,
Ctrl, Tab, the wheel) never get a prompt; they are listed with the controls.
The `interact_prompt` setting hides every prompt.

**Menus.** The main menu has the logo over PLAY, PLAY ONLINE and QUIT,
then SETTINGS, CONTROLS and LICENCES as icons, labelled when selected.
The title logo (`renderer/menu_logo.h`) is drawn
by code: the name in white letters standing in a hill of grass, feet sunk in
it, each O a golf ball; under the words a divot (`renderer/menu_panel.h`), a
ball on a tee by the selected one. All of it is lit from the upper left and
shaded in blocks of the menu text's font pixel (`renderer/overlay_shading.h`),
and all its grass is one blade texture. The logo appears only with the live menu background. Startup and loading use a plain loading notice over black until that background is ready.
Menu backgrounds use a fixed camera in the current place looking level north,
its lens shifted up past the horizon, so rain falls straight down the picture
(fewer, paler drops, `menu_rain`), with that place's normal in-game clock and weather. They are drawn a pixel to each of the menu's own
(`renderer::render_menu_sky`), so sky, rain and title share one pixel size. Draw only the existing sky
and weather through the camcorder, tape and TV passes; keep them live while a
menu is open, including pause and settings. No course geometry or held props
show behind a menu. `renderer/menu_backdrop.h` frames the view without changing
the gameplay camera.
The visual tour starts only from `MMORPGOLF_TOUR`. Esc while walking opens
RESUME (selected), HOME, QUIT, BALL RELIEF and the settings and controls icons, with no title or
confirmation. Esc resumes. HOME returns to the hub online or practice ground
offline; QUIT exits the game.

Settings have Customization, Sound, Screen, Controls and Account tabs,
changed by Q/E or a click. Typing searches all settings across tabs, while
keeping the current tab selected; clearing the search restores that tab's
list. Account holds linking and signing out. Each screen has one frame;
titles name places, never questions. No menu has a key-hint footer. The
controls screen owns those instructions: a tab each for the mouse, a laptop's
touchpad and the controller, opened on the way last played (`core/controls_screen.h`)
and changed by Q/E or a click, each split into on foot, in a cart, over the
ball (looking down, looking up) and the bag, menus and map. The main menu,
settings and the pause menu all open it. Licences are pages from
`interface/licences.json`; full distribution notices remain in `THIRD_PARTY.txt`.

**What is on screen.** One place decides every HUD element from the game state
(`core/hud_frame.h`); nothing else turns one on. The startup menus and the visual
tour show no HUD.

| Element | Shows | Where |
|---|---|---|
| Effect shelf: OFFLINE | offline play | top right, left of the club display |
| Effect shelf: my bag | play started: on the cart, on my back or set down | top right |
| Effect shelf: effects | while one runs on me | top right |
| Club display | a row per carry slot: each carried club (class icon and name, the one in hand bright, the destination slot bright looking into my bag), mine laid down (DOWN), free hands and locked slots (their level); burned in like the camcorder's text so it reads over cloud and dark | top right |
| XP drops | as XP is paid | top left, mirroring the club display |
| Name tags | online: other golfers in view | over their heads |
| Prompt lines | what F does in reach, holding F to lift a ball or work a flag, walking into a free cart seat (setting `interact_prompt`); looking into my bag, the highlighted club's name | bottom centre |
| Shot preview | at address, until the swing | over the ball |
| Swing dial | at address, never with the putter (`renderer/swing_dial.h`) | bottom right |
| Putt meter | at address with the putter: the head's way back along the ground behind the ball, lit to the dialled backswing, dim to the longest (`draw_putt_meter`) | on the ground |
| Shot number, paces | my shot struck; pacing a putt | over the ball |
| World words | a penalty, timing miss or physical obstruction | where it happened |
| Green read | crouched on a green | on the green |
| Rangefinder | Ctrl held | the eyepiece |
| Scorecard | Tab held; the round's results | middle |
| Course map | M toggles, Esc closes: the course and, online, my room | the paper |
| Notice | an error, or a status (above) | bottom centre |
| Vignette | dazed | the screen's edge |

The shot dial curves right from its straight left edge (owner, 2026-12-06).
It is large and tucked against the bottom edge, with a fuller lower half
tapering to a smaller top. Its face, ticks, bands and hand share that shape
from `interface/swing_dial.json`.

**The effect shelf** is two rows of small squares (12 UI pixels, buff-icon style) left of
the club label spanning its height: first its standing squares, which say what holds
without seconds (OFFLINE in offline play, so its progress is never taken for online;
where my bag is once play has started), then one square per running effect source (an
item with three effects is one square), newest leftmost, a full row continuing in
the one below, its seconds under it (`45`, then `2M` past 99 s; none while equipped). Built from
`current_effects` (`core/effect_shelf_frame.h`, words from en.json), laid out once in UI
pixels for drawing and hit tests (`renderer/effect_shelf_layout.h`: square on screen, a
`+N` square when the rows would reach the top centre) and drawn by
`renderer/effect_shelf_overlay.h` with code-drawn icons (`effect_icons.h`; a shipped
effect naming an icon it cannot draw fails a test). Holding the right button while
walking on foot or sat in either seat of a cart (`wants_effect_cursor`,
`core/effect_cursor.h`; driving keys still drive) frees the mouse; the
square under it shows a tooltip. The mouse's counts never turn the look while it is
free or for two frames after it is captured again.

Esc closes the active toggle panel before it can open pause or close a panel
underneath it; this includes the book and bag setup. Changing clubs keeps the
bag setup open.

**Toggled screens free the mouse (owner, 2026-12-07).** Every screen toggled open
and left open (the menus, the book, my bag looked into) frees the cursor for as
long as it is open, so its things can be pointed at and clicked. Views held open
(the course map, the rangefinder) keep it captured: the look stays on the mouse.
A new screen picks one of the two and follows it.

The free mouse uses the chunky arrow or gloved hand from `interface/cursor.json`,
drawn last in the overlay through the TV pass at the hit-test UI pixel. The
system cursor is hidden while ours is drawn and restored for blocking course loads.
Screen settings choose four sizes (medium by default) and six fill/outline
colour pairs. Clickable menus, book controls, bag clubs and radio controls
use the hand. Effect tooltips clear the cursor sprite. Benchmarks and scripted
screenshots omit the drawn cursor.

**Screen vignettes** (the dazed red edge) are overlay quads (`renderer/vignette_overlay.h`),
drawn first in the HUD so the tape and TV take them: the event's colour at the screen
edge, clear a fixed way in, its strength falling evenly from 1 to 0 over the vignette's
seconds from the effect's start (`game/vignette_strength.h`, from `current_effects` and
the shared clock). Presentation only.

**A real lightning strike is drawn on the struck golfer, in the world.** Random lightning
is decoration in the sky (`backdrop.frag`, `render_lightning::bolt`), held back while
aiming or a shot is in the air. A strike on a golfer (the server's `lightning_strike_event`
in the room, or mine offline; `core/lightning_frame.h` `strike_at`) is never held back and
is not drawn in the sky pass: `renderer/world_bolt.h` builds a jagged camera-facing ribbon
channel with a few branches from `world_bolt_height_meters` over the golfer down to their
feet (shape from the strike's seed), and `world_bolt_renderer` adds it in the scene pass
(depth-tested, never written, so ground and trees hide it), flickering with the flash; the
sky still lights the clouds over the golfer's bearing. Its thunder is heard after the sound
has come the distance from the camera, the close clap or the far rumble as for any strike.
Presentation only.

**XP drops** are an icon and `+N XP` text with no panel, top left, left-aligned at the
club display's margin from the edge and level with its top, so the HUD is not right-heavy
(owner, 2026-12-09; `renderer/xp_drop_layout.h`), one per award (no stacking; gains below
`min_visible_xp` pool until visible). Each falls a short way and fades over
`xp_drops.lifetime_seconds`; simultaneous drops are spaced a line apart, newest on top,
and only the newest few show.

**One model at every distance.** Trees have one full model per species variant, indexed with bit-identical vertices shared and the triangle order kept.
Its leaf clumps' cards are drawn in every season and every pass (picture, depth first, bake, sun and lamp
shadow maps, mirrors) and cut by one function (`tree_leaf.glsl`): leaves, withered leaves and a spray of fine
twigs, so a bare crown's shadow is its twigs'. Twigs finer than `twig_min_pixels` are drawn that wide and
thinned in proportion by a hash fixed on the card (hashed alpha testing), never blended, so a bare crown
neither shimmers nor darkens with distance (`mmorpgolf-picture-check --trees` walks past them against twice the
lines); the bake draws each view `bake_supersample` times finer and averages it, so an image's coverage is the
twigs' real share of a texel. Branching follows space colonization
([Runions et al. 2007](https://www.algorithmicbotany.org/papers/colonization.egwnp2007.pdf)) with the pipe
model's exponent near 2 ([Eloy 2011](https://ar5iv.labs.arxiv.org/html/1105.2591)); twig colours follow
winter twig guides ([Forestry Commission](https://cdn.forestresearch.gov.uk/1985/03/fcbk020_2ed.pdf),
[Woodland Trust](https://www.woodlandtrust.org.uk/blog/2026/02/winter-tree-identification/)). Falling leaves'
numbers are estimates: leaves per square metre of crown from a leaf area index of about 6 over a 25 cm² leaf,
about 1 m/s falling.
Shadow maps always draw it; the picture draws it near the eye and, once the
image of that same model baked for the course's season (a view grid, unlit, lit
at run time by the same `tree_light.glsl`) is within `max_error_pixels` of the
pass's own picture, draws that image. There is no sparse tree and no fixed
distance threshold: the error bound, measured in `--tree-images`, decides, per
pass. Every tree's instance, tint, variant and wind-proof bounds are
built once per course revision into one static buffer (`tree_index`); a view
only selects runs of it, and the clock and wind are uniforms. Whole crowns that
would cover the picture `depth_first_coverage` times over are drawn twice, depth
first with the casters' shader (`invariant gl_Position` in both vertex shaders)
and then lit where the depth is equal, so leaves overlapping many deep are lit
once. Flagsticks are vertical cylinders that never turn toward the eye;
the picture widens a pole to the anti-aliasing floor of its pass (`flagstick_draw_radius`:
its real radius, or where thinner, one scene pixel; the zoom has its own, `zoom_poles`).
Active balls use the same radius floor helper (`pixel_floor.h`), with a
half-scene-pixel diameter floor: distant balls may disappear between samples
rather than grow into a conspicuous dot when the TV upscales the scene. Each pass supplies its own projection and height: my ball
on the CPU, remote balls in the marker shader's BALL variant, sharing the
unchanged instance upload. A grown ball lifts by its added radius to keep its
bottom in place. Shadows and collectible lost balls keep their normal size;
depth, lighting and haze still apply. `mmorpgolf-picture-check --pixel-ball`
walks a ball to 300 m across subpixel phases and checks both tape fields.
Falling leaves (`falling_leaf.h`, presentation
only) are a pure function of a near tree's instance, the leaf's slot and the clock, drawn from the near runs in
the picture, zoom and mirror passes, never in a shadow map or bake, and only where a leaf covers at least
`trees.falling_leaves.min_pixels` of the pass's picture (smaller is below what it resolves); the rendered check
replays `falling_leaf.vert` against the function.

The representation audit lives with these checks: frustum/chunk culling and
shadow-map coverage select geometry, without replacing it (`render_culling_tests`,
`shadow_map_tests`); grass selects nested tufts (`grass_field_tests` and the
rendered walking check); water filters unresolved slopes with their energy
preserved (`water_light_tests`); ground textures use mipmaps and short turf's
fibre fades at the pixel footprint with its slope variance kept in the wet shine
(`turf_fibre`, `wet_gloss`), fixed in the world. Weather
streaks select periodic world-space copies: moving the selection box does not
move an interior streak (`weather_frame_tests`). Overlay and viewmodel camera
rigs are presentation, outside the world batches. Any added representation
switch needs its own projected comparison before it ships.

**Drawing stays cheap.** Every effect runs at scene resolution or smaller;
only the TV pass runs at window resolution. Static geometry is uploaded when
`terrain_render_revision` changes, which only a course load does: a hole
starting or ending never rebuilds the area or its meshes. A saved
`lighting.json` or `picture.json` (`src/game/look_reload.h`) rebuilds only
the passes its changed sections feed (`renderer::set_look`); ground colours,
baked into the meshes, show from the next course load (the tour loads its
course again). Every pass has its
own `gpu_profile_stage` (`docs/performance.md`). Pick shader paths with
separate programs or `#define`s (`load_from_files`' defines), not a branch on
a uniform. A pass never reads GL state back (`glGet*`, `glIsEnabled`): each
blocks the app thread until the driver has drained its queue. The renderer
passes the view's `draw_target` (`renderer/draw_target.h`: framebuffer, size,
scissor) down instead; `state_readbacks` in the frame accounting counts the
rest and is zero in a warm stationary view. Lighting, sky, camcorder, shadows,
sun shafts and night lights together cost at most 1.0 ms of GPU at
1080p on the owner's machine (release, `MMORPGOLF_VSYNC=0`,
`crappy_greens`).
