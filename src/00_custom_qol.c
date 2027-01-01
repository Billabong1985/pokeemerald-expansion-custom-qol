#include "global.h"
#include "00_custom_qol.h"
#include "event_data.h"
#include "field_message_box.h"
#include "field_move.h"
#include "item.h"
#include "main.h"
#include "menu.h"
#include "overworld.h"
#include "palette.h"
#include "party_menu.h"
#include "pokemon.h"
#include "script.h"
#include "script_menu.h"
#include "sound.h"
#include "task.h"
#include "text.h"
#include "text_window.h"
#include "window.h"
#include "constants/field_move.h"
#include "constants/items.h"
#include "constants/songs.h"

/* ========================================================================== *
 * Configuration & Static Data
 * ========================================================================== */

// Duration that the QoL status pop-up stays visible (90 frames = 1.5s at 60 FPS)
#define QOL_POPUP_DURATION_FRAMES 90

// Nature-changing mints added to the player's PC on a new game
static const u16 sStartingMints[] =
{
    ITEM_LONELY_MINT, ITEM_ADAMANT_MINT, ITEM_NAUGHTY_MINT, ITEM_BRAVE_MINT,
    ITEM_BOLD_MINT, ITEM_IMPISH_MINT, ITEM_LAX_MINT, ITEM_RELAXED_MINT,
    ITEM_MODEST_MINT, ITEM_MILD_MINT, ITEM_RASH_MINT, ITEM_QUIET_MINT,
    ITEM_CALM_MINT, ITEM_GENTLE_MINT, ITEM_CAREFUL_MINT, ITEM_SASSY_MINT,
    ITEM_TIMID_MINT, ITEM_HASTY_MINT, ITEM_JOLLY_MINT, ITEM_NAIVE_MINT,
    ITEM_SERIOUS_MINT,
};

// Maps each overworld field move enum to its corresponding HM item in the Bag
static const enum Item sFieldMoveHMItems[] =
{
    [FIELD_MOVE_CUT]        = ITEM_HM01,
    [FIELD_MOVE_FLASH]      = ITEM_HM05,
    [FIELD_MOVE_ROCK_SMASH] = ITEM_HM06,
    [FIELD_MOVE_STRENGTH]   = ITEM_HM04,
    [FIELD_MOVE_SURF]       = ITEM_HM03,
    [FIELD_MOVE_FLY]        = ITEM_HM02,
    [FIELD_MOVE_DIVE]       = ITEM_HM08,
    [FIELD_MOVE_WATERFALL]  = ITEM_HM07,
};

// Pop-up notification strings displayed when toggling QoL flags
static const u8 sText_AutoRunOn[]     = _("Auto-Run: ON");
static const u8 sText_AutoRunOff[]    = _("Auto-Run: OFF");
static const u8 sText_LevelCapOn[]    = _("Level Cap: ON");
static const u8 sText_LevelCapOff[]   = _("Level Cap: OFF");
static const u8 sText_EncountersOn[]  = _("Wild Encounters: ON");
static const u8 sText_EncountersOff[] = _("Wild Encounters: OFF");
static const u8 sText_TrainerSeeOn[]  = _("Trainer Aggro: ON");
static const u8 sText_TrainerSeeOff[] = _("Trainer Aggro: OFF");

// Base window template for the top-left QoL pop-up.
// `width` is overwritten dynamically at runtime based on the string width.
static const struct WindowTemplate sQoLPopupWindowTemplate =
{
    .bg = 0,
    .tilemapLeft = 1,
    .tilemapTop = 1,
    .width = 18,
    .height = 2,
    .paletteNum = 15,
    .baseBlock = 0x150,
};

/* ========================================================================== *
 * Input State Tracking
 * ========================================================================== */

// Track shoulder-button presses so standalone actions (L or R) only fire on
// release when they weren't already consumed by a combo (L+Start or L+R).
static bool8 sLButtonHeld = FALSE;
static bool8 sLComboTriggered = FALSE;
static bool8 sRButtonHeld = FALSE;
static bool8 sRComboTriggered = FALSE;

// Clears all tracked shoulder-button states (used when leaving normal overworld control)
static void CustomQoL_ResetInputState(void)
{
    sLButtonHeld = FALSE;
    sLComboTriggered = FALSE;
    sRButtonHeld = FALSE;
    sRComboTriggered = FALSE;
}

/* ========================================================================== *
 * New Game Initialization
 * ========================================================================== */

// Grants starter QoL items and enables default flags when beginning a new game
void CustomQoL_InitNewGame(void)
{
    // Stock the PC with Rare Candies and every nature mint
    AddPCItem(ITEM_RARE_CANDY, 999);
    for (u32 i = 0; i < ARRAY_COUNT(sStartingMints); i++)
        AddPCItem(sStartingMints[i], 99);

    // Add key QoL items directly to the Bag and enable default toggles
    AddBagItem(ITEM_EXP_SHARE, 1);
    AddBagItem(ITEM_LINKING_CORD, 1);
    FlagSet(FLAG_CUSTOM_EXP_SHARE);
    FlagSet(FLAG_SYS_B_DASH); // Unlock running immediately
}

