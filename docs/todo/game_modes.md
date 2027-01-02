# Game modes, relief and mulligans

Asked for by the owner on 2027-01-02: scramble and best ball in teams of any size,
solo scramble, other popular golf games, mulligans, and relief without a menu.
Read [gameplay rules](../gameplay_rules.md) and
[networking rules](../networking_rules.md) first, and
[rendering rules](../rendering_rules.md) for the markings, prompts and scorecard.
Each step in section 9 is a finished, playable checkpoint.

## 1. Decided (owner)

- **Relief**: where I stand decides the rule. No list and no picker.
- **Lost ball**: drop near where it was lost for +2, or hit again from the last
  spot for +1.
- **Forgetting a ball** never stops me. One left in the last cup is free. It will
  cost a ball once balls are limited; today they are not.
- **Mulligans**: always there in ordinary stroke play, and they mark the card. In
  any other game the limit is agreed at the first tee, none by default.
- **Groups**: up to 6 a tee time, split into sides any way (6, 3v3, 1v5, 2v2v2).
- **Games**: stroke play, scramble, solo scramble (2, 3 or 4 balls), best ball,
  match play, skins, Stableford, alternate shot and greensomes, closest to the pin
  and long drive.
- **Setup**: agreed at the first tee. Those who accept play the game; the others
  play stroke play in the same group.
- **Scramble pick**: F at a ball asks the team; a majority decides. Cameras turn
  softly to the asker, and any look input takes the view back.
- **Handicap strokes**: an option at setup, off by default.
- **Declaring a ball lost** is up to the golfer, at any time, for the +2 drop. An
  owner departure: the real rule (Model Local Rule E-5) is only for a ball not found.
- **XP**: every shot pays shot XP, a mulligan's replay too. Farming it is allowed;
  a later XP rework makes good shots, finished rounds and quests worth more.
- **Scramble and alternate shot** stay out of the personal scoring statistics, the
  ordinary best round and the handicap. They have their own best rounds and
  achievements (section 2).
- **Offline is always solo**: stroke play, Stableford, solo scramble and the contests.

## 2. Statistics and achievements

- [ ] Rounds completed and best round, each kept apart for solo scramble (by ball
  count), team scramble (by side size), and alternate shot with greensomes apart.
  Alternate shot needs a partner, so it has no solo record. Best rounds compare the
  same number of holes, as today, and never include a round with mulligans.
- [ ] Every golfer on the side who played in the round gets its team records.
- [ ] The book's best rounds page lists them under their game, and the round history
  names the game.
- [ ] Achievements, in `achievements.json` with a game to count for:
  - **Breaking par** (owner), one each: normal play, solo scramble, team scramble,
    best ball, alternate shot (greensomes counts).
  - **Breaking 80 solo** over 18 holes (owner), one each: normal play and solo
    scramble (any ball count). The other games have no solo score of their own.
  - Normal play has both today (`under_par`, `break_80`): keep their ids, so those
    earned stay earned, and count only normal play for them.
  - Proposed: first solo scramble, first team scramble, first alternate shot round,
    10 rounds of each, and a scramble with a full side of 6.
  - A round with mulligans earns none of the scoring ones.

## 3. Relief

G (D-pad down) is the one relief button; F keeps playing the ball.

| My ball | What I see | G |
|---|---|---|
| Lost or in a penalty area | Legal areas marked on the ground at once | In an area: drop where I stand, at the cost the prompt shows |
| Playable | Nothing | First press marks the areas, second press drops, so a stray press costs nothing |
| Any, and I stand at the last spot | The spot is marked | `HIT AGAIN (+1)` |

- [ ] The rule is the cheapest that allows the spot I stand on, from one pure
  function in `src/game/relief.h`, used by the client's prompt and the server.
  The request sends the spot and the expected cost, and the server refuses a
  different cost rather than charging a surprise.
- [ ] Areas are drawn as they really are: the lateral area without its part nearer
  the hole, back-on-line as a line from the reference point, and the lost ball
  area. Each shows its cost. The last spot has a marker seen from afar.
- [ ] Add the lost ball area (+2): between the line from the hole through the ball
  and the line through the nearest fairway point no nearer the hole, each widened
  by two club-lengths, in the general area, never nearer the hole. Without a
  fairway, use the hole's tee. Never for a ball in a penalty area.
- [ ] G outside every area marks them and says where to go; it is never silent. In
  a cart or mid-air the prompt says why not.
- [ ] Walking well away or Esc clears markings I asked for. Those of a lost ball stay.
- [ ] Keep `settled_relief` (the knee-height drop, two tries, then placed). Dropping
  moves only the ball.
- [ ] Delete the picker: `relief_selection`'s choice, `relief_steps`, the wheel and
  arrow handling, BALL RELIEF in the Escape menu, `pad_layout::relief`, and the
  text they used. Update the controls screen and the controller table.

**Faults found by reading the code** (not yet reproduced; each gets a failing test
first):

