# CLAUDE.md: Metal Slug 3 native port

Native Windows port of Metal Slug 3 (Neo Geo MVS, 2000) by **progressive static
recompilation**, following the method of the finished Metal Slug X port
(https://github.com/AlmazProud/metal-slug-x-recomp, local copy in `C:\Projecto Decompile\repo`,
which is **read-only for this project**): the 68000 code is translated to C, the Neo Geo
hardware is reimplemented as a native runtime, and everything is verified against MAME.

Goal: the same result as Metal Slug X. The game identical to the arcade, verified against MAME;
a modern frontend (menus, save states, filters, controls, autofire, rumble, blood, the
developers' debug menu, cheats, sound player); a universal loader (GOG / Steam / MAME set,
automatic detection, `game\` folder); and an interpreter-only release in a new repository
(e.g. `metal-slug-3-recomp`).

## Mandatory rules

1. **Bring your own ROM.** The repo never contains ROMs, BIOS, graphics, audio or extracted
   data. They are read from `..\roms\` at run time and validated by hash. The `.gitignore` is a
   whitelist; the pre-commit hook (`tools/check_commit.py`) rejects binaries, files over 1 MB
   and ROM copies; `tools/audit.py` runs before any publication.
2. **MAME only as hardware documentation and oracle.** No MAME code is copied. Permissively
   licensed libraries are preferred, each documented in `THIRD_PARTY.md`.
3. **MAME is the oracle.** All behaviour is validated against MAME (traces, per-frame RAM,
   palette and image fingerprints). Nothing is assumed without verification.
4. **Stack:** C17, CMake, Ninja, llvm-mingw and SDL3; analysis tools in Python 3. All tools are
   shared with the Metal Slug X port in `C:\Projecto Decompile\tools`.
5. **Language:** the assistant always talks to the user in Spanish. Everything in the
   repository (code, identifiers, comments, docs, commit messages) is written in English. The
   frontend is English and Spanish.
6. This file is updated when each phase closes.
7. **Commits:** small, author `Alan Jair Zavala Martinez <alvineslomejor@gmail.com>` (set with
   `git config --local`), message ending in
   `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
8. If a tool fails because of disk space, tell the user before looking for a workaround.
9. Build folders always go in `repo\build` or `repo\build-*`, never in `repo\` itself.
10. Nothing public (GitHub repository, releases) without the user's explicit confirmation.
11. The Metal Slug X repository is never modified from this project. Code is copied from it
    (keeping the MIT license, Copyright (c) 2026 AlmazProud) and made generic here.

**Way of working:** one phase at a time. Before writing code, present a short plan and wait for
the OK. When a phase closes, report what works, what is missing, the risks and the next step,
and wait for approval.

## Structure

```
C:\Projecto Decompile\
  tools\        portable tools, shared with the Metal Slug X port
  repo\         Metal Slug X port (reference, read-only)
  MS3_Port\
    repo\       this repository
    roms\       user's ROMs (outside the repo): mslug3_* from GOG + MANIFEST.sha256
    analysis\   analysis output        logs\   logs
    INSTALL.bat, env.ps1, env.bat, README.md   (copies from repo\setup\)
repo\
  setup\        installer (setup.ps1, versions.json, env.*, sdl3_test\)
  src\cpu\      dispatcher, 68000 state, Musashi fallback
  src\neogeo\   Neo Geo runtime (bus, LSPC, RTC, scheduler, ROMs, sound), shared by both games
  src\port\     SDL3 frontend (menus, configuration, headless mode), shared
  src\games\    one folder per game: game.c (NgGame: ROM catalog, cartridge type),
                profile.c (GameProfile: cheats, debug, logo), sounds.c (sound names)
  tools\        analysis, recompiler (recomp68k\), MAME Lua scripts (mame\), verification,
                audit.py, check_commit.py, hooks\, extract_roms.py, probe_decryption.py,
                sma_banks.py (most take --game; default mslug3)
  tests\        differential\ and lockstep\ (on Metal Slug X), loader\
  external\     Musashi, ymfm, z80.h (chips)
  docs\         per-phase documentation and ROM map
```

Build (environment active): `cmake -S repo -B repo\build -G Ninja -DCMAKE_BUILD_TYPE=Release`,
`cmake --build repo\build`, `ctest --test-dir repo\build` (`-L mslug3` / `-L mslugx`).
Builds `repo\build\src\mslug3.exe` and, when `C:\Projecto Decompile\roms` holds the Metal Slug X
copy, `mslugx.exe` (regression target, never released; its MAME references are read from
`C:\Projecto Decompile\analysis`: `PD_MSX_ROMS`, `PD_MSX_ANALYSIS`). Interpreter-only
(distributable) build: `-B repo\build-dist -DPD_RECOMPILED=OFF`. **Before closing any change to
shared code: all Metal Slug X tests must pass** (the user's condition: "que no se rompa el MSX").

Activate the environment: `. "C:\Projecto Decompile\MS3_Port\env.ps1"` (PowerShell) or
`call "C:\Projecto Decompile\MS3_Port\env.bat"` (cmd). `PD_ROOT` is the workspace,
`PD_TOOLS` the shared tools. Verify: `MS3_Port\INSTALL.bat -VerifyOnly`.

Docs: `docs/ROM_MAP.md`, `docs/PHASE1_IMPORT.md`, `docs/PHASE2_HARDWARE.md`, `docs/ADPCM_B.md`,
`docs/PHASE3_RECOMP.md`, `docs/PHASE3_COVERAGE.md`.

MAME references for Metal Slug 3: `python tools/mame_run.py --game mslug3 --script attract|start
--frames N --out analysis\phase2 [--wav]` (records an `.inp`; `--replay` plays it back with extra
Lua scripts through `PD_EXTRA_SCRIPT`); the `mslug3_*_vs_mame` tests read them.

Oracle: `python tools/probe_decryption.py program|graphics --base <any complete set> --work
analysis\phase0\probe` (once, learns the maps), then `python tools/extract_roms.py` rebuilds
`roms\mame\`, and `mame mslug3 -bios us -rompath "<workspace>\roms\mame"`.

## Status by phase

| Phase | Status |
|---|---|
| Environment | **Closed** (2026-10-12). Verification 17/17 OK. ROMs copied to `roms\`. |
| 0. Reconnaissance | **Closed** (2026-10-12). See `docs/ROM_MAP.md`. Option A achieved: the GOG copy is exactly MAME's `mslug3` set. |
| 1. Import the Metal Slug X runtime with a game profile | **Closed** (2026-10-13). See `docs/PHASE1_IMPORT.md`. `ctest`: 21/21 (interpreter-only 19/19). |
| 2. Metal Slug 3 hardware in the interpreter | **Closed** (2026-10-13). See `docs/PHASE2_HARDWARE.md`. `ctest`: 24/24 (interpreter-only 22/22). |
| 3. Analysis and recompilation | **Closed** (2026-10-14). See `docs/PHASE3_RECOMP.md`. `ctest`: 30/30 (interpreter-only 26/26). |
| 4. Profile and frontend | **Closed** (2026-10-15). See `docs/PHASE4_PROFILE.md`. `ctest`: 59/59 (interpreter-only 55/55). |
| 5. Universal loader (GOG / Steam / MAME set) | **Closed** (2026-10-15). See `docs/PHASE5_LOADER.md`. `ctest`: 64/64 (interpreter-only 60/60). |
| 6. Publishing on GitHub (`AlmazProud/metal-slug-3-recomp`) | **Closed** (2026-10-17). Public repository, release v1.0.0. See `docs/PHASE6_RELEASE.md`. `ctest`: 82/82 (interpreter-only 78/78). |
| After Phase 6 | v1.1.0 (2026-10-17): Keyboard / Gamepad tabs with configurable shortcuts and device pictures, run-ahead (`docs/QOL_FEATURES.md`). `ctest`: 84/84 (interpreter-only 80/80). |
| After Phase 6 | v1.2.0 (2026-10-17): gamepads (stick directions, each player's gamepad, gamepad type with an arcade stick picture, four profiles remembered by gamepad, the gamepad hides the cursor), CRT effect (lines, mask, glow, curvature). `ctest`: 84/84 (interpreter-only 80/80). |

### Phase 3: result

Details in `docs/PHASE3_RECOMP.md` and `docs/PHASE3_COVERAGE.md`.

- **Recompiled:** `mslug3.exe` runs P1 (fixed area and the NEO-SMA chip ROM) and the BIOS
  translated to C, with Musashi as the fallback. **No code runs from the P2 banks** (1 438 M traced
  instructions): the dispatcher did not change. Code in RAM (boot checksums) is interpreted.
- **Coverage:** three MAME recordings: attract, scripted game, and `partida1` (16.8 min recorded
  by the user with `grabar_partida.bat`: Missions 1-2 and the start of 3). Its replay runs 21 033
  interpreted steps against 45.8 M recompiled dispatches.
- **Against MAME:** all three runs identical in image and audio (the recording: 56 M samples);
  RAM identical except 74 known VBlanks of the recording where MAME takes the VBlank interrupt
  one instruction apart (residue and timing-derived words; accepted, listed per recording).
- **Lockstep** per game (`lockstep_mslug3_reset`, `lockstep_mslug3_game`); Metal Slug X's pass.
- **SSG fix:** MAME's SSG soft reset acts at its last stream update (noise phase after the
  first-boot watchdog reset); `ymfm` `ssg_clock` (`PORT CHANGE`), save states version 4.
- **Tools:** coverage and analysis on NEO-SMA (`game_desc.py`), recorded games
  (`setup/record_game.bat`, `mame_run.py --replay --name`, `mslug3_play_<NAME>_*` tests), YM2610
  probes (`tools/ymprobe/run_probe.py`), cycle and state probes (`entry_cycles.lua`,
  `save_states.lua`).
- **Speed:** scripted game 8.4 s recompiled against 20.3 s interpreted.

### Phase 2: result

Details in `docs/PHASE2_HARDWARE.md`.

- **Identical to MAME** in RAM, palette and image on every frame:
  - `mslug3_attract_vs_mame`: power-on with empty NVRAM (the first boot ends with a watchdog
    reset), BIOS and attract demo, 10 007 frames;
  - `mslug3_start_vs_mame`: credit, START, soldier select and Mission 1 with a bot until game
    over, 9 001 frames.
- **Audio:** both runs are identical to MAME's `-wavwrite`, sample for sample
  (`mslug3_*_audio_vs_mame`). The game's ADPCM-B needed MAME's own ADPCM-B behaviour, learned
  as a black box after the close (`docs/ADPCM_B.md`).
  - The port's copy of ymfm is modified, with changes marked `PORT CHANGE`.
  - `mslug3_adpcmb_probes_vs_mame` replays the probes.
- **Hardware added:**
  - NEO-SMA bank table and chip ID, in the descriptor;
  - row-banked fix layer;
  - the 512 KB M1 already worked.
- **MAME timing reproduced:**
  - **Watchdog reset:** the timeout counts from the write access; the 68000 restarts from the
    expiry, its count and E clock phase 2 cycles before it; line starts come 1 cycle earlier
    afterwards (`ng.video_offset`); MAME's soft reset on the sound side.
  - **MOVEM:** its video writes are ordered one by one.
  - **Z80:** interrupts apply two T-states early (`IRQ_LEAD`), and RETN/RETI accept pending
    interrupts at once.
  - **68000 commands:** they reach the Z80 one cycle into the write access.
  - **Audio:** registers at 0 at power-on, sample clock phase and single-precision mix.
- **Metal Slug X:** 20/20 after every step. Its audio against MAME (stage 3) is unchanged
  (pre-existing differences).

### Phase 1: result

Details in `docs/PHASE1_IMPORT.md`.

- **Import:** the Metal Slug X port's code (commit `ba54331`), copied in one commit. Built
  against the Metal Slug X copy it passed the same 20 tests (baseline in `repo\build-msx`).
- **Game descriptor:**
  - `NgGame ng_game` in `src/games/<id>/game.c` holds the DotEmu and MAME catalogs and the
    cartridge type;
  - `GameProfile game_profile` in `profile.c` replaces the `PROFILE_*` macros.
  - Runtime and frontend read them; there are no Metal Slug X constants left in shared code.
- **Two executables:**
  - `mslug3.exe`, interpreter only for now, loads and verifies the GOG copy (test
    `mslug3_roms_gog`);
  - `mslugx.exe` is the regression target.
- **Metal Slug X never broke:** 20/20 after every step. Also checked: the Metal Slug X window
  and menu, a clean clone, and `audit.py history` against both games' ROMs.
- **Pre-commit hook** now also rejects source files the `.gitignore` would leave out: files
  named `<id>_*.c` matched the ROM rule and were missing from two intermediate commits.

### Phase 0: result

Details in `docs/ROM_MAP.md`.

- **The GOG copy is the arcade `mslug3` set (NEO-SMA green), byte for byte.** DotEmu stores
  MAME's regions after decryption. `tools/extract_roms.py` rebuilds all 16 cartridge files
  (`green.neo-sma`, `256-pg1/pg2`, M1, V1-V4, C1-C8) with matching CRC32 and SHA1. The P1 is
  the arcade one, unlike Metal Slug X.
- **Decryption learned by black-box probing** (`tools/probe_decryption.py`): MAME loads
  synthetic patterns, `dump_region.lua` dumps its regions, and the map is deduced and checked
  on every probe. No MAME code was read or copied. (Reading MAME's source from the web was
  blocked by the session's permission classifier; the probes made it unnecessary.)
  - **NEO-SMA program:** a fixed 16-bit data line permutation plus an address map. The fixed
    P1 area (0-0xBFFFF) is relocated from P2 and the chip ROM sits at 0xC0000.
  - **CMC42 sprites:** GF(2)-affine: an address map plus an XOR per byte, no bit permutation.
    The 512 KB fix MAME derives from them equals `mslug3_game_sfix`.
- **NEO-SMA as the game uses it:**
  - only the bank register `0x2FFFE4`;
  - 6 bits of the value (3, 6, 9, 12, 14, 15) index a 64-entry table of 1 MB windows of P2,
    checked on all 65 536 values;
  - bank 0 at reset;
  - the chip ID `0x9A37` at `0x2FE446` exists but is never read;
  - no RNG accesses.
- **Differences from Metal Slug X that the runtime needs:**
  - SMA banking replaces the ALTERA protection;
  - P2 of 8 MB (6 MB used);
  - full 512 KB Z80 M1 banking (NEO-ZMC banks beyond 128 KB are used);
  - CMC fix banking, since all four 128 KB banks of the 512 KB fix hold tiles.
- **Oracle:** `mame mslug3 -bios us -rompath roms\mame`.
  - It boots to the title and attract demo, with sound (42/60 s with signal).
  - Stand-ins and differences:
    - `sm1.sm1` is the first 128 KB of M1;
    - `sfix.sfix` is GOG's system fix, which differs in 28 bytes (11 empty tiles with a few
      pixels added);
    - port and oracle use the same files.

### Environment phase: result

- Workspace `C:\Projecto Decompile\MS3_Port\` with `repo\`, `roms\`, `analysis\`, `logs\`.
- **Shared tools:** `env.ps1`, `env.bat`, `setup.ps1` and the pre-commit hook use
  `<root>\tools` if it exists and otherwise the parent's `tools\`. The installer run found all
  12 tools already installed (0 downloads) and the verification passed 17/17: 7-Zip, Python
  3.14.8 + pip (Capstone 5.0.7, NumPy 2.5.4), CMake 4.4.4, Ninja 1.13.2, clang 23.1.3, Java 21,
  MAME 0.289, MinGit, GitHub CLI, ImHex, SDL3 3.4.18 (configure, build and window) and Ghidra
  headless (nothing left outside its folder).
- Copied from the Metal Slug X repo and adapted: `setup\` (GOG path `K:\Metal Slug 3`, ROM
  filter `mslug3_*`), `.gitignore` (adds `mslug3_*`, `.neo-sma`, `.sp2`), `.gitattributes`,
  `LICENSE` (MIT, AlmazProud), `THIRD_PARTY.md` (tools only for now), `tools/audit.py`
  (executable `mslug3.exe`), `tools/check_commit.py` and the hook.
- **ROMs:** 20 `mslug3_*` files from `K:\Metal Slug 3\resources\game` in `roms\`, identical to
  the source, with `MANIFEST.sha256`.

## Findings (reconnaissance before Phase 0; confirmed in Phase 0, details in docs/ROM_MAP.md)

- **GOG install** at `K:\Metal Slug 3` (GOG id 1370911530): DotEmu files in `resources\game\`
  as in Metal Slug X, plus `mslug3_stage_1..5` and `mslug3_multi_stage_1..5` (DotEmu menu data).
- **MAME 0.289 sets:** `mslug3` (NEO-SMA "green", encrypted P `256-pg1/pg2`), clones
  `mslug3a` (SMA "white"), `mslug3h` (NGH, unencrypted 1 MB P1 + 4 MB P2) and `mslug3b6`
  (bootleg). All share C1-C8 (CMC42-encrypted), M1 and V1-V4.
- **Already identical to MAME (CRC + SHA-1):** `mslug3_game_z80` = `256-m1.m1`;
  `mslug3_adpcm` in four 4 MB pieces = `256-v1..v4`.
- **`mslug3_game_m68k` (9 MB):** bytes `0xC0000-0xFFFFF` are exactly `green.neo-sma`, so the
  copy is the `mslug3` (green SMA) version in what looks like the decrypted CPU layout. The
  last 2 MB are zero. Neither `mslug3h` CRC matches.
- `mslug3_tiles` is 64 MB (8 x 8 MB C ROMs), probably CMC42-decrypted; `mslug3_game_sfix` is
  512 KB (on CMC42 boards the fix comes from the end of the C ROMs).
- Disk at the start: C: 409 GB free, K: 171 GB free.

## To do

- [x] ADPCM-B as MAME 0.289's, learned as a black box (`docs/ADPCM_B.md`, approved method:
      "vía 2"). Repeat mode not covered yet.
- [x] SSG noise after the first-boot watchdog reset (MAME's SSG is reset at its last stream
      update): Phase 3, `docs/PHASE3_RECOMP.md`.
- [ ] SSG: in Metal Slug X's runs some SSG steps come one sample apart from MAME (2:9
      resampler phase). Study with `tools/ymprobe/run_probe.py` like the ADPCM-B.
- [x] Metal Slug 3's profile (cheats, debug, logo, sound names): Phase 4.
- [ ] Metal Slug X's audio against MAME (stage 3) differs from 10.2 s on, before and after
      Phase 2: first the SSG (above), then not studied.
- [x] Missions 2-5 covered by scripted MAME runs (Phase 4); more hand recordings would still
      add code paths.
- [ ] More recordings for Missions 3-5 (`grabar_partida.bat partidaN`, then
      `coverage.py --playback`, `mame_run.py --replay --name partidaN --wav`, `analyze68k.py`):
      their code runs interpreted until then (correct, not native).
- [ ] Quality-of-life features approved later: list in `docs/QOL_FEATURES.md` ("Planned").
- [x] Boss health bar and Boss Rush (`docs/BOSS_RUSH.md`): stages 0-3 closed (the bosses, their
      life and death, jumps verified against MAME; the health bar; Boss Rush).
- [ ] **First real divergence from MAME in normal play:** the final boss's section (Mission 5,
      Rootmars) uses the raster interrupt (~130 per frame); in 0.5 % of them MAME sees the
      interrupt ~2 cycles earlier or later than the port (the Phase 3 residual, MAME's scheduler),
      and there the game's time-sliced work ends up one step apart: RAM differs from VBlank 2804,
      18 of 8996 images. Not the CPU's cycles (identical). Study and tools: `docs/BOSS_RUSH.md`,
      `analysis\boss_rush\stage1`. Fixing it means modelling MAME's scheduler slices.
- [x] Release tooling: `tools/package_release.py` and the GitHub Actions workflow (Phase 6).
- [x] Sound menu: Metal Slug 3's driver modes are 00/10/11 (Phase 4).
- [x] Compact description of the NEO-SMA program and CMC42 sprite encryption (Phase 5:
      `tools/learn_cmc.py`, `src/games/mslug3/crypt.c`); MAME sets load.
- [ ] Lua in MAME (as in Metal Slug X): keep subscriptions and taps in global variables; each
      run needs a fresh nvram folder; Windows paths for MAME (not /c/...); region dumps: big-endian
      regions compose words big-endian (dump_region.lua handles both). MAME reruns the autoboot
      script after a soft reset (guard with a global). Write taps on the LSPC registers
      0x3C0000-3 never fire: use the debugger trace (`beamx`/`beamy`, `totalcycles`) instead.
