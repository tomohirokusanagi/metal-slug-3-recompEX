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
  tools\        audit.py, check_commit.py, hooks\ (pre-commit)
  docs\         per-phase documentation
```

Activate the environment: `. "C:\Projecto Decompile\MS3_Port\env.ps1"` (PowerShell) or
`call "C:\Projecto Decompile\MS3_Port\env.bat"` (cmd). `PD_ROOT` is the workspace,
`PD_TOOLS` the shared tools. Verify: `MS3_Port\INSTALL.bat -VerifyOnly`.

## Status by phase

| Phase | Status |
|---|---|
| Environment | **Closed** (2026-10-12), pending approval. Verification 17/17 OK. ROMs copied to `roms\`. |
| 0. Reconnaissance | Next. Plan approved: ROM map, SMA and CMC42 re-encryption (option A) with the Lua region overwrite as fallback (option B), SMA protection traced in MAME. |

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

## Findings (reconnaissance before Phase 0, to be confirmed and documented in Phase 0)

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

- [ ] Phase 0 (reconnaissance), then the plan for the next phases. Planned for later: import the
      runtime from Metal Slug X in its own phase, split the game profile, and keep Metal Slug X
      runnable as a regression test of the generic runtime (approved by the user, 2026-10-12).