/* ========================================================================== *
 * Overworld Hotkey Guards & Pop-up Window
 * ========================================================================== */

// Returns TRUE only when the player has free control in the overworld with no
// screen fade, active script, locked controls, or open message box.
static bool8 CustomQoL_CanRunOverworldHotkeys(void)
{
    if (gMain.callback2 != CB2_Overworld)
        return FALSE;
    if (gPaletteFade.active)
        return FALSE;
    if (ScriptContext_IsEnabled() || ArePlayerFieldControlsLocked())
        return FALSE;
    if (GetFieldMessageBoxMode() != FIELD_MESSAGE_BOX_HIDDEN)
        return FALSE;

    return TRUE;
}

// Per-frame task that closes and cleans up the QoL pop-up window when its
// timer expires or if the player enters a state where hotkeys aren't allowed.
static void Task_CloseCustomQoLMessage(u8 taskId)
{
    u8 windowId = gTasks[taskId].data[0];

    if (!CustomQoL_CanRunOverworldHotkeys() || --gTasks[taskId].data[1] <= 0)
    {
        ClearStdWindowAndFrameToTransparent(windowId, TRUE);
        RemoveWindow(windowId);
        DestroyTask(taskId);
    }
}

// Creates a dynamically sized, horizontally centered pop-up window in the
// top-left corner displaying `text` and plays the confirmation sound `songId`.
static void ShowCustomQoLPopup(const u8 *text, u16 songId)
{
    u8 taskId = FindTaskIdByFunc(Task_CloseCustomQoLMessage);
    u8 windowId;
    struct WindowTemplate template;
    s32 textWidthPx;
    s32 xOffset;
    u8 widthTiles;

    if (!CustomQoL_CanRunOverworldHotkeys())
        return;

    // If a pop-up is already open, close it cleanly before opening the new one
    if (taskId != TASK_NONE)
    {
        windowId = gTasks[taskId].data[0];
        ClearStdWindowAndFrameToTransparent(windowId, TRUE);
        RemoveWindow(windowId);
        DestroyTask(taskId);
    }

    // Measure the text in pixels and convert to the minimum number of 8px tiles
    // with 4px of padding, enforcing a minimum width of 4 tiles.
    textWidthPx = GetStringWidth(FONT_NORMAL, text, 0);
    widthTiles = ConvertPixelWidthToTileWidth(textWidthPx + 4);
    if (widthTiles < 4)
        widthTiles = 4;

    // Apply the computed width to a local copy of the template
    template = sQoLPopupWindowTemplate;
    template.width = widthTiles;

    // Center the text horizontally by splitting any leftover tile-rounding pixels evenly
    xOffset = (widthTiles * 8 - textWidthPx) / 2;

    // Render the window frame and text, then push it to VRAM
    PlaySE(songId);
    windowId = AddWindow(&template);
    DrawStdWindowFrame(windowId, FALSE);
    AddTextPrinterParameterized(windowId, FONT_NORMAL, text, xOffset, 1, TEXT_SKIP_DRAW, NULL);
    CopyWindowToVram(windowId, COPYWIN_FULL);

    // Schedule the auto-close task (data[0] = windowId, data[1] = remaining frames)
    taskId = CreateTask(Task_CloseCustomQoLMessage, 0);
    gTasks[taskId].data[0] = windowId;
    gTasks[taskId].data[1] = QOL_POPUP_DURATION_FRAMES;
}

/* ========================================================================== *
 * Overworld Input Interception & Hotkeys
 * ========================================================================== */

// Prevents the Start Menu from opening when the player presses Start while
// holding L, reserving L+Start for the Level Cap toggle.
bool32 CustomQoL_ShouldBlockStartMenu(u16 newKeys, u16 heldKeys)
{
    if (!CustomQoL_CanRunOverworldHotkeys())
        return FALSE;

    return ((heldKeys & L_BUTTON) != 0) && ((newKeys & START_BUTTON) != 0);
}

