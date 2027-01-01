#ifndef GUARD_CUSTOM_QOL_H
#define GUARD_CUSTOM_QOL_H

/* ========================================================================== *
 * Custom QoL Flag Aliases
 *
 * Maps named quality-of-life feature toggles onto unused save-flag slots in
 * the pokeemerald-expansion flag table so state persists across saves while
 * keeping upstream constants/flags.h edits minimal.
 * ========================================================================== */

#define FLAG_CUSTOM_EXP_SHARE       FLAG_UNUSED_0x4A7 // Enables party-wide / custom Exp Share behavior
#define FLAG_CUSTOM_AUTO_RUN        FLAG_UNUSED_0x4A8 // Inverts B-button running so players run by default
#define FLAG_CUSTOM_NO_ENCOUNTERS   FLAG_UNUSED_0x4A9 // Suppresses wild Pokémon encounters when set
#define FLAG_CUSTOM_LEVEL_CAP       FLAG_UNUSED_0x4AA // Activates the custom level cap check when set
#define FLAG_CUSTOM_NO_COLLISION    FLAG_UNUSED_0x4AB // Reserved flag alias for disabling collision checks
#define FLAG_CUSTOM_NO_TRAINER_SEE  FLAG_UNUSED_0x4AC // Prevents trainers from spotting/initiating battles when set
#define FLAG_CUSTOM_NO_CATCHING     FLAG_UNUSED_0x4AD // Reserved flag alias for disabling Pokémon capture

/* Guard declarations that depend on global typedefs (u16, bool32, etc.) and
 * field-move enums so headers included before global.h still parse cleanly. */
#ifdef GUARD_GLOBAL_H
#include "constants/field_move.h"

struct Pokemon; // Forward declaration to avoid pulling full party/species headers into every caller

/* ========================================================================== *
 * Custom QoL Public API
 * ========================================================================== */

// Seeds new saves with starter QoL items (Rare Candies, mints, Exp Share,
// Linking Cord) and enables default flags such as running shoes.
void CustomQoL_InitNewGame(void);

// Polls overworld shoulder/Start combos (L+Start, L+R, L release, R release)
// and toggles the corresponding QoL flags with pop-up feedback.
void CustomQoL_HandleOverworldInput(u16 newKeys, u16 heldKeys);

// Returns whether the player should currently run, combining B-button input
// with the FLAG_CUSTOM_AUTO_RUN inversion state.
bool32 CustomQoL_IsAutoRunning(u16 heldKeys);

// Checks if `mon` can execute `fieldMove` in the overworld either by knowing
// the move or by having a compatible HM in the Bag.
bool32 CustomQoL_CanMonUseFieldMove(struct Pokemon *mon, enum FieldMove fieldMove);

// Filters which HM options appear in the Party Menu for `moveSlot` (restricting
// to slot 0 and Fly/Flash while other HMs trigger automatically).
bool32 CustomQoL_CanMonUseFieldMoveInSlot(struct Pokemon *mon, enum FieldMove fieldMove, u8 moveSlot);

// Convenience reader returning the current state of FLAG_CUSTOM_LEVEL_CAP.
bool32 CustomQoL_IsLevelCapEnabled(void);

// Blocks the Start Menu from opening on L+Start so the combo can be reserved
// for toggling the level cap without accidental menu flicker.
bool32 CustomQoL_ShouldBlockStartMenu(u16 newKeys, u16 heldKeys);
#endif // GUARD_GLOBAL_H

#endif // GUARD_CUSTOM_QOL_H
