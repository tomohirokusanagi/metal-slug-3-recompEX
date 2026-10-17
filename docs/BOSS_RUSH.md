# Boss health bar and Boss Rush

Asked for by the user as quality-of-life features (`docs/QOL_FEATURES.md`, "Planned"). Worked in
stages, each one closed with a report:

| Stage | Content | Status |
|---|---|---|
| 0 | How to reach every boss without playing the whole game | **Closed** (2026-10-16) |
| 1 | Identify the bosses (object type, life, death) | **Closed** (2026-10-16) |
| 2 | Boss health bar (optional overlay, reads RAM only) | **Closed** (2026-10-16) |
| 3 | Boss Rush (every boss in one game, summary, records) | **Closed** (2026-10-16) |

## Stage 0: the developer stage select

The developer menu (developer mode, SELECT + D twice; `docs/PHASE4_PROFILE.md`) has a stage select
(ステージ セレクト, third option). It does not only pick a mission: it lists, per mission, the
sections the developers used for testing, boss sections included. **No recording is needed to
reach the bosses.**

### The table

In the program (byte-swapped P1, CPU addresses), from `0xEC240`: five groups, one per mission,
each a list of records ended by a zero word (two zero words between groups):

`[length: word, bytes after it] [2 bytes] [routine: long] [data: long] [0x0000] [area: word]
[start X: word] [...] [name: text with \ch / \ck (hiragana / katakana) switches, 0-terminated]`

- Records of the same section that differ only in the start X are the "from the middle" variants
  (Mission 3: `3-1 チテイ` at 0, `トチュウカラ` at `0x0840`, `トチュウカラ2` at `0x12C0`): the
  word after the area is the starting scroll position.
- The menu shows one row per mission (1-5) plus MISSION ALL OVER and the demos; left / right picks
  the row's record, A starts it.

### The bosses (verified in the port: select, walk right invincible, screenshots)

| Mission | Row record | Name in the table | What loads |
|---|---|---|---|
| 1 | 5 | `1-1 アジア マル カラ モドル` (back from the Asia Maru), area `0x0E04` | the ship, the giant hermit crab boss |
| 2 | 8 | `デバッグ 2ボス` (debug: boss 2), area `0x0E10`, X `0x1310` | the boss arena |
| 3 | 4 | `1-4 ボス メン` (boss section), area `0x0E28` | the giant robot boss |
| 4 | 3 / 17 | `1-3 ボス メン (オチテクル / ノボッテクル)` (falls / climbs), area `0x0E40` | the stone head boss (the two routes) |
| 5 | 10 | `1-9 フェイク ラスボス` (fake last boss), area `0x0EA0` | the fake final boss |
| 5 | 15 | `1-D ルーツマーズ セン` (Rootmars battle), area `0x0EB0` | the final boss |

Script: `analysis\boss_rush\stage0` (outside the repo): `PD_DEVMODE=1 PD_DIPS=8000
PD_CHEAT=3300,devmenu,0,0` and an input script (down per mission row, right per record, A).

## Stage 1: the bosses

### Starting at a section without the menu

