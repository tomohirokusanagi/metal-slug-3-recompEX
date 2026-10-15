/* Metal Slug 3: the frontend's game profile. It grows as the game's addresses are found and
 * verified against MAME (docs/PHASE4_PROFILE.md); the frontend only shows the options whose
 * addresses are here (menu.c). Addresses and hashes only, never game data.
 */
#include "profile.h"

static const int SOUND_COUNT = 0;

/* Code that must be identical to the GOG copy's for this profile to be used (profile.c). */
static const ProfileWindow WINDOWS[] = {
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
    .windows_sha256 = "d846f0196016c2a54696682f86f3e5766e2c792c4bcafb94a476dccb7e8e029c",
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
};
