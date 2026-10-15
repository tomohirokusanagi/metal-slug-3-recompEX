# Phase 4: Metal Slug 3's profile and frontend

**Status: closed (2026-10-15).** Goal: every frontend option of the Metal
Slug X port working with Metal Slug 3 and verified against MAME (menu, save states, cheats,
developer mode and debug dips, red blood, title logo, sound player, original slowdown off).
`ctest`: 59/59 (interpreter-only 55/55).

## 4A. Frontend

- **Input latency** (reported by the user): with V-sync, Direct3D 11 let up to 3 frames queue
  before showing them; the port now allows 1 (`IDXGIDevice1::SetMaximumFrameLatency`), about
  33 ms less between a press and its image. The renderer in use goes to the `--trace` file
  (`direct3d11` on the user's machine). Presses are also latched from the key and gamepad
  events, so a press released before the next frame still counts.
- **The game's own slowdown**, measured on the user's recording (`PD_COUNT_PC=5CE4`, the exit of
  the wait loop): the logic runs at 30 Hz 89 % of the time, 20 Hz 9 %, 15 Hz 1 %, up to 42 % of a
  minute slowed down. The same in MAME.
- **Save states:** a state loaded into a reset machine reproduces RAM, image and audio, in the
  attract mode and in the middle of the user's recording (`mslug3_savestate_roundtrip`,
  `mslug3_savestate_game`).

## 4B. Addresses (Metal Slug 3, GOG = arcade P1)

`a5` is `0x108000` in the game code.

| What | Address | Notes |
|---|---|---|
| VBlank wait loop | `0x5CDC`-`0x5CE2`, exit `0x5CE4` | `cmpi.b #2,-$2BE8(a5)` / `bcs` |
| VBlank counter / slowdown measure | `0x105418` / `0x105419` | the measure is the video line read after the wait |
| Debug dips | `0x10F000`-`0x10F001` | cleared at `0x283E` on boot; 14 of 16 bits have a visible effect |
| Developer mode (BIOS) | `0x10FE80` | checked at `0x1518A` |
| Developer mode, the game's copy | `0x10F002` (`$7002(a5)`) | copied at `0x36B7C`; used by the pause code `0x5E50`-`0x6060` (pause and frame advance) |
| Current mission / section | `0x10040C` / `0x10040D` | the mission controller's object at `0x10039C` (`$70`/`$71`) |
| Mission / section to start | `0x10ED7A` / `0x10ED7B` | read at `0xED116`; set by `0xED9F4` |

| Player tables (P1 / P2) | `0x10EAF0` / `0x10EAFE` | `$6AF0(a5)`, 0xE bytes each: +1 shot counter, +2 sub-type, +3 weapon, +4 grenade type, +5 bombs, +0xA ammo (word, 0xFFFF infinite) |
| Player objects | `0x1004FC` / `0x1005AC` | `$80`: their table; `$6C`: player; `$94`: cleared on pickup |
| Status objects | `0x10023C` / `0x1002EC` | `$6A` player, `$7E` character (internal: Marco 0, Tarma 1, Eri 2, Fio 3; taken by the next life, `0x433C2`), `$7F` lives (from the BIOS lives option `0x10FD88`) |
| Weapon records | `0x21C2E` | 18 x 10 bytes: weapon, class, sub-type, -, initial ammo, ammo per extra pickup, announcer voice; pickup routine `0x21D68`-`0x21E02` |
| Forms | player object `$92` / `$93` | current / requested; request routine `0x21AFA` (table `0x21B3E`: event x weapon class x form class); transformations `0x260D8` (by the requested form) |
| Food counter | table `+6` | `+0x1F0` per food (`0x22176`), fat at `0x780`; runs down a tick at a time while fat (`0x26088`) |
| Stage object records | `0x16106` (commands 8-15) | command 8 (`0x16142`): `[8, length, group, flags, x, y, type*4, parameters]`; x, y in the scroll layer's coordinates (`0x10E2EC`, `0x5534`); allocated by `0x58EC` in the list `0x10044C` |
| Object type table | `0x15444` | 463 routines; types `0x00`-`0x3C` are the vehicles |
| VBlanks per logic cycle | `0x10541B` | stored on leaving the wait loop (`0x5CFA`): the debug panel's slowdown |

### Developer menu and debug dips

