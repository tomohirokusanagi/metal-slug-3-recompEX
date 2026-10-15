/* Game profile for the frontend: the per-game data the cheats, the debug options, the red blood
 * option, the title logo and the sound menu rely on (addresses in the game's program and RAM,
 * sound names). Each executable links its game's profile (src/games/<id>_profile.c), which
 * defines `game_profile`. A game without a profile (n_windows == 0) has those options off.
 */
#ifndef PROFILE_H
#define PROFILE_H

#include <stdint.h>

typedef struct { uint32_t first, last; } ProfileWindow;
typedef struct { int type; const char *name; } CheatVehicle;

/* Sound driver commands: driver mode (00 music, 10 effects, 11 voices), command, duration in
 * tenths of a second (0xFFFF = looping) and name. */
typedef struct {
    uint8_t mode, command;
    uint16_t tenths;
    const char *name;
} Sound;

/* Debug dips (bits of the word at dips_word) behind the frontend's switches; 0 = the game has
   none. The names are the developers' own "SET DEBUG DIP" menu, in the game's program. */
typedef struct {
    uint16_t invincible, infinite_bombs, infinite_ammo, d_kills_all;
    uint16_t boxes, info, ground, cpu_meter, pa_point, pause_anytime;
} ProfileDips;

typedef struct {
    const char *title;                  /* start menu title, uppercase */
    const char *subtitle;
    /* Program windows (68000 view) that must match `windows_sha256` for the addresses below to
       be used: one SHA-256 over all of them, in order. */
    const ProfileWindow *windows;
    int n_windows;
    const char *windows_sha256;
    const CheatVehicle *vehicles;       /* object types that the vehicle cheat spawns */
    int n_vehicles;
    const Sound *sounds;                /* built-in sound names */
    const int *n_sounds;
    /* Addresses and values (see the game's profile file for what each one is). */
    uint32_t wait_start;
    uint32_t wait_end;
    uint32_t ram_frames_per_tick;
    uint32_t dips_word;
    uint32_t devmode_word;
    uint32_t devmode_copy_word;
    uint32_t game_state;
    uint32_t game_state_playing;
    uint32_t player_table;
    uint32_t player1_object;
    uint32_t player2_object;
    uint32_t object_character;
    uint32_t object_form;
    uint32_t fat_food;
    uint32_t stage_word;
    uint32_t fat_check_first;
    uint32_t fat_check_last;
    uint32_t fat_stage;
    uint32_t spawn_routine;
    uint32_t spawn_parent;
    uint32_t spawn_x;
    uint32_t spawn_y;
    uint32_t player1_soldier;
    uint32_t player2_soldier;
    uint32_t player1_lives;
    uint32_t player2_lives;
    uint32_t rom_weapon_subtype;
    uint32_t rom_weapon_ammo;
    uint32_t rom_weapon_flag;
    uint32_t blood_word;
    uint32_t blood_mask;
    uint32_t logo_first;
    uint32_t logo_last;
    uint32_t logo_tm;
    uint32_t logo_tm_tile;
    uint32_t logo_max_frames;
    /* Start mission: the game keeps the mission and the section to start at in two bytes
       (start_mission, start_mission + 1); a new game sets both to 0 and loads the mission a moment
       later. missions = 0: not supported. */
    uint32_t start_mission;
    uint32_t missions;
    ProfileDips dips;
} GameProfile;

extern const GameProfile game_profile;

/* profile.c: 1 if the loaded program has the reference copy's code in every profile window
 * (the cheats, debug options and red blood are only offered then). */
int profile_supported(void);

#endif