- [ ] A ball played from water that stays in the water forgets where it first
  crossed in: `relief_after_shot` starts a fresh context. Lateral and back-on-line
  are then offered but can never be legal, and a lost one can only be replayed from
  the water. Carry the last crossing over until the ball leaves the area.
- [ ] The lateral marking is a full circle although part of it is illegal, and
  back-on-line draws no line, so legal spots must be guessed.
- [ ] A lost ball's message points to the Escape menu although G works.
- [ ] `open_relief` refuses without a word in several states.

Ask the owner for any other relief bug they have seen before closing this step.

## 4. Forgetting a ball

- [ ] F at the next tee with my ball in a cup tees off there; the old ball is gone.
  Today `tee_up` refuses this offline (`src/game/course_session.cpp`), on the
  server (`error_ball_in_cup`) and in `src/game/interactables.cpp`. Remove all three,
  and the text if nothing else uses it.
- [ ] A ball still in play keeps today's rule: F at another tee gives that hole up,
  and the prompt says so. In a game, that is no score on the hole (section 6).
- [ ] No step ever requires finding or lifting a ball, scramble included.

## 5. Mulligans

- [ ] Hold G, anywhere, after a stroke has come to rest: `MULLIGAN (FREE, 2 LEFT)`.
  The ball goes back to the last spot with its old lie, and the stroke is taken off.
  The golfer is not moved. A hold, so it is never mistaken for the +1 tap.
- [ ] Only the latest stroke, once, before the next stroke, and not once holed. The
  relief context keeps the strokes before the shot, so the count is restored exactly.
- [ ] The card shows the number taken, to everyone in the group. A round with one
  posts no handicap and no best round, and the prompt says so before the first.
- [ ] Limits are data: none, 1 per nine, 3 per round, unlimited. Each golfer has
  their own. Out of mulligans, the hold is not offered.
- [ ] In scramble it replays my own ball, before the pick. In alternate shot the same
  golfer plays again.
- [ ] Marks left on the course by the cancelled shot stay. Its statistics are undone
  through `ball_tally`.

## 6. Games

A game is two choices: how a side makes its score on a hole, and how holes are
counted. `src/game/game_format.h` (new, pure, shared with the server) owns both,
with data in `assets/play/games.json`: id, text keys, sizes, allowances.

| Side's score on a hole | |
|---|---|
| Own ball | One golfer, one ball |
| Best ball | Everyone plays their own; the best 1 (or 2, chosen at setup) count |
| Scramble | Everyone hits, all play on from the picked ball |
| Alternate shot | One ball; partners alternate strokes, and alternate who tees off |
| Greensomes | All drive, pick one, then alternate, starting with a golfer whose drive was not picked |

| Counting | |
|---|---|
| Stroke play | Total strokes |
| Match play | Exactly two sides; holes won, ends when it is decided |
| Skins | Lowest side alone wins the skin; a tie carries it over |
| Stableford | Points against par (Rule 21.1): 0, 1 bogey, 2 par, 3 birdie, and so on |

Every pairing works, such as a scramble match or best ball Stableford. The board
offers named presets and lets the two choices be changed.

- **No score on a hole**: match play loses it, Stableford gets 0, skins are out of
  it, best ball uses the others. A stroke play side is incomplete until it plays the
  hole, as today.
- **Alternate shot**: penalty strokes do not change whose turn it is (Rule 22.3).
  Sides of more than two rotate (owner departure: teams of any size).
- **Concessions in match play** (Rule 3.2b): F at an opponent's resting ball concedes
  their next stroke. It cannot be refused or taken back.
- **Order of play** stays free. Match play shows who is away and never blocks.
- **Hole order**: a game's holes are played in order, because match play, skins and
  a team's shared ball need one hole at a time. Stroke play keeps free order.
- **Leaving or disconnecting** never stalls a side. Absent golfers are skipped in
  turns and votes, and can return. A side with nobody left concedes the match, and is
  incomplete in the other games.
- **Handicap posting**: own-ball games without mulligans or concessions post as
  today. Team scores never post.

### Scramble

1. Everyone on the side hits. F at my ball cannot address it again before the pick.
2. F at any of the side's balls asks: `PICK THIS BALL FOR THE SCRAMBLE?` Teammates'
   views ease towards the asker, and F accepts. The turn happens only on foot with
   nothing else going on; others get the prompt alone.
3. More than half of the golfers present, the asker included, picks it. After
   `vote_seconds` (10 proposed), those who did not answer no longer count. Asking for
   another ball is the way to say no; with two asked for, the most votes win, then
   the ball nearest the hole.
4. The spot is marked for the side. Hold F lifts my own ball if I am at it, but this
   is never needed: G within one club-length of the spot, no nearer the hole, drops a
   ball for free wherever my old one is. The lie stays the same kind (a bunker ball
   stays in the bunker), and on the green it is placed on the spot.
5. The side's stroke count goes up by one, plus the picked ball's penalties. The
   first ball holed ends the hole for the side.

Someone who has not hit within `skip_seconds` (60 proposed) no longer holds up the
pick.

