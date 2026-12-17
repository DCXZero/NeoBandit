package com.swordfish.lemuroid.app.shared.gamemenu

import android.content.Context
import android.graphics.Bitmap
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.common.graphics.GraphicsUtils
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.saves.SaveInfo
import com.swordfish.lemuroid.lib.saves.StatesPreviewManager
import java.text.SimpleDateFormat
import kotlin.math.roundToInt

object GameMenuHelper {
    /** Subtitle of the (disabled) Autosave entry in the Save menu. */
    fun getAutoSaveSaveMenuDescription(
        context: Context,
        saveInfo: SaveInfo,
    ): String {
        val automatic = context.getString(R.string.game_menu_state_autosave_automatic)
        return if (saveInfo.exists) "$automatic · ${getSaveStateDescription(saveInfo)}" else automatic
    }

    fun getSaveStateDescription(saveInfo: SaveInfo): String {
        val formatter = SimpleDateFormat.getDateTimeInstance()
        return if (saveInfo.exists) {
            formatter.format(saveInfo.date)
        } else {
            ""
        }
    }

    suspend fun getSaveStateBitmap(
        context: Context,
        statesPreviewManager: StatesPreviewManager,
        saveStateInfo: SaveInfo,
        game: Game,
        coreID: CoreID,
        index: Int,
    ): Bitmap? {
        if (!saveStateInfo.exists) return null
        val imageSize = GraphicsUtils.convertDpToPixel(96f, context).roundToInt()
        return statesPreviewManager.getPreviewForSlot(game, coreID, index, imageSize)
    }

    /** Slot index used for the Autosave slot in the Save/Load menus (regular slots are 0 and up). */
    const val AUTOSAVE_SLOT = -1

    /** Lemuroid-S: slot of the [index]th previous autosave (1 = newest): -2, -3... (Load menu only). */
    fun autoSaveBackupSlot(index: Int) = AUTOSAVE_SLOT - index

    /** The backup index (1 = newest) of [slot], or null if it isn't an autosave backup's slot. */
    fun autoSaveBackupIndex(slot: Int): Int? = (AUTOSAVE_SLOT - slot).takeIf { it >= 1 }
}