The developers' menu is in the program, as in Metal Slug X: "(PAUSE) / SET DEBUG DIP / TEST
STAGE / COLOR BAR" (`0x6163`), opened from the developer pause (SELECT + D). "SET DEBUG DIP" lists
15 switches (names at `0x6658`-`0x67AF`, half-width katakana; item -> bit table at `0x6866`; the
toggle at `0x68A2` flips the bit in `0x10F000`):

| Bit | Name in the program | Meaning |
|---|---|---|
| `0x8000` | ムテキ | invincible |
| `0x0100` | VIEW INFOMATION | on-screen readout (PROCESS, FREE, ZOMBIE, VIEW, SCROLL) |
| `0x0200` | イツデモPAUSE | pause anytime |
| `0x0800` / `0x1000` | VIEW GEO SCROLL A / B | ground lines |
| `0x2000` / `0x4000` / `0x0080` | VIEW ATTACK / BODY / PUSH RECT | collision boxes |
| `0x0004` | ムセイゲン グレネード | unlimited grenades |
| `0x0008` | ムセイゲン POWガン | unlimited ammo |
| `0x0002` | VIEW PA ポイント | PA point |
| `0x0001` | Dボタン、テキ ゼンメツ | D button: every enemy dies |
| `0x0040` | "PAUSE"ヒョウジOFF | no "PAUSE" text |
| `0x0020` | BGM OFF | music off |
| `0x0400` | WARN パレット オーバー | palette overflow warning (Metal Slug X: CPU meter) |

- `0x0010` has no menu entry: it is the load meter (see below).
- The same menu holds a sound test (`0x343CB`), and the memory card menu "DATA LOAD / SAVE,
  STAGE SELECT, STAGE 1-5" (`0x8524`), the continue from a saved mission.
- **Against MAME** (`analysis\phase4\debug`): developer mode with every menu dip at once
  (`PD_DIPS=FB8F`) is identical in RAM, image and audio; developer mode alone differs only in one
  VBlank's interrupt residue (known list).

### Cheats

- The player table layout, the weapons and the soldier storage are now in the game profile
  (Metal Slug X: unchanged, its cheats give byte-identical runs before and after).
- Weapon names: 2-11 keep Metal Slug X's (same classes and announcer voices), 12-15 identified by
  their shots (Enemy Chaser, Iron Lizard, Drop Shot, Super Grenade); 16 and 17 fire without using
  ammo and stay unnamed; 1 has infinite ammo (Metal Slug X: "Big blast (unused?)").
- "In game" without a game state address: BIOS player status 1 and the player object pointing to
  its table.
- **Against MAME** (`analysis\phase4\cheats`): a game with the cheats (`PD_CHEAT`: Enemy Chaser,
  63 bombs, 7 lives, Eri, Heavy Machine Gun) equals a MAME run writing the same bytes at the same
  moments (`PD_POKE`) in RAM, image and audio. The lives counter on screen only redraws at the
  next death (the game's HUD; the same in MAME).

### Starting at any mission

There is no debug stage select (the dips and the developer mode do not touch the mission
variables). The game itself can start at any mission: the memory card continue calls `0xED9F4`
with the saved mission (`0x87FE`), while a normal start sets 0 (`0xECEA8`). Writing the mission
(0-4) to `0x10ED7A` during the soldier select (frame 2400 of the scripted start, between the
start at frame 2241 and the mission load at ~2643) starts the game there.

- `PD_POKE="frame,address,value"` writes a work RAM byte when a frame ends, in the port
  (`src/port/headless.c`) and in MAME (`tools/mame/scripted_run.lua`, `coverage.lua`);
  `tools/mame_run.py` keeps it in `<name>_poke.txt` and applies it again on `--replay`.
- **Runs against MAME** (`analysis\phase4\missions`, outside the repo): Missions 2 to 5 with the
  scripted start and the bot (`mission2`-`mission5`, 9 000 frames each). Images and audio
  identical; a few VBlanks differ only in the stack residue of the VBlank interrupt taken one
  instruction apart (the residual known from Phase 3), listed in `<run>_known_vblank.txt`
  after a byte-by-byte check.

### "Start mission" option (Extras -> Cheats)

Asked for by the user, as a cheat rather than a main option. `cheats_start_mission`
(`src/port/cheats.c`, session only; `PD_START_MISSION=n` in headless mode): at the end of each
frame, while a player is playing (BIOS player status `0x10FDB6`/`0x10FDB7` = 1) and the two
start bytes are 0 (a new game, mission not loaded yet), the chosen mission is written. Without
the player condition it also wrote during the boot and the attract mode, where the bytes are 0.

- The menu shows only the options the game profile supports (`available()` in
  `src/port/menu.c`); Metal Slug X's menus are unchanged. Metal Slug 3 now has every cheat (start
  mission, weapon, vehicle, bombs, lives, soldier, form) and the debug page, the developer menu
  included.
