# Phase 2: Metal Slug 3 hardware in the interpreter

**State:** closed (approved 2026-10-13).

`mslug3.exe` (interpreter, no recompiled code yet) boots the user's GOG copy and runs, identical
to MAME 0.289 in work RAM, palette and image on every frame:
- the first boot with an empty NVRAM, which ends with a watchdog reset;
- the BIOS and the attract demo;
- a game start: a credit, START, soldier select and Mission 1 with a simple bot until game
  over.

The attract mode's audio is also identical to MAME's `-wavwrite` output, sample for sample. In
the game, the ADPCM-B channel still differs (see "Known difference").

Metal Slug X never broke: its 20 tests passed after every step.

## Verification

References: `tools/mame_run.py` (MAME 0.289, rebuilt set in `roms\mame`, written to
`analysis\phase2`, outside the repo). The port replays MAME's recorded inputs and clock date.

| Run (`ctest`) | Frames | RAM + palette (VBlank acks) | Images | Audio |
|---|---|---|---|---|
| `mslug3_attract_vs_mame` | 10 007 | 10 616 / 10 616 | 10 002 / 10 002 | `mslug3_attract_audio_vs_mame`: 9 389 907 / 9 389 907 samples per channel |
| `mslug3_start_vs_mame` | 9 001 | 8 652 / 8 652 | 8 996 / 8 996 | FM, SSG and ADPCM-A identical; differs from the first ADPCM-B sound (33.2 s) |

`ctest`:
- personal build: **24/24** (20 Metal Slug X, 4 Metal Slug 3);
- interpreter-only build (`build-dist`): **22/22**.

The window was also checked (`PD_WINDOW_TEST`): the game in the window, and the pause menu.
The notice "Unrecognized game version: cheats and debug are off" is expected: Metal Slug 3's
profile is still empty.

## Cartridge: NEO-SMA (`bus.c`, `games/mslug3/game.c`)

- A write to `0x2FFFE4` selects the 1 MB P2 window: bits 3, 6, 9, 12, 14 and 15 of the value
  index the 64-entry offset table (Phase 0, checked on all 65 536 values). The window is read
  from the 9 MB program: `0x100000 + offset`.
- `0x2FE446` reads as the chip ID `0x9A37`. Bank 0 at reset.
- The table, the register and the ID live in the game descriptor (`NgGame`: `sma_*`). They are
  hardware facts learned from MAME as a black box, not game data.
- The machine keeps the P2 window as a program offset (`ng.p2_base`) for both cartridge types.
  Save states are version 2.

## Fix layer banking (`video.c`)

The 512 KB fix has four 128 KB banks. The bank of each tile row comes from a table the game
keeps at VRAM `0x7500`/`0x7580` (`NG_FIX_BANK_ROWS`). This is the rule MAME's documentation
gives for Garou and Metal Slug 3: `neogeo_spr.cpp` in the local reference, read only.

## The first boot: a watchdog reset

With an empty NVRAM the game initialises its backup RAM and waits for the watchdog, which
resets the machine at frame 289. Metal Slug X never did this, and MAME's soft reset shifts its
timing against the 68000 in ways the hardware would not. All of this was measured against MAME,
with cycle traces and the beam position in the debugger trace (`beamx`/`beamy`), not derived.

- **Watchdog timeout:** it counts from the write access to `0x300001`, which starts 4 cycles
  before the write ends, not from the end of the instruction (`bus.c`).
- **68000 restart (`machine.c`):**
  - the 68000 restarts from the expiry, not from the end of the instruction that crossed it;
  - its cycle count, which sets the E clock phase of the interrupt acknowledge, starts over
    2 cycles before the expiry;
  - the first instruction comes 32 cycles after the expiry.
- **Video offset (`ng.video_offset = -1`):** afterwards the line starts (drawing, sprite lists,
  and the beam position MAME reports) come 1 cycle earlier relative to the 68000. The VBlank
  IRQ and the vertical counter the game reads do not move.
- **Sound side (`ng_sound_reset`):** as MAME's soft reset.
  - The Z80 restarts at 0 with interrupts off (IM 0, I and R cleared) but keeps its other
    registers and its RAM.
  - The YM2610 is reset and gives one more sample, as MAME's stream does.
  - The command latch is acknowledged and the NMI disabled.
  - The NEO-ZMC banks, the reply, the clocks and the audio stream go on.
  - Before this phase the reset also cleared the Z80 clock, which then caught up 4.9 s at once.
- **MAME Lua scripts:** MAME runs the autoboot script again after the soft reset, which
  truncated the output files. `scripted_run.lua` now runs only once.

## Video write timing of MOVEM (`bus.c`)

