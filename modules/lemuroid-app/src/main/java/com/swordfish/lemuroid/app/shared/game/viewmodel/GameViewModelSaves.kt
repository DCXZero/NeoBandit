package com.swordfish.lemuroid.app.shared.game.viewmodel

import android.content.Context
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.shared.gamemenu.GameMenuHelper
import com.swordfish.lemuroid.common.graphics.GraphicsUtils
import com.swordfish.lemuroid.common.graphics.takeScreenshot
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.SystemCoreConfig
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.saves.IncompatibleStateException
import com.swordfish.lemuroid.lib.saves.SaveState
import com.swordfish.lemuroid.lib.saves.SavesManager
import com.swordfish.lemuroid.lib.saves.StatesManager
import com.swordfish.lemuroid.lib.saves.StatesPreviewManager
import com.swordfish.libretrodroid.GLRetroView
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext
import timber.log.Timber
import kotlin.math.roundToInt

class GameViewModelSaves(
    private val appContext: Context,
    private val system: GameSystem,
    private val game: Game,
    private val systemCoreConfig: SystemCoreConfig,
    private val retroGameView: GameViewModelRetroGameView,
    private val settingsManager: SettingsManager,
    private val savesManager: SavesManager,
    private val statesManager: StatesManager,
    private val statesPreviewManager: StatesPreviewManager,
    private val sideEffects: GameViewModelSideEffects,
) {
    private var currentQuickSave: SaveState? = null

    // True until the Autosave is back in the core: a state taken before then (Home or Quit while
    // loading) is the game's boot state and mustn't replace the real Autosave.
    @Volatile
    private var autoSaveRestorePending = false

    fun markAutoSaveRestorePending() {
        autoSaveRestorePending = true
    }

    data class SaveSnapshot(
        val sram: ByteArray,
        val autoSave: SaveState?,
    )

    suspend fun saveSlot(index: Int) {
        // The Autosave slot is written only by the autosaves, never by hand.
        if (index == GameMenuHelper.AUTOSAVE_SLOT) return
        val state = getCurrentSaveState()
        if (state == null) {
            sideEffects.showToast(appContext.getString(R.string.game_toast_save_state_failed))
            return
        }
        statesManager.setSlotSave(game, state, systemCoreConfig.coreID, index)
        runCatching {
            takeScreenshotPreview(index)
        }
    }

    suspend fun loadSlot(index: Int) {
        try {
            val state =
                if (index == GameMenuHelper.AUTOSAVE_SLOT) {
                    statesManager.getAutoSave(game, systemCoreConfig.coreID)
                } else {
                    statesManager.getSlotSave(game, systemCoreConfig.coreID, index)
                }
            state?.let {
                val loaded =
                    withContext(Dispatchers.IO) {
                        loadSaveState(it)
                    }

                if (!loaded) {
                    sideEffects.showToast(appContext.getString(R.string.game_toast_load_state_failed))
                }
            }
        } catch (e: Throwable) {
            val errorMessageId =
                when (e) {
                    is IncompatibleStateException -> R.string.error_message_incompatible_state
                    else -> R.string.game_toast_load_state_failed
                }
            sideEffects.showToast(appContext.getString(errorMessageId))
        }
    }

    /**
     * Captures the in-game save (SRAM) and, when [includeAutoSave] is true, a state for the Autosave
     * slot. By default the state is included when "Autosave on exit" is on; timed autosaves pass
     * true so they fill the Autosave slot whatever that setting is.
     */
    suspend fun captureSaveSnapshot(
        useEmulationThread: Boolean,
        includeAutoSave: Boolean? = null,
    ): SaveSnapshot? {
        val retroGameView = retroGameView.retroGameView ?: return null
        val sramState = retroGameView.serializeSRAM(useEmulationThread)
        val withState =
            systemCoreConfig.statesSupported && !autoSaveRestorePending && (includeAutoSave ?: isAutoSaveEnabled())
        val autoSaveState = if (withState) getCurrentSaveState(useEmulationThread) else null
        if (autoSaveState != null && useEmulationThread) {
            // Preview for the Autosave slot in the Load menu (not possible while in the background).
            runCatching { takeScreenshotPreview(GameMenuHelper.AUTOSAVE_SLOT) }
        }
        return SaveSnapshot(sramState, autoSaveState)
    }

    suspend fun writeSaveSnapshot(snapshot: SaveSnapshot?) {
        if (snapshot == null) return
        Timber.i(
            "GameViewModelSaves.write game=%s core=%s writingSram=%s writingAutoSave=%s",
            game.id,
            systemCoreConfig.coreID,
            true,
            snapshot.autoSave != null,
        )
        savesManager.setSaveRAM(game, snapshot.sram)
        snapshot.autoSave?.let { statesManager.setAutoSave(game, systemCoreConfig.coreID, it) }
    }

    // On some cores unserialize fails with no reason. So we need to try multiple times.
    suspend fun restoreAutoSaveAsync(saveState: SaveState) {
        // PPSSPP and Mupen64 initialize some state while rendering the first frame, so we have to wait before restoring
        // the autosave. Do not change thread here. Stick to the GL one to avoid issues with PPSSPP.
        try {
            if (!isAutoSaveEnabled()) return
            retroGameView.waitGLEvent<GLRetroView.GLRetroEvents.FrameRendered>()
            restoreQuickSave(saveState)
        } catch (e: Throwable) {
            Timber.e(e, "Error while loading auto-save")
        } finally {
            autoSaveRestorePending = false
        }
    }

    private fun getCurrentSaveState(useEmulationThread: Boolean = true): SaveState? {
        val retroGameView = retroGameView.retroGameView ?: return null
        val currentDisk =
            if (system.hasMultiDiskSupport) {
                retroGameView.getCurrentDisk(useEmulationThread)
            } else {
                0
            }
        // An empty state means the core couldn't save one: don't write it over a good save.
        val state = retroGameView.serializeState(useEmulationThread).takeIf { it.isNotEmpty() } ?: return null
        return SaveState(
            state,
            SaveState.Metadata(currentDisk, systemCoreConfig.statesVersion),
        )
    }

    private suspend fun isAutoSaveEnabled(): Boolean = systemCoreConfig.statesSupported && settingsManager.autoSave()

    private suspend fun takeScreenshotPreview(index: Int) {
        val sizeInDp = StatesPreviewManager.PREVIEW_SIZE_DP
        val previewSize = GraphicsUtils.convertDpToPixel(sizeInDp, appContext).roundToInt()
        val preview = retroGameView.retroGameView?.takeScreenshot(previewSize, 3)
        if (preview != null) {
            statesPreviewManager.setPreviewForSlot(game, preview, systemCoreConfig.coreID, index)
        }
    }

    // Now that we wait for the first rendered frame this is probably no longer needed, but we'll keep it just to be sure
    private suspend fun restoreQuickSave(saveState: SaveState) {
        var times = 10

        while (!loadSaveState(saveState) && times > 0) {
            delay(200)
            times--
        }
    }

    private fun loadSaveState(saveState: SaveState): Boolean {
        val retroGameView = retroGameView.retroGameView ?: return false

        if (systemCoreConfig.statesVersion != saveState.metadata.version) {
            throw IncompatibleStateException()
        }

        if (system.hasMultiDiskSupport &&
            retroGameView.getAvailableDisks() > 1 &&
            retroGameView.getCurrentDisk() != saveState.metadata.diskIndex
        ) {
            retroGameView.changeDisk(saveState.metadata.diskIndex)
        }

        return retroGameView.unserializeState(saveState.state)
    }

    fun saveQuickSave() {
        val state = runCatching { getCurrentSaveState() }.getOrNull()
        if (state == null || state.state.isEmpty()) {
            sideEffects.showToast(appContext.getString(R.string.game_toast_save_state_failed))
            return
        }
        currentQuickSave = state
        sideEffects.showToast(appContext.getString(R.string.game_toast_quick_save_saved))
    }

    fun loadQuickSave() {
        val state = currentQuickSave ?: return
        val loaded = runCatching { loadSaveState(state) }.getOrDefault(false)
        val message = if (loaded) R.string.game_toast_quick_save_loaded else R.string.game_toast_load_state_failed
        sideEffects.showToast(appContext.getString(message))
    }
}