// Processes custom overworld button toggles:
//   - L + Start : Toggle Level Cap (FLAG_CUSTOM_LEVEL_CAP)
//   - L + R     : Toggle Trainer Sight (FLAG_CUSTOM_NO_TRAINER_SEE)
//   - L release : Toggle Auto-Run (FLAG_CUSTOM_AUTO_RUN, if Running Shoes unlocked)
//   - R release : Toggle Wild Encounters (FLAG_CUSTOM_NO_ENCOUNTERS)
void CustomQoL_HandleOverworldInput(u16 newKeys, u16 heldKeys)
{
    if (!CustomQoL_CanRunOverworldHotkeys())
    {
        CustomQoL_ResetInputState();
        return;
    }

    // Combo 1: Hold L and press Start -> Toggle Level Cap
    if ((heldKeys & L_BUTTON) && (newKeys & START_BUTTON))
    {
        sLComboTriggered = TRUE;
        sRComboTriggered = TRUE;
        FlagToggle(FLAG_CUSTOM_LEVEL_CAP);
        if (FlagGet(FLAG_CUSTOM_LEVEL_CAP))
            ShowCustomQoLPopup(sText_LevelCapOn, SE_PC_ON);
        else
            ShowCustomQoLPopup(sText_LevelCapOff, SE_PC_OFF);
        return;
    }

    // Combo 2: L + R pressed in either order -> Toggle Trainer Sight
    if (((heldKeys & (L_BUTTON | R_BUTTON)) == (L_BUTTON | R_BUTTON))
        && (newKeys & (L_BUTTON | R_BUTTON)))
    {
        sLComboTriggered = TRUE;
        sRComboTriggered = TRUE;
        FlagToggle(FLAG_CUSTOM_NO_TRAINER_SEE);
        if (!FlagGet(FLAG_CUSTOM_NO_TRAINER_SEE))
            ShowCustomQoLPopup(sText_TrainerSeeOn, SE_PC_ON);
        else
            ShowCustomQoLPopup(sText_TrainerSeeOff, SE_PC_OFF);
        return;
    }

    // Record L press; only clear combo flag if Start isn't already held
    if (newKeys & L_BUTTON)
    {
        sLButtonHeld = TRUE;
        if (!(heldKeys & START_BUTTON))
            sLComboTriggered = FALSE;
    }

    // Record R press; immediately mark as combo if L or Start is already held
    if (newKeys & R_BUTTON)
    {
        sRButtonHeld = TRUE;
        sRComboTriggered = ((heldKeys & (L_BUTTON | START_BUTTON)) != 0);
    }

    // Cancel standalone R action if L or Start is pressed while R is held
    if (sRButtonHeld && (heldKeys & (L_BUTTON | START_BUTTON)))
        sRComboTriggered = TRUE;

    // Standalone L release -> Toggle Auto-Run (only if no combo used L)
    if (sLButtonHeld && !(heldKeys & L_BUTTON))
    {
        sLButtonHeld = FALSE;
        if (!sLComboTriggered && FlagGet(FLAG_SYS_B_DASH))
        {
            FlagToggle(FLAG_CUSTOM_AUTO_RUN);
            if (FlagGet(FLAG_CUSTOM_AUTO_RUN))
                ShowCustomQoLPopup(sText_AutoRunOn, SE_SELECT);
            else
                ShowCustomQoLPopup(sText_AutoRunOff, SE_SELECT);
        }
        sLComboTriggered = FALSE;
    }

    // Standalone R release -> Toggle Wild Encounters (only if no combo used R)
    if (sRButtonHeld && !(heldKeys & R_BUTTON))
    {
        sRButtonHeld = FALSE;
        if (!sRComboTriggered)
        {
            FlagToggle(FLAG_CUSTOM_NO_ENCOUNTERS);
            if (!FlagGet(FLAG_CUSTOM_NO_ENCOUNTERS))
                ShowCustomQoLPopup(sText_EncountersOn, SE_PC_ON);
            else
                ShowCustomQoLPopup(sText_EncountersOff, SE_PC_OFF);
        }
        sRComboTriggered = FALSE;
    }
}

/* ========================================================================== *
 * Feature Queries (Auto-Run, Field Moves, Level Cap)
 * ========================================================================== */

// Inverts B-button behavior when Auto-Run is enabled (hold B to walk, release to run)
bool32 CustomQoL_IsAutoRunning(u16 heldKeys)
{
    return ((heldKeys & B_BUTTON) != 0) != FlagGet(FLAG_CUSTOM_AUTO_RUN);
}

// Allows a Pokémon to use an HM field move if it either knows the move already,
// OR the player owns the corresponding HM and the species is able to learn it.
bool32 CustomQoL_CanMonUseFieldMove(struct Pokemon *mon, enum FieldMove fieldMove)
{
    enum Species species = GetMonData(mon, MON_DATA_SPECIES);
    enum Move move = FieldMove_GetMoveId(fieldMove);

    if (species == SPECIES_NONE || GetMonData(mon, MON_DATA_IS_EGG))
        return FALSE;

    // Standard case: the Pokémon already knows the move
    if (MonKnowsMove(mon, move))
        return TRUE;

    // QoL case: HM item is in the Bag and the species is compatible with it
    return fieldMove < ARRAY_COUNT(sFieldMoveHMItems)
    && CheckBagHasItem(sFieldMoveHMItems[fieldMove], 1)
    && CanLearnTeachableMove(species, move);
}

// Controls which HM field moves appear in the Party Menu.
// Only checks moveSlot 0 so each eligible move is listed once, and restricts
// the menu to Fly and Flash since all other HMs trigger automatically in the overworld.
bool32 CustomQoL_CanMonUseFieldMoveInSlot(struct Pokemon *mon, enum FieldMove fieldMove, u8 moveSlot)
{
    if (moveSlot != 0)
        return FALSE;

    if (fieldMove != FIELD_MOVE_FLY && fieldMove != FIELD_MOVE_FLASH)
        return FALSE;

    return CustomQoL_CanMonUseFieldMove(mon, fieldMove);
}

// Returns TRUE if the custom Level Cap flag is currently active
bool32 CustomQoL_IsLevelCapEnabled(void)
{
    return FlagGet(FLAG_CUSTOM_LEVEL_CAP);
}
