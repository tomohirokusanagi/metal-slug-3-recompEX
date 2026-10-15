# Phase 3: analysis and recompilation of Metal Slug 3

**Status: ready to close, awaiting the user's approval.** The recompiled program is built from three MAME recordings (attract,
scripted game, and `partida1`, a 16.8-minute game the user recorded by hand: Missions 1 and 2 and
the start of 3). Two differences from MAME found by that recording are open (below).

## Result so far

- `mslug3.exe` runs the user's P1 and BIOS translated to C, with the interpreter (Musashi) as the
  fallback for code not seen in MAME.
- Identical to MAME in RAM, palette, image and audio on both runs (`mslug3_attract_vs_mame`,
  `mslug3_start_vs_mame` and their audio tests), now with the recompiled program.
- Scripted game (9 001 frames): 5 593 674 recompiled dispatches against 3 011 interpreted steps;
  8.4 s against 20.3 s with the interpreter only, both with 0 differences from MAME.
- **Lockstep** (recompiled against Musashi, instruction by instruction): `lockstep_mslug3_reset`
  (20 M cycles from reset) and `lockstep_mslug3_game` (120 M cycles from a MAME dump at frame
  5 000 of the scripted game, in Mission 1: 10.3 M instructions).
- Metal Slug X: its 20 tests pass, including its two lockstep tests.
- `ctest`: **30/30** (10 Metal Slug 3, 20 Metal Slug X).

## Where Metal Slug 3's code runs

Measured with MAME's debugger trace (`tools/coverage.py`) on the three recordings, 1 438 M
instructions. Full report: `docs/PHASE3_COVERAGE.md`.

| Region | Distinct instruction addresses executed |
|---|---:|
| P1 fixed area `0x000000`-`0x0BFFFF` | 50 929 |
| NEO-SMA chip ROM `0x0C0000`-`0x0FFFFF` | 10 703 |
| BIOS | 1 475-1 687 |
| P2 window `0x200000`-`0x2FFFFF`, any bank | **0** |
| RAM | 634 |

- **The P2 banks hold data only.** The game switches SMA banks (indirect jumps were seen under
  43 different banks), but never executes from the window. The recompiled program is therefore
  P1 (fixed area and chip ROM) plus the BIOS, as in Metal Slug X, and the dispatcher's tables did
  not change.
- **Code in RAM:** 634 addresses; it runs in the interpreter. Two of those routines,
  `0x10018C` and `0x1001A6`, checksum P1 and P2 at boot: `coverage.lua` keeps the last reader of
  each word so `coverage.py` can leave these bulk readers out of the data reads.
- **Static analysis** (`tools/analyze68k.py`): 139 303 instructions and 6 219 functions in P1;
  every address MAME executed is reached (0 missing) and no instruction falls on a word MAME read
  as data. 141 indirect jumps have no target observed yet; they go through the dispatcher, which
  falls back to the interpreter for any address not recompiled.
- With `partida1` in the coverage, its replay runs 45 775 552 recompiled dispatches and 21 033
  interpreted steps (3 364 734 before).

## The user's recording against MAME (`mslug3_play_partida1_vs_mame`)

59 799 frames: **every image identical**, and **the audio identical** sample for sample
(56 130 550 samples, `mslug3_play_partida1_audio_vs_mame`) after the SSG fix below. 74 of 59 438
VBlanks differ in RAM, all in the same way; this also happens with the interpreter only: it is
not a recompilation error.

