/* Metal Slug 3 (SNK, 2000): game descriptor (hashes only, never data).
 *
 * The GOG copy is the arcade `mslug3` set (NEO-SMA "green") with MAME's regions already
 * decrypted: docs/ROM_MAP.md. Its hashes are the reference for "verified". MAME sets of this
 * game are encrypted (NEO-SMA program, CMC42 sprites) and not supported yet.
 */
#include "neogeo.h"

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
};

const NgGame *const ng_game = &GAME;
