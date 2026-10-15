/* Metal Slug 3: the frontend's game profile. It grows as the game's addresses are found and
 * verified against MAME (docs/PHASE4_PROFILE.md); the frontend only shows the options whose
 * addresses are here (menu.c). Addresses and hashes only, never game data.
 */
#include "profile.h"

static const int SOUND_COUNT = 0;

/* Weapons 0x00-0x11: the records at 0x21C2E (weapon, class, sub-type, -, initial ammo, ammo per
   extra pickup, announcer voice). 2-11 have Metal Slug X's structure (7-11, the big ones, share the
   class and voice of 2-6); 12-15 identified by their shots like the rest (13 by elimination);
   16 and 17 fire without using ammo: not a soldier's weapon as far as we know. */
static const char *const WEAPONS[] = {
    "Pistol", "Big blast (unused?)", "Shotgun", "Rocket Launcher", "Flame Shot",
    "Heavy Machine Gun", "Laser Shot", "Big Shotgun", "Big Rocket Launcher", "Big Flame Shot",
    "Big Heavy Machine Gun", "Big Laser Shot", "Enemy Chaser", "Iron Lizard", "Drop Shot",
    "Super Grenade", "Weapon 16 (unknown)", "Weapon 17 (unknown)",
};

/* Code that must be identical to the GOG copy's for this profile to be used (profile.c). */
static const ProfileWindow WINDOWS[] = {
    {0x002830, 0x002850},     /* debug dips cleared on boot (0x283E) */
    {0x005E50, 0x0060CA},     /* developer pause: SELECT + D, frame advance (copy at $7002(a5)) */
    {0x006658, 0x0068F4},     /* "SET DEBUG DIP": names, item -> bit table (0x6866), toggle (0x68A2) */
    {0x015180, 0x0151A0},     /* developer mode check (0x1518A) */
    {0x036B7C, 0x036B84},     /* developer mode copied to 0x10F002 (0x36B7C) */
    {0x021C2E, 0x021E06},     /* weapon records (10 bytes) and the pickup routine (0x21D68-0x21E02) */
    {0x021E44, 0x021E5C},     /* player tables: 0x10EAF0, 0x10EAFE */
    {0x0432EC, 0x0433E0},     /* status object: character $7E, lives $7F (from the BIOS lives option) */
    {0x0ECEA8, 0x0ECEC2},     /* new game: start mission set to 0 (0xECEBE -> 0xED9F4) */
    {0x0ED10C, 0x0ED130},     /* mission controller: loads the mission to start at (0xED116) */
    {0x0ED2D8, 0x0ED2E4},     /* section byte set to 0xFF once the mission runs (0xED2DE) */
    {0x0ED704, 0x0ED71E},     /* next mission at the end of one (0xED70C) */
    {0x0ED9F4, 0x0EDA0A},     /* the start mission setter (memory card continue: 0x87FE) */
};

const GameProfile game_profile = {
    .title = "METAL SLUG 3",
    .subtitle = "",
    .windows = WINDOWS,
    .n_windows = (int)(sizeof WINDOWS / sizeof WINDOWS[0]),
    .windows_sha256 = "b62fd5428ecdf55f201d32be32ba3a943ce07a1f13eaa0dfeeb9cbfd66897952",
    .vehicles = NULL,
    .n_vehicles = 0,
    .sounds = NULL,
    .n_sounds = &SOUND_COUNT,

    /* Mission and section to start at: 0x10ED7A / 0x10ED7B ($6D7A(a5), a5 = 0x108000). A new
     * game sets both to 0 (0xECEA8); the mission controller (object at 0x10039C) loads them at
     * 0xED116 a few seconds later, after the soldier select. The memory card continue sets the
     * saved mission through the same setter (0xED9F4). Missions 0-4 (5 and up: demo scenes). */
    .start_mission = 0x10ED7Au,
    .missions = 5,

    /* Debug dips (word 0x10F000): only with the BIOS development mode (0x10FE80); the game copies
     * the mode to 0x10F002 ($7002(a5), 0x36B7C) and its pause code checks the copy. Forced for the
     * cartridge's reads, as in Metal Slug X. */
    .dips_word = 0x10F000,
    .devmode_word = 0x10FE80,
    .devmode_copy_word = 0x10F002,
    /* Bits from the developers' "SET DEBUG DIP" menu (names 0x6658-0x67AF, bit table 0x6866). The
     * same as Metal Slug X except: 0x0400 is "WARN PALETTE OVER" (Metal Slug X: CPU meter), and
     * 0x0080 VIEW PUSH RECT, 0x0040 "PAUSE" text off and 0x0020 BGM OFF are new. */
    .dips = {
        .invincible = 0x8000,              /* MUTEKI */
        .infinite_bombs = 0x0004,          /* unlimited grenades */
        .infinite_ammo = 0x0008,           /* unlimited POW gun */
        .d_kills_all = 0x0001,             /* D button: every enemy dies */
        .boxes = 0x2000 | 0x4000 | 0x0080, /* VIEW ATTACK / BODY / PUSH RECT */
        .info = 0x0100,                    /* VIEW INFOMATION */
        .ground = 0x0800 | 0x1000,         /* VIEW GEO SCROLL A / B */
        .pa_point = 0x0002,                /* VIEW PA POINT */
        .pause_anytime = 0x0200,           /* ITSUDEMO PAUSE */
    },

    /* Players. Tables 0x10EAF0 / 0x10EAFE ($6AF0(a5), 0x21E44), a block of 0xE bytes per player:
     * +1 shot counter, +2 sub-type, +3 weapon, +4 grenade type, +5 bombs, +0xA ammo (word,
     * 0xFFFF = infinite). Player objects 0x1004FC / 0x1005AC ($80: their table, $6C: player).
     * Status objects 0x10023C / 0x1002EC: $7E character (internal: Marco 0, Tarma 1, Eri 2,
     * Fio 3; the next life takes it, 0x433C2), $7F lives. In game: BIOS player status 1 and the
     * player object pointing to its table. */
    .player_table = 0x10EAF0u,
    .table_stride_byte = 0xE,
    .table_stride_word = 0xE,
    .table_shots = 1,
    .table_subtype = 2,
    .table_weapon = 3,
    .table_bombs = 5,
    .table_ammo = 0xA,
    .player1_object = 0x1004FCu,
    .player2_object = 0x1005ACu,
    .object_table_ptr = 0x80,
    .player1_soldier = 0x1002BAu,
    .player2_soldier = 0x10036Au,
    .soldier_internal = 1,
    .player1_lives = 0x1002BBu,
    .player2_lives = 0x10036Bu,
    /* The pickup routine (0x21DC8) writes the weapon, the record's sub-type, clears the shot
     * counter and the player object's +0x94, and sets the record's initial ammo. */
    .weapons = sizeof WEAPONS / sizeof WEAPONS[0],
    .weapon_names = WEAPONS,
    .rom_weapon_subtype = 0x21C30u,
    .rom_weapon_subtype_stride = 10,
    .rom_weapon_ammo = 0x21C32u,
    .rom_weapon_ammo_stride = 10,
};