The stage start (`0xED10C`) reads the mission at `0x10ED7A` (the start mission of Phase 4) and the
record within the mission's group at `0x10ED7B` (`0xECE1A` picks the group from the table at
`0xECE2C`, `0xECE78` walks to the record; an index past the group's end falls back to 0). Writing
both bytes during the soldier select starts the game at that section: no developer mode. The
record is 0-based (the menu's record n is n - 1):

| Boss | Mission byte | Record | Section |
|---|---|---|---|
| Mission 1: giant hermit crab | 0 | 4 | back from the Asia Maru |
| Mission 2: first and second boss | 1 | 7 | debug: boss 2 |
| Mission 3: giant robot | 2 | 3 | boss section |
| Mission 4: stone head | 3 | 2 | boss section (falls); record 16 is the climbing route, from the desert |
| Mission 5: fake final boss | 4 | 9 | fake last boss |
| Mission 5: final boss | 4 | 14 | Rootmars battle |

**Against MAME** (`analysis\boss_rush\stage1`, `verify_bosses.py`): a scripted start with a bot,
invincible (`PD_DIPS=8000`), the two bytes written at frame 2400 (`PD_POKE`): Missions 1-4 and the
fake final boss identical in RAM, image and audio, apart from VBlanks where the interrupt is taken
one instruction apart (checked byte by byte: only the stack, `0x10F200`-`0x10F2FF`; known lists).
Tests `mslug3_boss_m*_vs_mame` and `_audio_vs_mame`. (`PD_POKE` values are hex: record 14 is `E`.)

**The final boss's section diverges from MAME** (`boss_m5b`): RAM differs from VBlank 2804 on,
18 of 8996 images. It is the first real divergence in normal play; studied below ("The final
boss's section against MAME"), not a Boss Rush matter.

### Life, damage and death (all objects)

- Objects are 0xC0 bytes in the list headed at `0x10044C`: `+0` the current routine, `+4` / `+8`
  the links, `+0xC` the parent (the list head for a top-level object), **`+0x4E` the life**
  (word), **`+0x5B` bit 7 dead**.
- The damage routine (`0x1A8B8`) subtracts the shot's damage from `+0x4E`; at 0 or below it sets
  the dead bit and the life to 0. Parts copy their parent's life and dead bit every frame
  (`0x5B576`). A pistol shot takes 10 and gives 100 points.
- Objects with a huge life (`0x7FFF`, `0xFFF6`) are indestructible scenery or parts.

| Boss | Life | Object (in the stage 1 runs) | Code |
|---|---|---|---|
| Mission 1: giant hermit crab | 5000 | top level, `+0x50` = `0x000A64A4` | `0xA4F88`-`0xA55DE` |
| Mission 2: first boss | 3000 | part of a controller object (`0xA7BBE`) | `0xA7C54`-`0xA8326` |
| Mission 2: second boss | 4000 | top level, `+0x50` = `0x000E2E6A` | `0xE1E72`-`0xE2030` |
| Mission 3: giant robot | 6500 | top level, `+0x50` = `0x00048AB0` | `0x451DC`-`0x45xxx` |
| Mission 4: stone head | 5000 | top level, `+0x50` = `0x000759FE` | `0x73A6C`-`0x73F56` |
| Mission 5: fake final boss | 2500 | top level, `+0x50` = `0x000B79AC` | `0xB69AA`-`0xB69E0` |
| Mission 5: final boss | 8000 per part | parts that die and come back (`0x9F4C8`-`0x9F5C8`; a dead part sets its parent's dead bit, `0x9F5F0`) | `0x9EDEC` (parent) |

- **Death** (giant hermit crab, life set to 10 with `PD_POKE`): the dead bit at the killing shot,
  the defeat animation, "MISSION 1 COMPLETE", the object freed ~950 frames later, the mission
  byte from 0 to 1 (`0x10040C`) and Mission 2.
- **Mission 2** has two bosses in a row: the first one's defeat brings the second (also in the
  user's recording: 3000 at frame 49 732, 4000 at 53 764, the mission complete at 58 916).
- **The end of the game:** with the "D kills every enemy" dip the final boss falls, the mission
  byte goes from 4 to 5 (the last mission's step), then the ending's sections (group 6, "MISSION
  ALL OVER"), the credits and "THE END". Records now time Mission 5 too (`records.c`; test
  `mslug3_records_final_mission`).
- **A boss section ends** when the game loads another one: the mission byte changes (Missions 1-4,
  the final boss) or the section record is set again (the fake final boss goes on to the next
  sections). That is Boss Rush's "boss defeated".

## Stage 2: the health bar

`src/port/bossbar.c`, Settings > Game > "Boss health bar" (on by default, `boss_bar`). It only reads
RAM: the game is the same with it on or off.

- After every emulated frame it walks the object list (game profile: `object_list`,
  `object_life`, `object_dead`) and follows the bosses only (since stage 4: other big enemies,
  tanks and the like, had a bar too): an object whose routine is in a known boss's code
  (`bosses` in the profile) with a life from 1000 to 0x6FFF (more is indestructible scenery). A part whose life equals its parent's is skipped (the parent is the
  enemy).
- The bar appears at the first hit (the life going down after the enemy has been followed for 30
  frames: a part freed with its parent is not a fight), follows the one hit last, stays while it
  lives and fades out 1.5 s after its death.
- The boss's name is over the bar (`name` in the profile; the full life too, when known: right
  after loading a game the bar still knows it). The bar is a sprite a friend of the user's made,
  drawn in code from its measures (no image in the repo): a yellow and black hazard-stripe frame
  with a glossy red fill, the life lost darkened and a light trail of the damage just taken. First
  across the bottom of the image; then (asked by the user: it covered the bosses' openings) upright
  and thinner at the right edge, 10 game pixels in, under player 2's score, emptying from the
  top. The name is written down its left side with the letters upright, one under another (as
  East Asian vertical text; smaller when it is longer than the bar). The bar appears in 30
  frames: it slides in from the edge, fades in and fills up.
- Tests: `mslug3_bossbar_m1` (`PD_BOSSBAR=1` prints the bar's changes): the Mission 1 boss from its
  first hit to its death, never its part. Window check: `PD_SAVE_STATE=frame,file` (headless) and
  `PD_LOAD_STATE=file` with `PD_WINDOW_TEST=120,file.png,bossbar`.

## The final boss's section against MAME (study, time-boxed)

Tools in `analysis\boss_rush\stage1`: `irq_pc_debug.lua` + `mame_debug_replay.py` (MAME's
interrupted PC at every VBlank), `tools/mame/cycles.lua` traces against the port's
`PD_TRACE_INSTR`, `irq2_intervals.py` and `irq2_classes.py`.

- **Not the CPU.** Over 14 496 instructions of the traced frames every instruction lasts the same
  in MAME and in the port (`compare_cycles.py`).
- **The raster interrupt.** This section is the only place in normal play that uses the LSPC
  timer interrupt (IRQ2, control `0xD0`: enabled, reloaded at VBlank, repeating every
  `(counter + 1) * 2` = 3 074 cycles; the handler at `0x26D8` rewrites the VRAM for a raster
  effect): about 130 per frame.
- **What differs.** For each IRQ2 MAME's trace bounds when MAME saw the interrupt (after the last
  stop point L of the instruction before, not after the one of the instruction that took it,
  `cycles68k.h`). Over 110 frames (7 150 IRQ2): 7 117 agree with the port's raise time; in 33
  (0.5 %) MAME saw it about 2 cycles earlier or later than the port. Neither the instruction (the
  same opcodes appear on both sides: `bcs.b` 6 taken / 229 not taken with the time 2 cycles past
  L), nor a constant offset (shifting the port's reload by -4..+2 cycles makes it worse), nor
  the sound commands' fine interleaving (none within 50 us) explains it.
- **Why it matters here.** Each such case takes one IRQ2 an instruction earlier or later; the
  entry's E-clock wait then moves the following code by a few cycles. Usually harmless (stack
  residue: the known VBlanks of every run), but here the game's work is time-sliced: a
  continuation address (`0x10E926`, the task resumed after the frame's budget) ends up one step
  apart at VBlank 2804 (MAME frame 3163) and the game state differs from then on.
- **Conclusion.** The same residual as Phase 3's VBlank boundary (`docs/PHASE3_RECOMP.md`: MAME
  accepts some interrupts as if they had come 2-4 cycles earlier or later; "the cause is inside
  MAME's scheduler"). Matching it would mean modelling MAME's scheduler itself: every timer that
  ends an execution slice (the sprite line timer, the screen's, the sound stream updates), the
  attosecond arithmetic and the CPU/screen phase left by the first-boot watchdog reset. Left open
  as its own task (CLAUDE.md).

## Stage 3: Boss Rush

`src/port/bossrush.c`, Game modes > Boss Rush (Metal Slug 3; the card is hidden without the
profile's `rush` list). Arcade mode's rules (no saving, cheats, debug options or fast-forward)
with one credit: the game over ends the run.

- **Unlocked** by completing the game (the last mission's step, 4 -> 5 when the final boss falls,
  `progress_take_completed`) in Arcade mode or Mission mode (any start mission: its missions are
  unlocked by completing the earlier ones); "Play" does not count. Saved as `boss_rush=1` in
  `progress.ini`; test `mslug3_progress_game_completed`.
- **Slowdown:** unlike Arcade mode, Boss Rush keeps the "Slowdown" option (Settings > Game, also
  from its pause); a run with the slowdown off is not recorded.

- **No save states:** the game itself goes from one boss to the next. The new game starts at the
  first boss's section like Mission mode (`cheats_start_section_once` with the start mission).
  A RAM write hook on the start bytes (`ng_hook_word`, `src/neogeo/bus.c`) sees the game ask
  for another section when a boss section ends (any value written over the running section's
  0xFF): the next boss's mission and section are written at once in its place, and the stage
  start routine, which reads them in the same frame, loads that boss. Score, lives, bombs and
  weapon carry over as between two missions.
- **The run:** Mission 1's crab (record 4), Mission 2's two bosses (7), Mission 3's robot (3),
  Mission 4's stone head (2), the fake final boss (Mission 5, 9) and the final boss (14): 7
  bosses. After the last one nothing is changed: the game's ending follows and the summary opens
  (bosses defeated, time, score, best time).
- A first attempt redirected the stage start's reads with a forced read limited to its code;
  the recompiled function covering it (`0xED10C`-`0xED8DC`) reports its entry or its resume point
  as the PC, and it also holds another reader of the section byte (`0xED5D4`): the write hook
  does not depend on the PC.
- **Records:** `rush=<best clear time>,<most bosses defeated>` in `records.ini`; the card shows
  the best time (or the most bosses), Extras > Records both. Mission unlocks and mission records
  are not taken from a Boss Rush.
- **Tests:** `mslug3_bossrush_full` (`PD_BOSSRUSH=1` prints the steps): with the "D kills every
  enemy" dip and a bot that walks right, the seven bosses in a row and the run cleared at frame
  15 917. Window checks: `rushrun` (from the Game modes page), `rushresults` (the summary).
- Not against MAME: the jumps between bosses are the port's own change to the game (like the
  cheats); each fight is the game's (stage 1).

## Stage 4: the bosses' names, the Final Mission's other bosses

Asked for by the user: the bar only for bosses, with the boss's name. The names are the series'
(Metal Slug wiki). Mission 2's first boss are the Monoeyes (the tall one-eyed aliens), the second
the Monoeye UFO (the dome).

The Final Mission's other bosses, found with `analysis\boss_rush\stage4\survey.sh` (a section
started like Boss Rush, invincible, a bot, RAM every few frames, the objects with a life of 1000 or
more):

| Boss | Section (mission byte 4) | Life | Code |
|---|---|---|---|
| Hairbuster Riberts (the bomber) | 0 (to the sky) and 1 (sea of clouds); a bot facing left | 6500 | `0x4D13C`-`0x4D636` (its parts `0x4E0DE`- are left out) |
| Hi-Do (Morden's helicopter) | 2 (Morden's space base), at its start | 5000 | `0x7FBCE`-`0x8029E` |
| Rugname (the mothership) | 4 (space), its two parts | 1790, 2200 | `0xAB6B2`-`0xAB714` |
| Clone Incubator | B (the clone room) | 2450 when first seen | `0x60BC4`-`0x60FBA` |

Not found: the Twin Ohumein-Conga (Mission 1, the submarine route): the bots die before it.
