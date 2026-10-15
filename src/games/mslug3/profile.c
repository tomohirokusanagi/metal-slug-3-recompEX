/* Metal Slug 3: the frontend's game profile. It grows as the game's addresses are found and
 * verified against MAME (docs/PHASE4_PROFILE.md); the frontend only shows the options whose
 * addresses are here (menu.c). Addresses and hashes only, never game data.
 */
#include "profile.h"

static const int SOUND_COUNT = 0;

/* Code that must be identical to the GOG copy's for this profile to be used (profile.c). */
static const ProfileWindow WINDOWS[] = {
    {0x002830, 0x002850},     /* debug dips cleared on boot (0x283E) */
    {0x005E50, 0x0060CA},     /* developer pause: SELECT + D, frame advance (copy at $7002(a5)) */
    {0x006658, 0x0068F4},     /* "SET DEBUG DIP": names, item -> bit table (0x6866), toggle (0x68A2) */
    {0x015180, 0x0151A0},     /* developer mode check (0x1518A) */
    {0x036B7C, 0x036B84},     /* developer mode copied to 0x10F002 (0x36B7C) */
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
    .windows_sha256 = "633d32e0a4cb61683d5302b0aa6e2557662f3bd9ed65e01310dc0611a492a6d2",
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
};
