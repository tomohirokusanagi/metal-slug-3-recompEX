# Quality-of-life features (after Phase 5)

Asked for by the user. All of them live in the frontend (`src/port`): the emulated game is not
changed, so every run against MAME still passes.

| Feature | Where | How it works |
|---|---|---|
| Pause when inactive | Settings > Game | The window losing focus (Alt+Tab, the Windows key) stops the emulation and the audio until it comes back (`focus_pause`, on by default) |
| Fast forward | Tab, or the gamepad's right trigger | Held: 4 frames per refresh, silent; not in Arcade mode |
| High resolutions | Settings > Video | "Integer scale": the image at a whole multiple of 224 lines (sharp on 4K / 8K); the sharp filter's intermediate texture goes up to 24x (8K); "Window size" up to the largest that fits the monitor (16x at most) |
| Continue | Start screen | Quitting with a game in progress (not the start screen, not Arcade mode) saves `resume.bin`; the start screen then offers "Continue" |
| Arcade mode | Start screen | A whole game without saving or loading, cheats, debug options, slowdown changes or fast-forward. Continues chosen before starting (0, 3, 5 or infinite): the first coin is the frontend's, each coin after it is a continue; without continues left the coin slot is closed. At the game over (BIOS player status 3: 1 playing, 2 continue countdown) a page shows player 1's score (`score_p1`, 8 BCD digits at `0x10ED18`), the time played and the continues used |
| Mission mode | Start screen | Missions 1-5; each one unlocks when the previous one is completed in any mode (the game's current mission, `mission_now` = `0x10040C`, goes from n to n + 1 while a player plays: the next-mission step `0xED70C`). Progress in `progress.ini`. A new game starts at the chosen mission through the start mission mechanism verified in Phase 4 (`cheats_start_mission_once`) and then goes on to the next missions |
| Fast boot | Settings > Game | On power-on and reset the BIOS boot (its green screen) runs unseen, silent and with no inputs, 120 frames per refresh, up to the game's first image (`boot_frames` in the profile: Metal Slug 3 frame 665, after the boot screen twice with a watchdog reset between them; Metal Slug X frame 304). The same frames as always, only not shown: the machine's state afterwards is the same as MAME's. A loaded state or "Continue" ends it. On by default (`fast_boot`) |

Other changes:

- **"Play" after a reset** waits until the game is up (900 frames from power-on): a coin during
  the boot was ignored.
- **Tests:** `mslug3_progress_unlocks` (the user's recording unlocks Mission 2 at frame 15407 and
  Mission 3 at 58916, when the game moves on). Window checks (`PD_WINDOW_TEST`): `arcade`,
  `missions`, `results`, `video`, `resume`, `missionN` and `arcaderun` (Arcade mode with no
  continues and no inputs, up to its results page: game over after 15 minutes, score 0).

## Planned (asked about, not started)

Each one only when the user approves it.

- **Boss health bar** (optional): the frontend draws it from each boss's life in RAM (read only,
  the game is not changed). Needs each boss's object type and life field; recordings that reach
  every boss.
- **Boss Rush:** recommended with internal states generated on first use from a recording that
  reaches every boss (only inputs in the repo), carrying score, lives and weapon across; "boss
  defeated" comes from the health bar's work. The alternative, jumping with the game's own
  mission mechanism, needs each level's script.
- Records (best score and time per mode), low resolutions for CRTs, Discord Rich Presence (needs a
  Discord Application ID from the user), rewind, run-ahead, CRT shaders.
