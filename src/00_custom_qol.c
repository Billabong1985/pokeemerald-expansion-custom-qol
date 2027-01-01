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

#define QOL_POPUP_DURATION_FRAMES 90 // 90 frames = 1.5 seconds at 60 FPS

static const u16 sStartingMints[] =
{
    ITEM_LONELY_MINT, ITEM_ADAMANT_MINT, ITEM_NAUGHTY_MINT, ITEM_BRAVE_MINT,
    ITEM_BOLD_MINT, ITEM_IMPISH_MINT, ITEM_LAX_MINT, ITEM_RELAXED_MINT,
    ITEM_MODEST_MINT, ITEM_MILD_MINT, ITEM_RASH_MINT, ITEM_QUIET_MINT,
    ITEM_CALM_MINT, ITEM_GENTLE_MINT, ITEM_CAREFUL_MINT, ITEM_SASSY_MINT,
    ITEM_TIMID_MINT, ITEM_HASTY_MINT, ITEM_JOLLY_MINT, ITEM_NAIVE_MINT,
    ITEM_SERIOUS_MINT,
};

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

static const u8 sText_AutoRunOn[]     = _("Auto-Run: ON");
static const u8 sText_AutoRunOff[]    = _("Auto-Run: OFF");
static const u8 sText_LevelCapOn[]    = _("Level Cap: ON");
static const u8 sText_LevelCapOff[]   = _("Level Cap: OFF");
static const u8 sText_EncountersOn[]  = _("Encounters: ON");
static const u8 sText_EncountersOff[] = _("Encounters: OFF");
static const u8 sText_TrainerSeeOn[]  = _("Trainer See: ON");
static const u8 sText_TrainerSeeOff[] = _("Trainer See: OFF");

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

static bool8 sLButtonHeld = FALSE;
static bool8 sLComboTriggered = FALSE;
static bool8 sRButtonHeld = FALSE;
static bool8 sRComboTriggered = FALSE;

static void CustomQoL_ResetInputState(void)
{
    sLButtonHeld = FALSE;
    sLComboTriggered = FALSE;
    sRButtonHeld = FALSE;
    sRComboTriggered = FALSE;
}

void CustomQoL_InitNewGame(void)
{
    AddPCItem(ITEM_RARE_CANDY, 999);
    for (u32 i = 0; i < ARRAY_COUNT(sStartingMints); i++)
        AddPCItem(sStartingMints[i], 99);

    AddBagItem(ITEM_EXP_SHARE, 1);
    AddBagItem(ITEM_LINKING_CORD, 1);
    FlagSet(FLAG_CUSTOM_EXP_SHARE);
    FlagSet(FLAG_SYS_B_DASH);
}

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

static void ShowCustomQoLPopup(const u8 *text, u16 songId)
{
    u8 taskId = FindTaskIdByFunc(Task_CloseCustomQoLMessage);
    u8 windowId;
    struct WindowTemplate template;
    s32 textWidthPx;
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

    textWidthPx = GetStringWidth(FONT_NORMAL, text, 0);
    widthTiles = ConvertPixelWidthToTileWidth(textWidthPx + 4);
    if (widthTiles < 4)
        widthTiles = 4;

    template = sQoLPopupWindowTemplate;
    template.width = widthTiles;

    s32 xOffset = (widthTiles * 8 - textWidthPx) / 2;

    PlaySE(songId);
    windowId = AddWindow(&template);
    DrawStdWindowFrame(windowId, FALSE);
    AddTextPrinterParameterized(windowId, FONT_NORMAL, text, xOffset, 1, TEXT_SKIP_DRAW, NULL);
    CopyWindowToVram(windowId, COPYWIN_FULL);

    taskId = CreateTask(Task_CloseCustomQoLMessage, 0);
    gTasks[taskId].data[0] = windowId;
    gTasks[taskId].data[1] = QOL_POPUP_DURATION_FRAMES;
}

bool32 CustomQoL_ShouldBlockStartMenu(u16 newKeys, u16 heldKeys)
{
    if (!CustomQoL_CanRunOverworldHotkeys())
        return FALSE;

    return ((heldKeys & L_BUTTON) != 0) && ((newKeys & START_BUTTON) != 0);
}

void CustomQoL_HandleOverworldInput(u16 newKeys, u16 heldKeys)
{
    if (!CustomQoL_CanRunOverworldHotkeys())
    {
        CustomQoL_ResetInputState();
        return;
    }

    // Strictly hold L and press Start -> Toggle Level Cap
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

    // L+R in either order -> Toggle Trainer See (FLAG_CUSTOM_NO_TRAINER_SEE)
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

    if (newKeys & L_BUTTON)
    {
        sLButtonHeld = TRUE;
        if (!(heldKeys & START_BUTTON))
            sLComboTriggered = FALSE;
    }

    if (newKeys & R_BUTTON)
    {
        sRButtonHeld = TRUE;
        sRComboTriggered = ((heldKeys & (L_BUTTON | START_BUTTON)) != 0);
    }

    // Cancel standalone R action if L or Start is pressed while R is held
    if (sRButtonHeld && (heldKeys & (L_BUTTON | START_BUTTON)))
        sRComboTriggered = TRUE;

    // Trigger Auto-Run when L is released without having triggered a combo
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

    // Trigger Wild Encounters toggle when R is released without L or Start having been pressed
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

bool32 CustomQoL_IsAutoRunning(u16 heldKeys)
{
    return ((heldKeys & B_BUTTON) != 0) != FlagGet(FLAG_CUSTOM_AUTO_RUN);
}

bool32 CustomQoL_CanMonUseFieldMove(struct Pokemon *mon, enum FieldMove fieldMove)
{
    enum Species species = GetMonData(mon, MON_DATA_SPECIES);
    enum Move move = FieldMove_GetMoveId(fieldMove);

    if (species == SPECIES_NONE || GetMonData(mon, MON_DATA_IS_EGG))
        return FALSE;

    if (MonKnowsMove(mon, move))
        return TRUE;

    return fieldMove < ARRAY_COUNT(sFieldMoveHMItems)
    && CheckBagHasItem(sFieldMoveHMItems[fieldMove], 1)
    && CanLearnTeachableMove(species, move);
}

bool32 CustomQoL_CanMonUseFieldMoveInSlot(struct Pokemon *mon, enum FieldMove fieldMove, u8 moveSlot)
{
    if (moveSlot != 0)
        return FALSE;

    // Only show Fly and Flash in the Party Menu (all other HMs trigger automatically in the overworld)
    if (fieldMove != FIELD_MOVE_FLY && fieldMove != FIELD_MOVE_FLASH)
        return FALSE;

    return CustomQoL_CanMonUseFieldMove(mon, fieldMove);
}

bool32 CustomQoL_IsLevelCapEnabled(void)
{
    return FlagGet(FLAG_CUSTOM_LEVEL_CAP);
}
