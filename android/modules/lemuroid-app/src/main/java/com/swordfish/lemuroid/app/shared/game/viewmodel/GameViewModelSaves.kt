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
import com.swordfish.lemuroid.lib.nativelib.NativeSaves
import com.swordfish.lemuroid.lib.saves.AutoSaveStartGuard
import com.swordfish.lemuroid.lib.saves.IncompatibleStateException
import com.swordfish.lemuroid.lib.saves.SaveState
import com.swordfish.lemuroid.lib.saves.SavesManager
import com.swordfish.lemuroid.lib.saves.StatesManager
import com.swordfish.lemuroid.lib.saves.StatesPreviewManager
import com.swordfish.lemuroid.lib.storage.NoStorageException
import com.swordfish.libretrodroid.GLRetroView
import kotlinx.coroutines.CancellationException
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

    // NeoBandit: an autosave that exists but couldn't be read at start is never replaced this session.
    @Volatile
    private var autoSaveProtected = false

    /** The autosave couldn't be read: it's kept as it is (it may be fine next time) and the user told. */
    fun onAutoSaveUnreadable(notify: Boolean = true) {
        autoSaveProtected = true
        if (notify) sideEffects.showMessage(appContext.getString(R.string.game_toast_autosave_unreadable))
    }

    // NeoBandit: the autosave kept crashing the game: this session's replaces it.
    @Volatile
    private var autoSaveCrashed = false

    /** It's kept as a backup whatever its size: the crashes may have had another cause. */
    fun onAutoSaveCrashed() {
        autoSaveCrashed = true
        sideEffects.showMessage(appContext.getString(R.string.game_toast_autosave_failed))
    }

    /** NeoBandit: the autosave was damaged or kept crashing the game: a backup was loaded instead. */
    fun onAutoSaveFromBackup() {
        sideEffects.showMessage(appContext.getString(R.string.game_toast_autosave_backup_loaded))
    }

    /**
     * NeoBandit: once the game has run a few seconds, or is closed normally, its start counts as
     * good (see AutoSaveStartGuard).
     */
    suspend fun watchStart() {
        runCatching {
            retroGameView.waitGLEvent<GLRetroView.GLRetroEvents.FrameRendered>()
            delay(STABLE_START_MS)
            onClosedNormally()
        }
    }

    fun onClosedNormally() {
        runCatching { AutoSaveStartGuard.onStarted(appContext, game.id) }
    }

    // NeoBandit: the first write of a session keeps the save it replaces as a backup (the progress
    // from before this session); later writes in the same session don't touch the backup.
    @Volatile
    private var sramBackupKept = false

    @Volatile
    private var autoSaveBackupKept = false

    data class SaveSnapshot(
        val sram: ByteArray,
        val autoSave: SaveState?,
    )

    suspend fun saveSlot(index: Int) {
        // The Autosave slot (and its backup) is written only by the autosaves, never by hand.
        if (index < 0) return
        val state = getCurrentSaveState()
        if (state == null) {
            sideEffects.showMessage(appContext.getString(R.string.game_toast_save_state_failed))
            return
        }
        try {
            statesManager.setSlotSave(game, state, systemCoreConfig.coreID, index)
        } catch (e: NoStorageException) {
            Timber.w(e)
            sideEffects.showMessage(appContext.getString(R.string.game_toast_save_no_storage))
            return
        }
        runCatching {
            takeScreenshotPreview(index)
        }
        sideEffects.showMessage(
            appContext.getString(R.string.notice_state_saved, (index + 1).toString()),
            R.drawable.ic_menu_save,
        )
    }

    /** What the player reads once the state of a slot is [loaded], or isn't. */
    private fun tellLoaded(
        index: Int,
        loaded: Boolean,
    ) {
        val earlier = GameMenuHelper.autoSaveBackupIndex(index)
        val text =
            when {
                index == GameMenuHelper.AUTOSAVE_SLOT -> {
                    appContext.getString(
                        if (loaded) R.string.notice_autosave_loaded else R.string.game_toast_autosave_failed,
                    )
                }

                earlier != null -> {
                    appContext.getString(
                        if (loaded) {
                            R.string.notice_earlier_autosave_loaded
                        } else {
                            R.string.notice_earlier_autosave_not_loaded
                        },
                        earlier.toString(),
                    )
                }

                else -> {
                    appContext.getString(
                        if (loaded) R.string.notice_state_loaded else R.string.notice_state_not_loaded,
                        (index + 1).toString(),
                    )
                }
            }
        sideEffects.showMessage(text, if (loaded) R.drawable.ic_menu_load else R.drawable.ic_warning)
    }

    suspend fun loadSlot(index: Int) {
        try {
            val backupIndex = GameMenuHelper.autoSaveBackupIndex(index)
            val state =
                when {
                    index == GameMenuHelper.AUTOSAVE_SLOT -> {
                        statesManager.getAutoSave(game, systemCoreConfig.coreID)
                    }

                    backupIndex != null -> {
                        statesManager.getAutoSaveBackup(game, systemCoreConfig.coreID, backupIndex)
                    }

                    else -> {
                        statesManager.getSlotSave(game, systemCoreConfig.coreID, index)
                    }
                }
            state?.let {
                val loaded =
                    withContext(Dispatchers.IO) {
                        loadSaveState(it)
                    }

                tellLoaded(index, loaded)
            }
        } catch (e: IncompatibleStateException) {
            Timber.w(e)
            sideEffects.showMessage(appContext.getString(R.string.error_message_incompatible_state))
        } catch (e: CancellationException) {
            throw e
        } catch (e: Throwable) {
            Timber.w(e, "Could not load a state")
            tellLoaded(index, loaded = false)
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
            systemCoreConfig.statesSupported &&
                !autoSaveRestorePending &&
                !autoSaveProtected &&
                (includeAutoSave ?: isAutoSaveEnabled())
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
        // NeoBandit: a full storage skips the write (the old save is kept) and the player is told.
        var noStorage = false
        // Left out when the save isn't written: the older one in its place mustn't count as another.
        var saveCrc: String? = null
        try {
            savesManager.setSaveRAM(game, snapshot.sram, keepBackup = !sramBackupKept)
            sramBackupKept = true
            if (snapshot.sram.isNotEmpty()) saveCrc = NativeSaves.saveCrc(snapshot.sram)
        } catch (e: NoStorageException) {
            Timber.w(e)
            noStorage = true
        }
        snapshot.autoSave?.let {
            try {
                statesManager.setAutoSave(
                    game,
                    systemCoreConfig.coreID,
                    SaveState(it.state, it.metadata.copy(saveCrc = saveCrc)),
                    keepBackup = !autoSaveBackupKept,
                    evenLarge = autoSaveCrashed,
                )
                autoSaveBackupKept = true
            } catch (e: NoStorageException) {
                Timber.w(e)
                noStorage = true
            }
        }
        if (noStorage) sideEffects.showMessage(appContext.getString(R.string.game_toast_save_no_storage))
    }

    // On some cores unserialize fails with no reason. So we need to try multiple times.
    suspend fun restoreAutoSaveAsync(
        saveState: SaveState,
        notify: Boolean,
    ) {
        // PPSSPP and Mupen64 initialize some state while rendering the first frame, so we have to wait before restoring
        // the autosave. Do not change thread here. Stick to the GL one to avoid issues with PPSSPP.
        try {
            if (!isAutoSaveEnabled()) return
            retroGameView.waitGLEvent<GLRetroView.GLRetroEvents.FrameRendered>()
            if (restoreQuickSave(saveState)) {
                if (notify) tellLoaded(GameMenuHelper.AUTOSAVE_SLOT, loaded = true)
                return
            }
            // NeoBandit: the core refused the autosave: its backups are tried, newest first.
            // The refused one isn't made the backup when this session's autosave replaces it.
            autoSaveBackupKept = true
            val restored =
                (1..StatesManager.MAX_AUTOSAVE_BACKUPS).any { backupIndex ->
                    val backup =
                        runCatching { statesManager.getAutoSaveBackup(game, systemCoreConfig.coreID, backupIndex) }
                            .getOrNull()
                    backup != null && restoreQuickSave(backup)
                }
            val message =
                if (restored) R.string.game_toast_autosave_backup_loaded else R.string.game_toast_autosave_failed
            sideEffects.showMessage(appContext.getString(message))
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
        val state =
            runCatching { retroGameView.serializeState(useEmulationThread) }
                .onFailure { Timber.e(it, "Could not take a save state") }
                .getOrNull()
                ?.takeIf { it.isNotEmpty() } ?: return null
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

    /** Returns whether the core took [saveState] (it's asked a few times: some refuse at first). */
    private suspend fun restoreQuickSave(saveState: SaveState): Boolean {
        repeat(RESTORE_ATTEMPTS) {
            val loaded =
                runCatching { loadSaveState(saveState) }
                    .onFailure { e -> if (e is IncompatibleStateException) return false }
                    .getOrDefault(false)
            if (loaded) return true
            delay(RESTORE_RETRY_DELAY_MS)
        }
        return false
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
        if (state == null) {
            sideEffects.showMessage(appContext.getString(R.string.game_toast_save_state_failed))
            return
        }
        currentQuickSave = state
        sideEffects.showMessage(appContext.getString(R.string.game_toast_quick_save_saved), R.drawable.ic_menu_save)
    }

    fun loadQuickSave() {
        val state = currentQuickSave ?: return
        val loaded = runCatching { loadSaveState(state) }.getOrDefault(false)
        if (loaded) {
            sideEffects.showMessage(
                appContext.getString(R.string.game_toast_quick_save_loaded),
                R.drawable.ic_menu_load,
            )
        } else {
            sideEffects.showMessage(appContext.getString(R.string.game_toast_load_state_failed))
        }
    }

    private companion object {
        const val RESTORE_ATTEMPTS = 10
        const val RESTORE_RETRY_DELAY_MS = 200L
        const val STABLE_START_MS = 10_000L
    }
}