`MOVEM <list>,(An)` / `-(An)` writes one word every 4 cycles after the prefetch of the register
mask. Metal Slug 3 sets the LSPC address and data with `MOVEM.W`. A few of those writes fell on a
line start and were ordered after the line instead of before it, giving one-line differences in
the image. This is a general fix; Metal Slug X is unchanged.

## Sound (`sound.c`)

Measured against MAME's trace of the Z80 port writes (`tools/mame/trace_ym.lua`). In the attract
mode all 71 624 writes now match MAME's, at a constant offset. Before these changes, writes
after an interrupt came one instruction late now and then, and the driver drifted.

- **Interrupts:**
  - MAME's Z80 takes an interrupt raised at T at the end of the instruction running at T.
  - z80.h samples the pins one T-state before an instruction's end, and the port sees a pin
    change from the next T-state.
  - So the YM2610 timers and the 68000's NMI are applied two T-states early (`IRQ_LEAD`).
- **RETN/RETI:** z80.h copies IFF2 to IFF1 after the next fetch, so an interrupt pending when
  the NMI handler returns waited one more instruction. MAME takes it right away. The copy is
  now done before that last step; z80.h itself is unmodified.
- **68000 commands:** a command reaches the Z80 one cycle into the write access, where MAME runs
  the write handler, not at the end of the 68000 instruction.
- **Z80 power-on:** registers at 0, as in MAME. z80.h uses 0xFFFF, and Metal Slug 3's driver
  writes A to port 0x18 before loading it.
- **Samples:**
  - the 55 555 Hz sample clock runs one Z80 T-state later relative to the Z80
    (`SAMPLE_PHASE`). In the attract mode a key-on fell within 0.25 µs of a sample boundary;
  - the FM/SSG mix is done in single precision on normalised samples, as in MAME's streams.
- **512 KB M1:** the NEO-ZMC banks beyond 128 KB are used from the attract mode on. The
  identical audio validates them in practice.

### Known difference: ADPCM-B

The game run's first ADPCM-B sound (33.2 s, a sample on the right channel) decodes to different
values than in MAME. The Z80's writes are identical in content and timing, and FM, SSG and
ADPCM-A stay identical, so the difference is inside the YM2610 core.

The attract mode never uses ADPCM-B: 0 starts, against 178 in the game run.

The likely cause is the ymfm version:
- the port bundles commit `81aec25` (`THIRD_PARTY.md`);
- MAME 0.289 bundles its own copy in `3rdparty/ymfm`, which is not in the local reference.

Without ADPCM-B interpolation the output does not match MAME either. The game run's audio is
therefore not a test yet. Its RAM, palette and image are unaffected: the 68000 does not depend
on it.

## Tools

- `tools/mame_run.py`: scripted MAME runs for any game, generalizing Metal Slug X's
  `stage_run.py`.
  - Scripts: `attract`, `start` (a credit, START, the first soldier, then a bot) or a script
    file.
  - It records an `.inp`; `--replay` plays it back. `--wav` records the audio and
    `--screenshots` captures frames.
- `tools/verify_audio.py` and `compare_audio.py --require-exact`: the port's audio against
  MAME's, sample for sample.
- `PD_DUMP_VRAM` (with `PD_DUMP_V`): the port and `fingerprints.lua` also dump the LSPC VRAM.
  In MAME it is read from the sprite generator's `m_videoram` save item.
- MAME notes:
  - in the debugger, the trace action `{tracelog "C=%d Y=%d X=%d ",totalcycles,beamy,beamx}`
    gives the beam position at every instruction;
  - Lua write taps on the LSPC registers (`0x3C0000-0x3C0003`) never fire, while one on
    `0x3C000C` does;
  - `screen:snapshot()` at frame N shows the port's frame N, while `screen:pixels()` in the
    frame notifier shows frame N - 1 (`compare_fingerprints.py` already pairs them).

## Metal Slug X

Its 20 tests passed after every step. Against the stage 3 recording, its audio compared with
MAME is the same before and after this phase: correlation 0.937 at 20 s, and drifting later.
That difference predates the port of Metal Slug 3 and was not studied here.

## Pending

- **ADPCM-B:** use the ymfm version MAME 0.289 bundles, or find the difference, then make the
  game run's audio a test.
- **Phase 3:** analysis and recompilation of Metal Slug 3. `analyze68k.py`, `coverage.py`,
  `program.py` and the lockstep model still assume Metal Slug X's layout.
- **Metal Slug 3's profile:** cheats, debug, logo and sound names. Until then the menu shows
  "Unrecognized game version".
- **Longer verification:** the user's recording of a mission (Phase 4).
