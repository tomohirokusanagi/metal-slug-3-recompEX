/* Metal Slug 3 (SNK, 2000): game descriptor (hashes, addresses and chip tables; never game data).
 *
 * The GOG copy is the arcade `mslug3` set (NEO-SMA "green") with MAME's regions already
 * decrypted: docs/ROM_MAP.md. Its hashes are the reference for "verified". MAME sets of this
 * game are encrypted (NEO-SMA program, CMC42 sprites) and not supported yet.
 */
#include "neogeo.h"

/* NEO-SMA bank table: index (bits 3, 6, 9, 12, 14, 15 of the value written to 0x2FFFE4) ->
 * offset of the 1 MB window from the start of P2. Learned from MAME by writing all 65 536
 * values and sampling the window (tools/mame/sma_bank_map.lua, tools/sma_banks.py). */
static const uint32_t SMA_BANKS[64] = {
    0x000000, 0x1A0000, 0x0E0000, 0x260000, 0x320000, 0x4C0000, 0x400000, 0x000000,
    0x040000, 0x1E0000, 0x120000, 0x2A0000, 0x360000, 0x000000, 0x440000, 0x000000,
    0x020000, 0x1B0000, 0x0F0000, 0x270000, 0x330000, 0x000000, 0x410000, 0x000000,
    0x060000, 0x1F0000, 0x130000, 0x2B0000, 0x370000, 0x000000, 0x450000, 0x000000,
    0x070000, 0x200000, 0x140000, 0x2C0000, 0x380000, 0x000000, 0x460000, 0x000000,
    0x0B0000, 0x240000, 0x180000, 0x300000, 0x3C0000, 0x000000, 0x4A0000, 0x000000,
    0x090000, 0x210000, 0x150000, 0x2D0000, 0x390000, 0x000000, 0x470000, 0x000000,
    0x0D0000, 0x250000, 0x190000, 0x310000, 0x3D0000, 0x000000, 0x4B0000, 0x000000,
};

static const NgGame GAME = {
    .id = "mslug3",
    .title = "Metal Slug 3",
    .project = "metal-slug-3-recomp",
    .gog_id = "1370911530",
    .dotemu = {
        [NG_DOTEMU_P] = {"mslug3_game_m68k", 9437184, "30d0e23e20f9430f9cfdddf18feafefb485b7fc6ee82f4b9fe871e1e3f1eaad7"},
        [NG_DOTEMU_BIOS] = {"mslug3_bios_m68k", 131072, "01ff1db85c5b209d4f5879ea8348e3b39a237532c37232f14c2b48945e9aa7d8"},
        [NG_DOTEMU_FIX_GAME] = {"mslug3_game_sfix", 524288, "4c94163ccee4440165fffbc7c0b0ac0f5edff3d8744c05ea689b006dbb2a5e16"},
        [NG_DOTEMU_FIX_BIOS] = {"mslug3_bios_sfix", 131072, "676765a530d9dcd2a5161aeefa1f91e7fbae273dbaa9b1cd68f5adbc71bb55b6"},
        [NG_DOTEMU_TILES] = {"mslug3_tiles", 67108864, "0defc28d361448907c34334ed1d63bb7ac24dabc40e7d289397ad40eb4193c1a"},
        [NG_DOTEMU_ZOOM] = {"mslug3_zoom_table", 131072, "2a76f023dc578804c6bcd58ed514ffc04fcb433b3bd75d4452575ffda57a0707"},
        [NG_DOTEMU_Z80] = {"mslug3_game_z80", 524288, "76ae674442bcabfa8cad03e8048d38a7755d916a3a9d3a2b9ca835091cec3347"},
        [NG_DOTEMU_ADPCM] = {"mslug3_adpcm", 16777216, "22b5b66ac8005ee9ceefb8129494aba98fdeb7017e34dc184946ecc3775be631"},
    },
    .gog_p1_sha256 = "2d2ee86a3f19b0776727ff01304e69217b3872ecaf26a161b760698410df4dd4",
    .mame = NULL,
    .n_mame = 0,
    .cart = NG_CART_SMA,
    .fix_bank = NG_FIX_BANK_ROWS,
    .sma_bank_reg = 0x2FFFE4,
    .sma_bank_bits = {3, 6, 9, 12, 14, 15},
    .sma_banks = SMA_BANKS,
    .sma_id_addr = 0x2FE446,
    .sma_id = 0x9A37,
};

const NgGame *const ng_game = &GAME;
