package com.swordfish.lemuroid.app.mobile.feature.gamemenu.states

import android.app.Application
import android.graphics.Bitmap
import androidx.lifecycle.ViewModel
import androidx.lifecycle.ViewModelProvider
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.gamemenu.GameMenuActivity
import com.swordfish.lemuroid.app.shared.gamemenu.GameMenuHelper
import com.swordfish.lemuroid.lib.saves.StatesManager
import com.swordfish.lemuroid.lib.saves.StatesPreviewManager
import kotlinx.coroutines.flow.flow

class GameMenuStatesViewModel(
    private val application: Application,
    private val gameMenuRequest: GameMenuActivity.GameMenuRequest,
    private val statesManager: StatesManager,
    private val disableMissingEntries: Boolean,
    private val statesPreviewManager: StatesPreviewManager,
) : ViewModel() {
    class Factory(
        private val application: Application,
        private val gameMenuRequest: GameMenuActivity.GameMenuRequest,
        private val statesManager: StatesManager,
        private val disableMissingEntries: Boolean,
        private val statesPreviewManager: StatesPreviewManager,
    ) : ViewModelProvider.Factory {
        override fun <T : ViewModel> create(modelClass: Class<T>): T =
            GameMenuStatesViewModel(
                application,
                gameMenuRequest,
                statesManager,
                disableMissingEntries,
                statesPreviewManager,
            ) as T
    }

    data class StateEntry(
        val slot: Int,
        val title: String,
        val description: String,
        val enabled: Boolean,
        val preview: Bitmap?,
        /** NeoBandit: earlier autosaves, listed when the Autosave row is held. */
        val backups: List<BackupEntry> = emptyList(),
        /** There's no autosave, only backups of it. */
        val onlyBackups: Boolean = false,
    )

    data class BackupEntry(
        val slot: Int,
        val description: String,
    )

    data class State(
        val entries: List<StateEntry> = emptyList(),
    )

    val uiStates =
        flow {
            val context = application.applicationContext
            val game = gameMenuRequest.game
            val coreID = gameMenuRequest.coreConfig.coreID
            val slotsInfo = statesManager.getSavedSlotsInfo(game, coreID)

            // The Autosave slot comes first: load-only, so it's greyed out in the Save menu
            // (disableMissingEntries is true for the Load menu).
            val autoSaveInfo = statesManager.getAutoSaveInfo(game, coreID)
            val autoSaveEntry =
                StateEntry(
                    slot = GameMenuHelper.AUTOSAVE_SLOT,
                    title = context.getString(R.string.game_menu_state_autosave),
                    description =
                        if (disableMissingEntries) {
                            GameMenuHelper.getSaveStateDescription(autoSaveInfo)
                        } else {
                            GameMenuHelper.getAutoSaveSaveMenuDescription(context, autoSaveInfo)
                        },
                    enabled = disableMissingEntries && autoSaveInfo.exists,
                    preview =
                        GameMenuHelper.getSaveStateBitmap(
                            context,
                            statesPreviewManager,
                            autoSaveInfo,
                            game,
                            coreID,
                            GameMenuHelper.AUTOSAVE_SLOT,
                        ),
                )

            val entries =
                slotsInfo.mapIndexed { index, slotInfo ->
                    val title =
                        application.applicationContext.getString(
                            R.string.game_menu_state,
                            (index + 1).toString(),
                        )
                    val description = GameMenuHelper.getSaveStateDescription(slotInfo)
                    val isEnabled = !disableMissingEntries || slotInfo.exists
                    val preview =
                        GameMenuHelper.getSaveStateBitmap(
                            application.applicationContext,
                            statesPreviewManager,
                            slotInfo,
                            gameMenuRequest.game,
                            gameMenuRequest.coreConfig.coreID,
                            index,
                        )

                    StateEntry(index, title, description, isEnabled, preview)
                }

            // NeoBandit: earlier autosaves (Load menu only), offered by holding the Autosave row.
            val backups =
                if (disableMissingEntries) {
                    runCatching { statesManager.getAutoSaveBackupsInfo(game, coreID) }
                        .getOrDefault(emptyList())
                        .mapIndexedNotNull { index, info ->
                            if (!info.exists) return@mapIndexedNotNull null
                            BackupEntry(
                                slot = GameMenuHelper.autoSaveBackupSlot(index + 1),
                                description = GameMenuHelper.getSaveStateDescription(info),
                            )
                        }
                } else {
                    emptyList()
                }

            // A missing autosave with backups left still leads to them.
            val autoSaveWithBackups =
                autoSaveEntry.copy(
                    backups = backups,
                    enabled = autoSaveEntry.enabled || backups.isNotEmpty(),
                    onlyBackups = !autoSaveInfo.exists && backups.isNotEmpty(),
                )
            emit(State(listOf(autoSaveWithBackups) + entries))
        }
}
