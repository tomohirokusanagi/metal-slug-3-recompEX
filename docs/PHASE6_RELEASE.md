# Phase 6: publishing on GitHub

**State:** closed (2026-10-17). Public repository and release v1.0.0, each step with the user's explicit OK.

**Repository:** https://github.com/AlmazProud/metal-slug-3-recomp (public, branch `main`)
- **License:** MIT, for the port's code only (`LICENSE`, AlmazProud, as Metal Slug X's). The game
  belongs to SNK, as the README states.
- **History:** kept whole (it starts with the import of the Metal Slug X port's code, MIT).

The method is Metal Slug X's Phase 10 (`C:\Projecto Decompile\repo\docs\PHASE10_RELEASE.md`).

## Stage 1: documentation and version

- **`README.md`** (new, English): what the port is, legal notice, quick start (GOG, Steam, MAME
  set), features, controls, where the settings go, how it works and how it was verified, the
  Rootmars divergence as a known difference (the user's decision), building, layout, licenses.
  A hidden comment at the top leaves room for the author's own note.
- **Version 1.0.0** (`src/port/version.h`): `--version`, the F3 panel, the "game not found"
  screen and the executable's properties.

## Stage 2: audits (`tools/audit.py`)

- **History:** every version of every file of every commit (568) is whitelisted text of at most
  1 MB without long hex, base64 or byte-array runs, and holds no run copied from the ROMs. The ROM
  search ran four times, against the GOG files, MAME's encrypted `mslug3` set, the Neo Geo BIOS
  and Metal Slug X's files: no match.
- **One exception:** `src/games/mslug3/cmc_tables.h`, the CMC42 sprite encryption's key tables
  (17 x 256 bytes: the cipher's parameters, learned from MAME as a black box in Phase 5, no game
  data; the ROM search covers it). They are only needed for MAME's encrypted set; the GOG and
  Steam files are already decrypted. Publishing them is what MAME and FinalBurn Neo do; it is the
  one legally sensitive part (a protection of the original board). Kept by the user's decision,
  listed in `BYTE_ARRAY_OK` with its reason.
- **Personal data:** no user name, mail or profile path in the history; every commit's author
  and committer is Alan Jair Zavala Martinez, as in Metal Slug X's public history.

## Stage 3: packaging and CI

- **`tools/package_release.py`** builds `release/metal-slug-3-recomp-v1.0.0-win64.zip` (about
  2.6 MB) from the interpreter-only build (it refuses one with `PD_HAVE_PROGRAM_mslug3`) and
  audits it. The zip holds:
  - `mslug3.exe` (about 2 MB, the menu fonts embedded) and `SDL3.dll`;
  - `LICENSE.txt`, `THIRD_PARTY.md` and `README.txt`;
  - `licenses/`: SDL3, Musashi, ymfm, chips z80.h, stb_truetype and the two fonts' OFL;
  - an empty `game/` folder with instructions.

  The release audit is clean against the four ROM sets. The zip, unpacked in an empty folder,
  runs the user's GOG copy to the start screen.
- **GitHub Actions** (`.github/workflows/build.yml`, Metal Slug X's): builds the distributable
  `mslug3.exe` on every push with the pinned toolchain (`setup/ci_tools.py`) and uploads it.
  Tests are not run there: they need the game.
- **Clean clone:** without ROMs, analysis or the environment's variables, with only the
  toolchain and Python in the PATH (GitHub's runners have Python), the same commands configure
  and build with no warnings; `mslug3.exe --version` says 1.0.0. Without the copy, CMake leaves
  out the Metal Slug X target and the tests.

## Stage 4: publishing (each step with the user's OK)

1. GitHub CLI was already signed in to the AlmazProud account (Metal Slug X's); no new login.
2. `gh repo create AlmazProud/metal-slug-3-recomp --public --source . --push`: the full history,
   `main` the same commit as the local one.
3. CI: the first run (push of `da4aae3`) passed in under a minute with no warnings; the executable
   built on GitHub says `metal-slug-3-recomp 1.0.0`.
4. Release **v1.0.0**: https://github.com/AlmazProud/metal-slug-3-recomp/releases/tag/v1.0.0, with
   `metal-slug-3-recomp-v1.0.0-win64.zip` (2 751 573 bytes, SHA-256 `b92a54f8…cac06`, rebuilt from
   the last commit and audited clean just before; the uploaded file's digest matches).
