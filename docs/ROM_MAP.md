# ROM_MAP: GOG/DotEmu files and MAME's `mslug3` set

Source: GOG installation of Metal Slug 3 (`K:\Metal Slug 3`, GOG id 1370911530), folder
`resources\game\`, copied to `roms\` (`INSTALL.bat -CopyRoms`).

Oracle: MAME 0.289. Every hash below comes from `mame -listxml mslug3` and was checked by
CRC32 **and** SHA1 with `tools/extract_roms.py`.

**Main result: the GOG copy is exactly the arcade `mslug3` set (NEO-SMA "green" version).**
The DotEmu files hold MAME's memory regions *after* decryption; inverting the decryption gives
back all 16 cartridge files of the MAME set byte for byte. Unlike Metal Slug X, the program is
the arcade one.

## Summary

| DotEmu file | Bytes | MAME region | MAME ROM(s) | Transformation | Verified |
|---|---|---|---|---|---|
| `mslug3_game_m68k` | 9 437 184 | `cslot1:maincpu` (decrypted) | `256-pg1.p1`, `256-pg2.p2` (encrypted), `green.neo-sma` | inverse NEO-SMA program map (below) | **OK** (3 files) |
| `mslug3_game_sfix` | 524 288 | `cslot1:fixed` | none: derived from the C ROMs | fix format; equals the fix MAME derives from the rebuilt C ROMs | **OK** (identical) |
| `mslug3_game_z80` | 524 288 | `cslot1:audiocpu` | `256-m1.m1` | none | **OK** |
| `mslug3_adpcm` | 16 777 216 | `cslot1:ymsnd:adpcma` | `256-v1.v1`...`256-v4.v4` (4 MB each) | split | **OK** (4 files) |
| `mslug3_tiles` | 67 108 864 | `cslot1:sprites` (decrypted) | `256-c1.c1`...`256-c8.c8` (CMC42-encrypted) | sprite format (as Metal Slug X) + inverse CMC42 map | **OK** (8 files) |
| `mslug3_bios_m68k` | 131 072 | `mainbios` | `sp-u2.sp1` (US MVS, `-bios us`) | none | **OK** |
| `mslug3_bios_sfix` | 131 072 | `fixedbios` | `sfix.sfix` | fix format | **DIFFERENT**: 28 bytes (below) |
| `mslug3_zoom_table` | 131 072 | `spritegen:zoomy` | `000-lo.lo` | none | **OK** |
| — | — | `audiobios` | `sm1.sm1` | not in GOG: first 128 KB of M1 | STAND-IN |
| `mslug3_spr_usage` | 131 072 | — | — | DotEmu metadata: 2 bits per sprite tile (524 288 tiles) | n/a |
| `mslug3_gfix_usage` | 16 384 | — | — | DotEmu metadata: 1 byte per fix tile (16 384 tiles) | n/a |
| `mslug3_stage_1..5`, `mslug3_multi_stage_1..5` | 16-33 KB | — | — | DotEmu menu data, not part of the hardware | n/a |

The BIOS (`sp-u2`), the zoom table and the DotEmu formats are the same as in the Metal Slug X
copy: `mslug3_bios_m68k` and `mslug3_zoom_table` are byte-identical to the Metal Slug X ones.

## How the encrypted files were rebuilt without MAME's code

MAME is used as a black box (`tools/probe_decryption.py`, `tools/mame/dump_region.lua`):

1. a complete `mslug3` set is built where the probed files hold **synthetic patterns** (all
   zeros, all ones, one pattern per address bit, one per data bit; random data for a linearity
   check);
2. MAME loads them, runs its decryption at start, and the Lua script dumps the resulting
   region;
3. the transformation is deduced from the patterns, and checked: the tool stops if any output
   unit does not fit the model (constant, or a bit permutation of one input unit XOR a
   constant).

The learned maps are saved as `program_map.npz`, `sprites_map.npz` and `fixed_map.npz` in
`analysis\phase0\probe\` (generated locally, never versioned). `tools/extract_roms.py` inverts
them. About 2 + 22 + 16 runs for the program (45 s) and 5 + 26 + 8 for the graphics (6 min).

### Program (NEO-SMA)

Input: `256-pg1.p1` + `256-pg2.p2` as 4 Mi 16-bit words (file byte order). Output: the 9 MB
`maincpu` region.

- **Every output word is an input word with its 16 data lines swapped**, with no XOR. Input bit
  b goes to output bit: 0→9, 1→11, 2→7, 3→12, 4→15, 5→1, 6→0, 7→8, 8→6, 9→2, 10→3, 11→14,
  12→5, 13→10, 14→13, 15→4.
- **Address map:**

  | Output (region) | Content |
  |---|---|
  | `0x000000-0x0BFFFF` | the fixed P1 area: input words `0x268000`-`0x2E7FF7` (from inside P2), scrambled |
  | `0x0C0000-0x0FFFFF` | `green.neo-sma`, the chip's own ROM, unencrypted (constant: does not depend on the P files) |
  | `0x100000-0x8FFFFF` | the 8 MB P2 space: input words in order of 1 MB blocks, scrambled within each block |

- All 4 194 304 input words are used; the 393 216 words that appear twice (fixed area and P2)
  are identical in GOG's file.
- In GOG's file the last 2 MB (`0x700000-0x8FFFFF`) are zero; the rebuilt `256-pg2.p2` still
  matches, so the arcade ROM holds the same. No bank reaches them (below).

### Sprites (CMC42) and fix

Input: the 8 C ROMs as one 64 MB image in region order (even bytes from the odd C ROMs, odd
bytes from the even ones).

- **GF(2)-affine** (0 bytes out of 64 MB break `f(a)^f(b)^f(a^b)^f(0) = 0` with random a, b).
- **Model:** output byte i = input byte sigma(i) XOR k(i). The data bits are not permuted; the
  XOR k(i) is non-zero on 66 846 720 of the 67 108 864 bytes.
- **Fix:** the 512 KB `fixed` region is taken from 524 288 scattered bytes of the same image,
  with the same model. Computed from the rebuilt C ROMs, it is byte-identical to
  `mslug3_game_sfix`.
- The XOR stream is 64 MB of data learned from MAME. It stays in `analysis\` and is never
  versioned (see Risks).

### Formats (same as Metal Slug X)

- **P:** the region keeps MAME's file byte order (16-bit little-endian words), so the 68000
  view is obtained by swapping each byte pair.
- **S / fix:** DotEmu stores 4 bpp in row order. The Neo Geo layout uses column groups 2, 3, 0, 1
  for pixel pairs 0-1, 2-3, 4-5, 6-7 (`fix_dotemu_to_neogeo`).
- **C / sprites:** DotEmu stores 4 bpp in row order. The Neo Geo layout puts the left half at
  0x40, uses planes 0/2/1/3 per row and pixel x at bit 7 − x (`sprites_dotemu_to_region`).

## NEO-SMA protection (traced in MAME)

Tools: `tools/mame/trace_sma.lua` (attract mode and a game), `tools/mame/sma_bank_map.lua`
(writes all 65 536 values to the bank register and samples the window), `tools/sma_banks.py`.

- **Accesses the game makes:** only writes to **`0x2FFFE4`** (bank select). In 150 s of attract
  mode plus a game there were 356 681 writes there and no other write in `0x200000-0x2FFFFF`.
  There were no reads of `0x2FE000-0x2FFFFF`. The program holds 118 absolute references to
  `0x2FFFE4` and none to `0x2FE446`, `0x2FFFCC` or `0x2FFFF0` in code.
- **Bank select:** 6 bits of the written value matter, namely 3, 6, 9, 12, 14 and 15.
  - They form an index n (bit 3 = n0 ... bit 15 = n5).
  - Each index selects a 1 MB window of P2 (offsets from the start of the 8 MB P2 space, region
    `0x100000`), mapped at `0x200000-0x2FFFFF`.
  - The function was checked on all 65 536 values with 0 mismatches.
  - 49 distinct banks; 15 indices (n = 7, 13, 15, 21, 23, 29, 31, 37, 39, 45, 47, 53, 55, 61, 63)
    select offset 0, the same as n = 0.
  - The full table is in `analysis\phase0\sma_banks.txt`; the runtime's copy is in
    `src/games/mslug3/game.c` (Phase 2).
  - Highest offset: `0x4C0000`, so the window never goes past `0x5BFFFF`.
- **Bank at reset:** offset 0.
- **Chip ID:** reading `0x2FE446` returns `0x9A37`; the rest of `0x2FE000-0x2FFFFF` reads as ROM
  and is stable (no random number generator visible there). The game never reads it.

## Z80 (NEO-ZMC)

`tools/mame/trace_z80_banks.lua`:
- the driver selects banks through all four ports `0x08`-`0x0B` (I/O read; the high byte of the
  port address is the bank);
- banks seen include `08:6E` (`0x37000`) and `0B:0C` (`0x30000`), beyond the 128 KB of Metal
  Slug X's M1, so the runtime needs the full 512 KB M1 banking.

## Fix banking

All four 128 KB banks of the 512 KB cartridge fix hold tiles: 891, 3 272, 886 and 889 non-empty
tiles, matching `mslug3_gfix_usage`. A fix tile number in VRAM only has 12 bits, so the game
uses the fix bank switching of CMC boards. The runtime must implement it, verified against MAME
screenshots.

## Files MAME requires that GOG does not ship

- **`sm1.sm1`** (MVS Z80 BIOS, CRC `94416d67`): as in Metal Slug X, a stand-in is used. Here it
  is the **first 128 KB** of `256-m1.m1`, because M1 is 512 KB and MAME requires sm1's exact
  size.
  - MAME warns about the checksum and boots: BIOS, title, attract demo.
  - Audio over 60 s of attract mode (`-wavwrite`): sound in 42 of 60 seconds, starting at
    second 17 after the BIOS boot.
- **`sfix.sfix`:** GOG's system fix differs from MAME's in 28 bytes.
  - The changed tiles are 11 tiles that are empty in the original (`0x730`, `0xC80`, `0xC90`,
    `0xCA0`, `0xCC0`, `0xDA0`, `0xE00`, `0xE10`, `0xE50`, `0xF10`, `0xFA0`), now with a few
    pixels (image in `analysis\phase0\bios_sfix_diff.png`).
  - The Metal Slug X GOG copy had the original file.
  - The oracle and the port both use GOG's file, so this causes no divergence between them.

## Starting the oracle

```
python tools/extract_roms.py          (needs the maps: tools/probe_decryption.py program|graphics)
mame mslug3 -bios us -rompath "<workspace>\roms\mame"
```

Checked: title screen and attract demo (screenshots in `analysis\phase0\snap\`), and a game
started by script.

## Risks

- **A MAME set as input to the port (universal loader, later phase).** Reading a MAME set needs
  the decryption in the port itself. The program map is small: a 16-bit permutation plus an
  address map that should reduce to bit permutations. The CMC42 XOR stream, however, is 64 MB
  as learned. Before that phase, its structure must be found (how k(i) depends on the address
  bits), so that the port can carry a compact description instead of data learned from MAME.
  GOG and Steam users do not need it.
