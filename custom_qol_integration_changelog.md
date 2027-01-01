# Upstream Source Changelog (Custom QoL Hooks & Config Edits)

Excludes `README.md`, `include/00_custom_qol.h`, and `src/00_custom_qol.c`. Derived from `upstream_hooks.patch` (`upstream/master..master`), with Debug-menu context for the no-collision and no-catching flag aliases.

## Summary Table

| File | `#include` Added | Primary Changes |
| :--- | :--- | :--- |
| `include/config/battle.h` | No | Always show move effectiveness (`SHOW_EFFECTIVENESS_ALWAYS`) |
| `include/config/caps.h` | No | Hard flag-based level cap + Rare Candy cap |
| `include/config/debug.h` | No | Enable overworld Debug menu (`R + START`) |
| `include/config/item.h` | `"00_custom_qol.h"` | Bag evo items, reusable TMs, Exp. Share flag hook |
| `include/config/overworld.h` | `"../00_custom_qol.h"` | Followers enabled; Debug-menu flag hooks for trainer see & collision |
| `include/config/pokemon.h` | No | Allow forgetting HMs |
| `include/config/summary_screen.h` | No | IV/EV cycling, tileset, and numeric IV values |
| `include/config/wild_encounter.h` | `"00_custom_qol.h"` | Debug-menu flag hooks for no encounters & no catching |
| `src/caps.c` | `"00_custom_qol.h"` | Guard `GetCurrentLevelCap` with `CustomQoL_IsLevelCapEnabled` |
| `src/data/items.h` | No | Move Linking Cord to Key Items pocket (`importance = 1`) |
| `src/field_control_avatar.c` | `"00_custom_qol.h"` | Hook overworld hotkey handler & Start Menu blocker |
| `src/field_player_avatar.c` | `"00_custom_qol.h"` | Hook Auto-Run & HM-less Surf check |
| `src/new_game.c` | `"00_custom_qol.h"` | Hook `CustomQoL_InitNewGame` in `NewGameInitData` |
| `src/party_menu.c` | `"00_custom_qol.h"` | Hook `CustomQoL_CanMonUseFieldMoveInSlot` for HM menu filtering |
| `src/scrcmd.c` | `"00_custom_qol.h"` | Hook `CustomQoL_CanMonUseFieldMove` in `ScrCmd_checkfieldmove` |

---

## Config & Data Files

* **`include/config/battle.h`**
  * `B_SHOW_EFFECTIVENESS`: `SHOW_EFFECTIVENESS_SEEN` -> `SHOW_EFFECTIVENESS_ALWAYS`
* **`include/config/caps.h`**
  * `B_EXP_CAP_TYPE`: `EXP_CAP_NONE` -> `EXP_CAP_HARD`
  * `B_LEVEL_CAP_TYPE`: `LEVEL_CAP_NONE` -> `LEVEL_CAP_FLAG_LIST`
  * `B_RARE_CANDY_CAP`: `FALSE` -> `TRUE`
* **`include/config/debug.h`**
  * `DEBUG_OVERWORLD_MENU`: `DISABLED_ON_RELEASE` -> `TRUE`
  * `DEBUG_OVERWORLD_IN_MENU`: `FALSE` -> `DISABLED_ON_RELEASE`
* **`include/config/item.h`**
  * Added `#include "00_custom_qol.h"`
  * `I_USE_EVO_HELD_ITEMS_FROM_BAG`: `FALSE` -> `TRUE`
  * `I_REUSABLE_TMS`: `FALSE` -> `TRUE`
  * `I_EXP_SHARE_FLAG`: `0` -> `FLAG_CUSTOM_EXP_SHARE`
  * `I_EXP_SHARE_ITEM`: `GEN_5` -> `GEN_LATEST`
* **`include/config/overworld.h`**
  * Added `#include "../00_custom_qol.h"`
  * `OW_FOLLOWERS_ENABLED`: `FALSE` -> `TRUE`
  * `OW_FLAG_NO_TRAINER_SEE`: `0` -> `FLAG_CUSTOM_NO_TRAINER_SEE`
  * `OW_FLAG_NO_COLLISION`: `0` -> `FLAG_CUSTOM_NO_COLLISION` (wires collision bypass to the Debug menu toggle; no standalone L/R/Start hotkey)
* **`include/config/pokemon.h`**
  * `P_CAN_FORGET_HIDDEN_MOVE`: `FALSE` -> `TRUE`
* **`include/config/summary_screen.h`**
  * `P_SUMMARY_SCREEN_IV_EV_INFO`: `FALSE` -> `TRUE`
  * `P_SUMMARY_SCREEN_IV_EV_TILESET`: `FALSE` -> `TRUE`
  * `P_SUMMARY_SCREEN_IV_EV_VALUES`: `FALSE` -> `TRUE`
* **`include/config/wild_encounter.h`**
  * Added `#include "00_custom_qol.h"`
  * `WE_FLAG_NO_ENCOUNTER`: `0` -> `FLAG_CUSTOM_NO_ENCOUNTERS`
  * `WE_FLAG_NO_CATCHING`: `0` -> `FLAG_CUSTOM_NO_CATCHING` (wires capture disabling to the Debug menu toggle; no standalone L/R/Start hotkey)
* **`src/data/items.h`**
  * `gItemsInfo` (Linking Cord): added `.importance = 1` and changed `.pocket` from `POCKET_ITEMS` to `POCKET_KEY_ITEMS`

## Source Hook Sites

* **`src/caps.c`**
  * Added `#include "00_custom_qol.h"`
  * `GetCurrentLevelCap`: returns `MAX_LEVEL` early if `!CustomQoL_IsLevelCapEnabled()`
* **`src/field_control_avatar.c`**
  * Added `#include "00_custom_qol.h"`
  * `FieldGetPlayerInput`: calls `CustomQoL_HandleOverworldInput(newKeys, heldKeys)` during normal input polling
  * `ProcessPlayerFieldInput`: guards `ShowStartMenu()` with `if (CustomQoL_ShouldBlockStartMenu(gMain.newKeys, gMain.heldKeys)) return FALSE;` (includes the L + Start Level Cap hotkey because the Debug menu lacks a native level-cap entry)
* **`src/field_player_avatar.c`**
  * Added `#include "00_custom_qol.h"`
  * `PlayerNotOnBikeMoving`: replaced `(heldKeys & B_BUTTON)` with `CustomQoL_IsAutoRunning(heldKeys)`
  * `PartyHasMonWithSurf`: replaced `MonKnowsMove(..., MOVE_SURF)` with `CustomQoL_CanMonUseFieldMove(..., FIELD_MOVE_SURF)`
* **`src/new_game.c`**
  * Added `#include "00_custom_qol.h"`
  * `NewGameInitData`: calls `CustomQoL_InitNewGame()`
* **`src/party_menu.c`**
  * Added `#include "00_custom_qol.h"`
  * `SetPartyMonFieldSelectionActions`: replaced direct move-slot equality check with `CustomQoL_CanMonUseFieldMoveInSlot(&mons[slotId], j, i)` and removed the `break;`
* **`src/scrcmd.c`**
  * Added `#include "00_custom_qol.h"`
  * `ScrCmd_checkfieldmove`: replaced egg + `MonKnowsMove` check with `CustomQoL_CanMonUseFieldMove(&gParties[B_TRAINER_PLAYER][i], fieldMove)`