- Metal Slug 3's profile is active (`profile supported`): windows over the code the option
  relies on (`0xECEA8`, `0xED10C`, `0xED2D8`, `0xED704`, `0xED9F4`).
- **Verified:** with the option at Mission 4, the run against MAME's `mission4` has identical
  images and audio; RAM differs only in frames 2242-2400 (the option writes at the end of frame
  2241, the MAME run at 2400) and in the known interrupt residue
  (`mslug3_start_mission_option_vs_mame`, `..._audio_vs_mame`).

### Forms (Extras -> Cheats -> Form)

Twelve forms, found by requesting each one in Mission 1: 0 / 1 normal (pistol / other weapons,
table `0x21AE8`), 2 fat, 3 mummy, 6 snowman (thaws by itself), 7 zombie; 4/5, 8/9 and 10/11 are
the suits the stages put on at the start of a section (`0x22B6E`), left out of the cheat.

- The cheat requests the form (`$93`) and the game plays its own transformation; fat also sets
  the food counter and keeps it at `0x780` every frame, so it lasts until the soldier dies or the
  cheat changes it.
- From mummy, zombie or snowman the cheat goes back to normal first: the game's table only turns
  them back into normal (and a snowman into a zombie).
- The forms each game offers are in its profile (Metal Slug X: normal, fat, mummy, unchanged).
- **Against MAME** (`analysis\phase4\forms\run`): fat, mummy, normal, zombie, normal, snowman
  equal a MAME run writing the same bytes at the same frames, in RAM, image and audio
  (`mslug3_forms_vs_mame`).

### Vehicles (Extras -> Cheats -> Vehicle)

