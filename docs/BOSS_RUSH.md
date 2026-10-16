# Boss health bar and Boss Rush

Asked for by the user as quality-of-life features (`docs/QOL_FEATURES.md`, "Planned"). Worked in
stages, each one closed with a report:

| Stage | Content | Status |
|---|---|---|
| 0 | How to reach every boss without playing the whole game | **Closed** (2026-10-16) |
| 1 | Identify the bosses (object type, life, death) | |
| 2 | Boss health bar (optional overlay, reads RAM only) | |
| 3 | Boss Rush (internal start points, carried score / lives / weapon, summary, record) | |

## Stage 0: the developer stage select

The developer menu (developer mode, SELECT + D twice; `docs/PHASE4_PROFILE.md`) has a stage select
(ステージ セレクト, third option). It does not only pick a mission: it lists, per mission, the
sections the developers used for testing, boss sections included. **No recording is needed to
reach the bosses.**

### The table

In the program (byte-swapped P1, CPU addresses), from `0xEC240`: five groups, one per mission,
each a list of records ended by a zero word (two zero words between groups):

`[length: word, bytes after it] [2 bytes] [routine: long] [data: long] [0x0000] [area: word]
[start X: word] [...] [name: text with \ch / \ck (hiragana / katakana) switches, 0-terminated]`

- Records of the same section that differ only in the start X are the "from the middle" variants
  (Mission 3: `3-1 チテイ` at 0, `トチュウカラ` at `0x0840`, `トチュウカラ2` at `0x12C0`): the
  word after the area is the starting scroll position.
- The menu shows one row per mission (1-5) plus MISSION ALL OVER and the demos; left / right picks
  the row's record, A starts it.

### The bosses (verified in the port: select, walk right invincible, screenshots)

| Mission | Row record | Name in the table | What loads |
|---|---|---|---|
| 1 | 5 | `1-1 デバッグ フネ ノ テマエ` (debug: in front of the ship), area `0x0E00`, X `0x0800` | the ship, the giant hermit crab boss |
| 2 | 8 | `デバッグ 2ボス` (debug: boss 2), area `0x0E10`, X `0x1310` | the boss arena |
| 3 | 4 | `1-4 ボス メン` (boss section), area `0x0E28` | the giant robot boss |
| 4 | 3 / 17 | `1-3 ボス メン (オチテクル / ノボッテクル)` (falls / climbs), area `0x0E40` | the stone head boss (the two routes) |
| 5 | 10 | `1-9 フェイク ラスボス` (fake last boss), area `0x0EA0` | the fake final boss |
| 5 | 15 | `1-D ルーツマーズ セン` (Rootmars battle), area `0x0EB0` | the final boss |

Script: `analysis\boss_rush\stage0` (outside the repo): `PD_DEVMODE=1 PD_DIPS=8000
PD_CHEAT=3300,devmenu,0,0` and an input script (down per mission row, right per record, A).
Stage 1 will replace the menu with the variables it sets, so Boss Rush does not need the
developer mode.