**Solo scramble**: 2, 3 or 4 balls a stroke. After each shot, F at the spot plays
the next ball; the earlier ones rest as spares (`src/game/my_balls.h`, its cap
raised for this round). F at one of them picks it, with no vote. The card and the
records name the ball count, so scores are only compared with the same count.

## 7. Agreeing at the first tee

- [ ] A board by hole 1's tee, offline too: F opens one page with the game, sides,
  net or gross, and mulligans. It opens on the last game I played.
- [ ] Proposing shows it to the group: `<name> PROPOSES SCRAMBLE, 3 V 3: F AT THE
  BOARD`. At the board each golfer accepts and picks a side. Changing the game clears
  the acceptances; changing sides does not.
- [ ] It locks at the first stroke by anyone who accepted. Golfers who did not
  accept, and late arrivals, play stroke play. Nobody waits for an answer.
- [ ] A game that does not fit those who accepted (match play with one side) says
  what is missing and cannot lock; its golfers then start in stroke play.
- [ ] `server.group_capacity` becomes 6. Update the tuning, its golden-shot fixture,
  `tests/tee_rules_tests.cpp`, the scorecard layout for six, both rule documents, and
  the comment that says five. Check six lanes fit on a tee box at
  `group_tee_spacing_meters` (0.7 m).
- [ ] The scorecard shows sides and the game's own score (`2 UP`, points, skins). The
  HUD shows one line of standing. The book gets a page of each game's rules.

**Net** uses the WHS recommended allowances on each golfer's Course Handicap, given
by stroke index (`src/game/handicap.h` has both). Confirmed: best ball 85% in stroke
play and 90% in match play, alternate shot 50% of the side's total, scramble of two
35/15, of three 30/20/10. Look up in Appendix C when building: scramble of four,
greensomes, best 2 and the individual games. Scrambles of five and six have no known
figure and need a named owner departure. A golfer without an index plays off 54, as
`handicap_index_max_tenths` already has it.

## 8. Closest to the pin and long drive

- [ ] **In a round**: an extra at setup. Closest to the pin is on the par 3s, from
  the tee shot, on the green; long drive is on the longest par 5 (or par 4), on the
  fairway. A marker by the best ball shows the name and distance.
- [ ] **In the hub**: a board at the range starts a challenge of 5 balls at a target,
  or for distance, for anyone who joins. Live results show on the board.
- [ ] Results come from the settled flight on the server. Mulligans never count. No
  prizes until money exists.

## 9. Build order

Saves, protocol, server and content change together, with a `protocol_version` bump
and regenerated bindings. New fields default, and table columns go last, so progress
is kept.

1. [ ] **Relief and forgotten balls** (sections 3 and 4).
2. [ ] **Mulligans** (section 5) in stroke play.
3. [ ] **The game core**: groups of 6, the board, sides, and the own-ball and best
   ball games with all four ways of counting. Server rows: the group's game, its
   sides and its seats. The reservation keeps the game through a disconnect, as it
   keeps the strokes.
4. [ ] **Scramble**: solo first (offline and online), then sides with the vote. The
   side's row is the one truth for spot, stroke and vote; each golfer's ball row
   follows it. Its statistics and achievements come with it.
5. [ ] **Alternate shot and greensomes**: one ball row, handed to whoever is next,
   with its statistics and achievements.
6. [ ] **Net scoring** in every game.
7. [ ] **Closest to the pin and long drive**, in rounds, then in the hub.

History and best rounds store the game they were played in, and compare only within
it (section 2). Tournaments (`tournaments.md`) pick their formats from these games.

## 10. Tests

- Pure rule tests for every scoring and counting pair, with sides of 1 to 6, uneven
  sides, missing scores, carried skins and matches that end early.
- Relief: every marked point is accepted by the server at the shown cost, and points
  just outside are refused. Markings are projected through the camera, and a wrong
  sign must fail.
- Mulligans restore the position, lie, strokes and tally exactly, at the
  limit, after a lost ball and after a penalty.
- A scramble or alternate shot round changes its own records only, never the personal
  scoring statistics, ordinary best round or handicap, offline and online alike.
- Online (`tooling/net/online_check`, which already has six clients): a 3v3 scramble
  hole with a golfer who disconnects during a vote, two balls asked for at once, a
  ball never found, and two golfers playing stroke play in the same group as a game.
- Every new prompt has its `pad.` text, and every action works by mouse, touchpad
  and controller.

When built, move the rules to `gameplay_rules.md` and `networking_rules.md`, update
the code map, and delete this file.

## Sources

- Rules of Golf: [Rule 21](https://www.randa.org/rog/the-rules-of-golf/rule-21),
  [Rule 22](https://www.randa.org/rog/the-rules-of-golf/rule-22),
  [Rule 23](https://www.randa.org/rog/the-rules-of-golf/rule-23).
- Lost ball for two strokes: Model Local Rule E-5,
  [Committee Procedures 8E](https://www.danskgolfunion.dk/manualer/ogg/2023/en/topic/8e).
- Handicap allowances:
  [Rules of Handicapping, Appendix C](https://www.randa.org/roh/appendices/appendix-c).