The stages create few vehicles directly (Mission 2's elephant comes from a chained elephant,
type `0x668`, that creates type `0x24`'s object when freed), but the first 16 types of the object
table are the vehicles themselves, each with its "IN" marker:

| Type | Vehicle | Type | Vehicle |
|---|---|---|---|
| `0x00` | Metal Slug (SV-001) | `0x20` | Ostrich Slug |
| `0x04` | Metal Slug, gold | `0x24` | Elephant Slug |
| `0x08` | Metal Slug, variant | `0x28` | Slug Copter |
| `0x0C` | Metal Slug, gold variant | `0x2C` | Slug Mariner |
| `0x10` | Camel Slug | `0x30` | Drill Slug |
| `0x14` | Slug Flyer | `0x34` | mounted gun (no marker) |
| `0x18` | Slugnoid | `0x38` | walker (unidentified) |
| `0x1C` | Slugnoid, red | `0x3C` | pod (unidentified) |

- As in Metal Slug X, the port writes a record below the game's stack and calls `0x16106` as a
  nested call while the game waits for the VBlank; the record's x and y are player 1's screen
  position plus `0x70` pixels, minus the scroll layer's position. The memory below the stack is
  put back afterwards, so only the routine's effects stay.
- **Against MAME** (`analysis\phase4\vehicles\run`): `PD_SPAWN_POKES` writes the RAM bytes each
  spawn changed; the MAME run writes them at the same frames. MAME applies them after the VBlank
  interrupt and the port before it, so the test spawns (the Metal Slug, ridden by the bot, and the
  elephant) are on frames where the game keeps waiting through that VBlank. RAM, image and audio
  identical but one VBlank's stack residue (known list, checked byte by byte).
- The MAME recording's inputs depend on when the game reads them, so each spawn's bytes come from
  a port run with the inputs of a MAME run that already has the previous spawns.

### Red blood (Settings -> Game)

The P ROM header's soft dips (US `0x2C9C`) are CONTINUE, DIFFICULTY, PLAY TIME, DEMO SOUND, PLAY
MANUAL, CREDIT/LEVEL, NEXT, LANGUAGE and BLOOD (OFF by default in the US and Europe). The BIOS
keeps them from `0x10FD8A`, so BLOOD is `0x10FD92`, read by `0x2C948`. The option forces that
byte to read 1 for cartridge code, as for Metal Slug X (the forced value now follows the
profile's mask).

- `PD_BLOOD=word,mask` makes the same forced read in MAME (`scripted_run.lua`) and in headless
  runs; `mame_run.py` keeps it in `<run>_env.txt`.
- **Against MAME** (`analysis\phase4\debug\blood`): a bot game with red blood is identical in RAM,
  image and audio; without the option 23 frames differ (the splatter, white instead of red).

### Title logo (start screen)

Sprites 21-71 of the attract title screen (the ring, "METAL SLUG" and the 3) and 72 ("TM", first
tile `0x4173B`, from frame ~680 after power-on). Generated from the user's copy the first time
(`title_logo.png` in the user's folder), never stored in the repository.

### Music, effects and voices

Metal Slug 3's sound driver has Metal Slug X's modes (`00` music, `10` effects, `11` voices; `0A`
is a command, not a mode), and the menu's `03 03 06` sequence silences it. Music is `20`-`3F`,
effects and voices `20`-`FF` (the game itself uses up to `FF`). The catalog gives 432 sounds
(`src/games/mslug3/sounds.c`, generated by `tools/sound_catalog.py ... mslug3`: numbers,
durations and names only). Names, only when confirmed:

- **Music**, by the moment it plays in the recorded runs: `20` mission complete (fanfare), `21`
  how to play, `22` game over, `23` soldier select, `24` boss battle, `25` Mission 1, `28` Mission
  2, `35` Mission 3, `2B` Mission 4, `2D` Mission 5.
- **Effects and voices** whose catalog audio is the same sample as a named Metal Slug X sound
  (same mode, correlation of 0.99 or more): explosions, pistol, Slug vulcan, armour hit, the
  weapon voices, "Thank you!", "Okay!"...; the weapon voices also from the weapon records
  (`0x21C2E`: Iron Lizard `5A`); "Mission N... start!" and "Mission complete!" by the moment.
- **Weapons 16 and 17** announce `5C` and `5D`, Metal Slug X's "Mobile Satellite!" and
  "Thunder Cloud!" (the same samples): their names in the weapon cheat.
- **Rumble:** the table moved to the game profile; Metal Slug 3 has the effects that share Metal
  Slug X's samples, with its values.
- `mslug3_sound_menu`: in the middle of the user's game the menu silences it, plays music and a
  voice, and the game is identical after closing it.

### Developer menu (Extras -> Debug, F4)

As in Metal Slug X: with the developer mode on, SELECT held and D newly pressed pauses
(`0x5E50`: SELECT from `0x380000` at `0x10009E`, the joystick's changes at `0x1000A3`/`0x1000A9`,
`0x3C26`); paused, the same again opens the menu (`0x609C`): close (stay paused), SET DEBUG DIP,
stage select, test stage, sound test, reset. The earlier attempt used recorded MAME inputs,
which the port replays raw, so the cheat's presses had no effect.

- The cheat's run equals a script with those presses; that script against MAME
  (`analysis\phase4\debug\devmenu`) differs only in one VBlank interrupt taken one instruction
  apart, after the menu's reset: 2 stack bytes and 13 pixels of one line.
  `compare_fingerprints.py` now accepts known image frames (`F<n>`), which must differ exactly,
  like the known VBlanks.

### Load meter (debug dip `0x0010`)

The VBlank handler turns the video shadow on (`0x3A0011`, `0x5AAA`) while it works and off when
done (`0x3A0001`, `0x5B20`): in busy frames the top lines come out darker. It is the Debug page's
"CPU load meter" for Metal Slug 3. **Against MAME** (`analysis\phase4\debug\loadmeter`): identical in
RAM, image and audio; without the bit 848 frames differ.

### After the user's test

- **Weapon cheat:** the weapon given directly kept the pistol's sprite. Now the weapon's item
  (object type `0x374`, kind from the record's first parameter; kinds `0x6B122`, routines
  `0x6BCF2`... through the game's `0x21CE2`) appears in front of player 1 and the game gives it when
  picked up. The pistol and weapon 1 have no item: given directly, requesting the normal form.
  `mslug3_cheats_vs_mame` regenerated (the item picked up by the bot, the pistol given back).
- **Volume:** the percentage is now a perceptual (cubic) gain: 10 % is -60 dB.
- **Title logo:** with the 68000 turbo the title's sprites did not match; the capture runs at the
  original speed.