- **VBlank interrupt boundary (residual, accepted).** In 53 VBlanks MAME takes the VBlank
  interrupt one instruction earlier or later than the port (the game is usually in its wait loop
  `cmpi.b #2,-$2be8(a5)` / `bcs`). What differs, checked byte by byte in all 74 VBlanks:
  - stack residue below `0x10F300` (the old return address and nested call frames) and a saved
    PC at `0x10E926`;
  - three timing-derived words, each for one or two VBlanks: `0x105419` (the video line the game
    reads right after the wait loop, `move.w $3C0006` -> `-$2be7(a5)`, a slowdown measure),
    `0x109C32` and `0x109CE8`.
  - The game recovers by itself: every image is identical, and so is the RAM in every other
    VBlank.
  - Between two VBlanks every instruction has the same duration in MAME and in the port
    (`tools/mame/cycles.lua`, `compare_cycles`), and the handler entries keep a constant offset
    (`tools/mame/entry_cycles.lua`, `PD_WATCH_PC`) except in these frames: MAME accepts the
    interrupt as if it had come 2-4 cycles earlier or later.
  - In about 10 000 other frames with the same margins MAME agrees with the port. Moving the
    VBlank (+27 cycles) or the Bcc.b sampling breaks the other runs; +28 changes nothing.
    YM2610 timers, I/O, sound commands and MAME's 20 ms sound update are not near those
    VBlanks. The cause is inside MAME's scheduler, not in the emulated hardware; the time-boxed
    study ends here.
  - The test accepts exactly these 74 VBlanks (`analysis\phase3\play\partida1_known_vblank.txt`,
    `compare_fingerprints.py KNOWN.txt`, `verify_mission.py --known-differences`): a new
    difference fails, and so does a known one that no longer differs.
- **SSG noise (fixed).** At 96.46 s the Z80 raised the volume of SSG channel C with noise
  enabled (`R07=1C`, `R0A=01`), and the noise differed from then on: MAME's noise generator was
  497 steps ahead of the port's. Found as a black box:
  - **Probes** (`tools/ymprobe/run_probe.py`, `tools/mame/ym_probe.lua`, scripts in
    `analysis\phase3\ssg`): noise only on channel A, decoded bit by bit from MAME's recording.
    MAME's generator is the port's: the same 17-bit LFSR (seed 1 at power-on), the same rate for
    every period, and the same behaviour when the period changes (200 changes, 0 steps apart).
    On a second boot (saved NVRAM, no watchdog reset) its phase equals the port's.
  - **The difference is the first-boot watchdog reset.** In the recording, MAME's phase at
    96.46 s, rebuilt from the audio difference (it is exactly channel C's volume-1 level), is 497
    steps (994 SSG clocks) ahead.
  - **Model:** MAME's SSG is a separate device (ymfm's `ssg_override`) whose stream is updated
    lazily, at its register writes and every 20 ms. The soft reset does not update it, so the
    SSG is in effect reset at its last update (4.880 s; reset at 4.884 s). The port clocks the
    SSG inside each output sample (5 or 4 clocks), so after the reset it runs the clocks of the
    samples since that update (999) less those of the extra sample the reset adds (5): 994.
    Other values break the audio (2, 4, 5, 7, 8 tried).
  - Code: `src/neogeo/sound.c` (`SSG_UPDATE_PERIOD`), `ym2610::ssg_clock` in ymfm (`PORT
    CHANGE`). Save states change format (version 4).
  - Not a MAME save-state reader: `tools/mame/save_states.lua` saves states at given frames;
    the noise state sits at offset 90187 of the decompressed `mslug3` state, but the state is
    the SSG at its last stream update, not at the save, so it only bounds the phase.

## Changes

- **Coverage on NEO-SMA** (`tools/mame/coverage.lua`, `tools/coverage.py`):
  - the bank table comes from the game's descriptor through `tools/game_desc.py`;
  - the trace notes the P2 offset the window shows after each bank write (`SMA offset`);
  - P2 data reads are recorded as P2 offsets;
  - the script is guarded against MAME rerunning it after the watchdog's soft reset.
- **Analysis report** (`tools/analyze68k.py --report --functions`): where the 68000 runs, P2 data
  reads, bulk readers.
- **Build:** the generator takes every coverage file of the analysis folder
  (`phase3/coverage_*.json`).
- **Lockstep:** one executable per game; the machine model takes the cartridge from the
  descriptor (Metal Slug X protection, or NEO-SMA bank register and chip ID). Dumps of version 2
  (`tools/mame/dump_state.lua`) carry the last value written to the SMA bank register. The
  reference Musashi now clears the condition codes after reset, like the registers.
- **Recorded games:**
  - `setup/record_game.bat` (`grabar_partida.bat` in the workspace) records a game in MAME from an
    empty NVRAM;
  - `tools/mame_run.py --replay --name NAME` produces its references;
  - each one becomes the test `mslug3_play_<NAME>_vs_mame`.

## Pending

- Missions 3-5: more recordings when available.
- Phase close: report and CLAUDE.md.
