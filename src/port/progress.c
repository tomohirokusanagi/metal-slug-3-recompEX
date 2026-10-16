/* Mission mode progress (progress.h). */
#include "progress.h"

#include <stdio.h>

#include "neogeo.h"
#include "profile.h"

static char file[1100];
static int unlocked = 1;
static int last = -1;                   /* the current mission seen at the previous frame */

int progress_supported(void) { return game_profile.mission_now && game_profile.missions > 1 && profile_supported(); }
int progress_unlocked(void) { return unlocked; }

void progress_load(const char *path)
{
    snprintf(file, sizeof file, "%s", path);
    FILE *f = fopen(file, "r");
    if (!f) return;
    int n;
    char line[128];
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "unlocked=%d", &n) == 1 && n >= 1 && n <= (int)game_profile.missions) unlocked = n;
    fclose(f);
}

static void save(void)
{
    FILE *f = file[0] ? fopen(file, "w") : NULL;
    if (!f) return;
    fprintf(f, "; %s (native port): mission mode progress.\n; unlocked: missions you can start at\n"
               "unlocked=%d\n", ng_game->title, unlocked);
    fclose(f);
}

int progress_frame(void)
{
    if (!progress_supported()) return 0;
    int now = ng.ram[game_profile.mission_now & 0xFFFF];
    int playing = ng.ram[0xFDB6] == 1 || ng.ram[0xFDB7] == 1;    /* BIOS player status */
    int was = last;
    last = now;
    /* The game's "next mission" step at the end of one (Metal Slug 3: 0xED704). The attract
       mode's demo uses its own values (8). */
    if (!playing || was < 0 || now != was + 1 || now >= (int)game_profile.missions) return 0;
    if (now + 1 <= unlocked) return 0;
    unlocked = now + 1;
    save();
    return unlocked;
}
