# Phase 1: the Metal Slug X runtime, imported and made generic

**State:** closed, pending approval.

The code of the finished Metal Slug X port now lives in this repository, made generic: the Neo
Geo runtime, the frontend and the tools take the game from a descriptor instead of Metal Slug X
constants. One source tree builds two executables:

- **`mslug3.exe`**, the product. It loads and verifies the user's Metal Slug 3 copy. The
  Metal Slug 3 hardware (NEO-SMA banks, 512 KB M1 banking, CMC fix banking) comes in Phase 2.
- **`mslugx.exe`**, the regression target. It is built only when the Metal Slug X workspace is
  next to this one, and is never released. Its 20 tests against MAME guard the shared runtime.

## Import

- **One commit** (`Import the Metal Slug X port's code`) copies `src/`, `external/`, `tests/`,
  `CMakeLists.txt` and the analysis, recompiler, MAME and verification tools from
  https://github.com/AlmazProud/metal-slug-x-recomp at commit `ba54331`.
  - The copy is unchanged; files already adapted in this repo were kept.
  - MIT license, Copyright (c) 2026 AlmazProud. Musashi, z80.h and ymfm are listed in
    `THIRD_PARTY.md`.
- **Baseline:** built against the Metal Slug X copy, the imported code passed the same 20
  tests as in its own repository (`repo\build-msx`).
- The Metal Slug X repository was not modified: it is still at `ba54331` with a clean working
  tree.

## The game descriptor

| Where | What | Metal Slug X | Metal Slug 3 |
|---|---|---|---|
| `src/games/<id>/game.c`: `NgGame ng_game` (runtime, `neogeo.h`) | id, title, project, GOG id | `mslugx`, 2046360890 | `mslug3`, 1370911530 |
| | DotEmu files (name, size, SHA-256) per role | 8 files | 8 files (P 9 MB, fix 512 KB, M1 512 KB, V 16 MB, C 64 MB) |
| | MAME set files (kind P/S/M/V/C, index, CRC, SHA-1) | 14 entries (two P1 versions) | none: encrypted sets are not supported yet |
| | cartridge type | `NG_CART_ALTERA_MSLUGX` | `NG_CART_SMA` (implemented in Phase 2) |
| `src/games/<id>/profile.c`: `GameProfile game_profile` (frontend, `profile.h`) | menu title, profile windows and their SHA-256, cheat addresses, logo sprites, vehicles | the former `profile.h` values | empty: cheats, debug, blood and logo off |
| `src/games/<id>/sounds.c` | built-in sound names (`tools/sound_catalog.py`) | 264 sounds | none yet |

Per-game folders: a file named `<id>_*.c` would match the `.gitignore` rule that protects the
user's ROM files (`mslug3_*`, `mslugx_*`). That happened in two intermediate commits, which do
not build from a clean checkout. The pre-commit hook now rejects any source file the
`.gitignore` would leave out.

## What changed in the shared code

- **Runtime (`src/neogeo/`):**
  - `roms.c` loads the DotEmu files and the MAME set of `ng_game`; the system ROMs (BIOSes,
    `sfix`, `000-lo`) stay in `roms.c`.
  - A MAME set is joined generically: P and V concatenated, C in odd/even pairs, S and M as
    they are.
  - `bus.c` uses the ALTERA protection and its bank register only for that cartridge type.
  - `sound.c` masks the M1 windows with the loaded M1 size.
  - `NgRoms` carries `fix_game_size` and `z80_size`.
- **Frontend (`src/port/`):** the following come from `ng_game` / `game_profile`:
  - window title, settings folder and `<id>.ini`;
  - GOG registry id and usual folders;
  - "game not found" screen, usage text, `--version` and config file headers;
  - start menu title and the sound file header.

  The manifest is `port.manifest`; each game has its `<id>.rc`. Version 0.1.0.
- **Build (`CMakeLists.txt`, `src/CMakeLists.txt`):**
  - `pd_recompiled_program(id roms analysis)` and `pd_game_executable(id)`;
  - `PD_ROMS` / `PD_ANALYSIS` for Metal Slug 3;
  - `PD_MSX_ROMS` / `PD_MSX_ANALYSIS` (default: the parent workspace's `roms\` and `analysis\`)
    for the regression target;
  - Metal Slug X tests carry the label `mslugx`, Metal Slug 3 tests `mslug3`
    (`ctest -L mslug3`).
- **Tools:**
  - `--game` (default `mslug3`) in `program.py`, `generate_tests.py`, `analyze68k.py`,
    `audit_cycles.py`, `coverage.py` (MAME machine) and `validate_decoder.py`;
  - `zip_set.py` and `sound_catalog.py` take the game as an argument;
  - `coverage.py` and `stage_run.py` find MAME through `PD_TOOLS`.
  - Metal Slug X-only tools say so (`stage_run.py`, `trace_protection.lua`).

## Verification

| Build | Tests | Result |
|---|---|---|
| Personal (`repo\build`, recompiled Metal Slug X program; Metal Slug 3 interpreter-only until its analysis exists) | 20 Metal Slug X + `mslug3_roms_gog` | **21/21** |
| Interpreter only (`repo\build-dist`, `-DPD_RECOMPILED=OFF`) | 18 Metal Slug X + 1 Metal Slug 3 | **19/19**; `mslug3.exe` 1.3 MB |
| Clean clone of the repository | same as personal | **21/21** |

- The tests were run after every step (descriptor, frontend, two executables, tools). Metal
  Slug X never changed: Mission 1 and the 10 stage runs are identical to MAME, and the
  differential and lockstep tests, save states, sound menu and MAME set loader all pass.
- The Metal Slug X window was also checked (`PD_WINDOW_TEST`):
  - menu as before;
  - `mslugx.ini` in its own settings folder;
  - title logo generated.
- `mslug3_roms_gog`: `mslug3.exe` loads the GOG copy as "PC release files (DotEmu), GOG
  program, BIOS us" (all 8 files verified). The BIOS frame runs with 0 unmapped accesses.
- `audit.py history`: clean against both copies' ROMs.

## Pending (later phases)

- **Phase 2 (Metal Slug 3 hardware in the interpreter):**
  - NEO-SMA bank table and chip ID;
  - the P2 window over the 9 MB region;
  - CMC fix banking, reaching attract mode against MAME screenshots.
- **The analysis and recompilation tools still assume Metal Slug X's layout** (1 MB P1 + P2
  banks with code in bank 1): `analyze68k.py`, `coverage.py`, `program.py`, the lockstep
  machine model (ALTERA). They are adapted with the Metal Slug 3 analysis.
- **Release tooling:**
  - `tools/package_release.py` still writes Metal Slug X's texts;
  - the GitHub Actions workflow was not imported;
  - both come with the release phase.
- **Sound:** `sounds.h` assumes the Metal Slug X sound driver modes (00/10/11). This has to be
  checked for Metal Slug 3 before its sound menu.
