package com.swordfish.lemuroid.app.shared.game

import android.app.Activity
import android.content.Context
import android.text.format.Formatter
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.shared.library.PendingOperationsMonitor
import com.swordfish.lemuroid.app.shared.library.PendingOperationsMonitor.Operation
import com.swordfish.lemuroid.app.shared.library.WorkProgress
import com.swordfish.lemuroid.app.shared.main.GameLaunchTaskHandler
import com.swordfish.lemuroid.app.shared.notices.AppNotices
import com.swordfish.lemuroid.app.shared.savesync.SaveSyncWork
import com.swordfish.lemuroid.lib.android.AppDialog
import com.swordfish.lemuroid.lib.android.showAppDialog
import com.swordfish.lemuroid.lib.core.CoreUpdater
import com.swordfish.lemuroid.lib.core.CoresSelection
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.storage.LowStorage
import com.swordfish.lemuroid.lib.storage.MainFolder
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.DelicateCoroutinesApi
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.GlobalScope
import kotlinx.coroutines.Job
import kotlinx.coroutines.NonCancellable
import kotlinx.coroutines.async
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.flow.flowOf
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.flow.onEach
import kotlinx.coroutines.launch
import kotlinx.coroutines.suspendCancellableCoroutine
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeoutOrNull
import timber.log.Timber
import kotlin.coroutines.resume

class GameLauncher(
    private val coresSelection: CoresSelection,
    private val gameLaunchTaskHandler: GameLaunchTaskHandler,
    private val coreUpdater: CoreUpdater,
) {
    @OptIn(DelicateCoroutinesApi::class)
    fun launchGameAsync(
        activity: Activity,
        game: Game,
        loadSave: Boolean,
        leanback: Boolean,
        onAborted: (() -> Unit)? = null,
    ): Boolean {
        // Saves live in the NeoBandit folder: no playing while Android doesn't let us in.
        if (MainFolder(activity.applicationContext).checkAccess() == MainFolder.Access.LOST) {
            AppNotices.show(activity, R.string.main_folder_lost_title, problem = true)
            return false
        }

        // NeoBandit: one launch at a time. A launch can wait (previous game, saves work, a core
        // download); more taps meanwhile would start the game screen several times.
        if (pendingLaunch?.isActive == true) return true
        GameLaunchHosts.register(activity.application)

        val previousGameRunning = GameProcessLock.isHeldByAnotherProcess(activity.applicationContext)

        val previous = pendingLaunch
        pendingLaunch =
            GlobalScope.launch {
                var started = false
                try {
                    // One that was cancelled ends first: it takes its wait off the screen.
                    previous?.join()
                    started = launch(activity, game, loadSave, leanback, previousGameRunning)
                } finally {
                    GameLaunchWait.current.value = null
                    if (!started && onAborted != null) {
                        withContext(NonCancellable + Dispatchers.Main) { onAborted() }
                    }
                }
            }

        return true
    }

    /** Returns true once the game screen was asked for. */
    private suspend fun launch(
        activity: Activity,
        game: Game,
        loadSave: Boolean,
        leanback: Boolean,
        previousGameRunning: Boolean,
    ): Boolean {
        // NeoBandit: a game that was just closed may still be writing its saves; wait for it.
        if (previousGameRunning && !waitForPreviousGame(activity)) {
            toast(activity, R.string.game_process_another_game_running)
            return false
        }
        if (!waitForSavesWork(activity)) {
            toast(activity, R.string.game_interactory_busy)
            return false
        }
        val system = GameSystem.findById(game.systemId)
        val coreConfig = coresSelection.getCoreConfigForSystem(system)
        if (!ensureCoreDownloaded(activity, system, coreConfig.coreID)) return false
        // The screen may have been recreated (rotation) while waiting: use the current one.
        // None means the user left the app meanwhile: the game isn't started behind their back.
        val host = withContext(Dispatchers.Main) { GameLaunchHosts.alive(activity) } ?: return false
        gameLaunchTaskHandler.handleGameStart(host.applicationContext)
        withContext(
            Dispatchers.Main,
        ) { BaseGameActivity.launchGame(host, coreConfig, game, loadSave, leanback) }
        return true
    }

    private suspend fun toast(
        activity: Activity,
        stringId: Int,
    ) = withContext(Dispatchers.Main) {
        GameLaunchHosts.alive(activity)?.let { AppNotices.show(it, stringId, problem = true) }
    }

    /**
     * NeoBandit: a Drive sync or saves import may be writing save files (e.g. the sync that runs when
     * the app opens). Instead of refusing the game, it starts as soon as that work is done. A sync can
     * be skipped, as on desktop; the rest can't: the game would start without its saves. Returns
     * false if it takes too long.
     */
    private suspend fun waitForSavesWork(activity: Activity): Boolean {
        val context = activity.applicationContext
        val monitor = PendingOperationsMonitor(context)
        val blocked = monitor.gameLaunchBlocked()
        if (!blocked.first()) return true
        val message = context.getString(R.string.game_launcher_waiting_saves)
        val progress = WorkProgress.current.map { all -> SAVES_WORK.firstNotNullOfOrNull { all[it] } }
        return withTimeoutOrNull(SAVES_WORK_TIMEOUT_MS) {
            combine(blocked, monitor.anySaveOperationInProgress()) { waits, syncing -> waits to syncing }
                .onEach { (waits, syncing) ->
                    if (waits && syncing) {
                        waitingFor(message, R.string.skip, progress) { SaveSyncWork.putOff(context) }
                    } else if (waits) {
                        waitingFor(message, progress = progress)
                    }
                }.first { (waits, _) -> !waits }
        } != null
    }

    /** NeoBandit: what the layer over the app says until the next wait or the end of the launch. */
    private fun waitingFor(
        message: String,
        action: Int = R.string.cancel,
        progress: Flow<WorkProgress.Progress?> = flowOf(null),
        onAction: () -> Unit = ::cancelLaunch,
    ) {
        GameLaunchWait.current.value = GameLaunchWait(message, action, onAction, ::cancelLaunch, progress)
    }

    private fun cancelLaunch() {
        GameLaunchWait.current.value = null
        pendingLaunch?.cancel()
    }

    /**
     * NeoBandit: automatic core downloads may be waiting for Wi-Fi. When the game's core isn't on
     * the device yet, asks whether to download it now (on any connection). Returns false when the
     * game shouldn't start: the user said no, or the download failed.
     */
    private suspend fun ensureCoreDownloaded(
        activity: Activity,
        system: GameSystem,
        coreID: CoreID,
    ): Boolean {
        val context = activity.applicationContext
        val status = runCatching { coreUpdater.coreStatus(context, listOf(coreID))[coreID] }.getOrNull()
        if (status == null || status.installed) return true

        val confirmed =
            withContext(Dispatchers.Main) {
                val host = GameLaunchHosts.alive(activity) ?: return@withContext false
                askToDownloadCore(host, system, coreID, status.sizeBytes)
            }
        if (!confirmed) return false

        val progress = MutableStateFlow<WorkProgress.Progress?>(null)
        waitingFor(context.getString(R.string.core_downloading, coreID.coreDisplayName), progress = progress)
        val error = downloadCore(context, coreID) { done, all -> progress.value = coreProgress(done, all) }
        GameLaunchWait.current.value = null

        val installed = runCatching { coreUpdater.coreStatus(context, listOf(coreID))[coreID]?.installed }.getOrNull()
        if (installed == false) {
            // NeoBandit: out of storage gets its own message, so the user knows what to do.
            val noStorage = LowStorage.explains(context, error, (status.sizeBytes ?: 0L) * 2)
            withContext(Dispatchers.Main) {
                val host = GameLaunchHosts.alive(activity) ?: return@withContext
                if (noStorage) {
                    showNoStorage(host, host.getString(R.string.storage_full_core, coreID.coreDisplayName))
                } else {
                    AppNotices.show(host, R.string.core_download_failed, problem = true)
                }
            }
            return false
        }
        return true
    }

    /** Returns what went wrong. On its own: a cancelled one can take a while to notice, and nobody waits for it. */
    @OptIn(DelicateCoroutinesApi::class)
    private suspend fun downloadCore(
        context: Context,
        coreID: CoreID,
        onProgress: (done: Long, all: Long) -> Unit,
    ): Throwable? {
        // But the next one does: they write the same files.
        coreDownload?.join()
        val download =
            GlobalScope.async(Dispatchers.IO) {
                runCatching { coreUpdater.downloadCores(context, listOf(coreID), onProgress) }
                    .onFailure { Timber.e(it, "Could not download core $coreID") }
                    .exceptionOrNull()
            }
        coreDownload = download
        return try {
            download.await()
        } catch (e: CancellationException) {
            download.cancel()
            throw e
        }
    }

    /** In steps that can be seen: it comes many times a second. */
    private fun coreProgress(
        done: Long,
        all: Long,
    ) = WorkProgress.Progress(if (done < all) done - done % CORE_STEP_BYTES else done, all, bytes = true)

    private fun showNoStorage(
        activity: Activity,
        message: String,
    ) {
        activity.showAppDialog(
            AppDialog(
                message = message,
                title = activity.getString(R.string.storage_full_title),
                confirm = activity.getString(R.string.ok),
                dismiss = null,
            ),
        )
    }

    private suspend fun askToDownloadCore(
        activity: Activity,
        system: GameSystem,
        coreID: CoreID,
        sizeBytes: Long?,
    ): Boolean {
        GameLaunchWait.current.value = null
        val systemName = activity.getString(system.titleResId)
        val message =
            if (sizeBytes != null) {
                activity.getString(
                    R.string.core_download_message,
                    systemName,
                    coreID.coreDisplayName,
                    Formatter.formatShortFileSize(activity, sizeBytes),
                )
            } else {
                activity.getString(R.string.core_download_message_no_size, systemName, coreID.coreDisplayName)
            }
        return suspendCancellableCoroutine { continuation ->
            val answer = { value: Boolean -> if (continuation.isActive) continuation.resume(value) }
            val close =
                activity.showAppDialog(
                    AppDialog(
                        message = message,
                        title = activity.getString(R.string.core_download_title),
                        confirm = activity.getString(R.string.downloads_action),
                        onConfirm = { answer(true) },
                        dismiss = activity.getString(R.string.cancel),
                        onDismiss = { answer(false) },
                        // Closed without an answer (the screen was recreated): no download.
                        onLost = { answer(false) },
                    ),
                )
            continuation.invokeOnCancellation { activity.runOnUiThread(close) }
        }
    }

    private suspend fun waitForPreviousGame(activity: Activity): Boolean {
        waitingFor(activity.getString(R.string.game_saving_previous))
        return withTimeoutOrNull(PREVIOUS_GAME_TIMEOUT_MS) {
            while (GameProcessLock.isHeldByAnotherProcess(activity.applicationContext)) delay(POLL_MS)
            true
        } ?: false
    }

    companion object {
        @Volatile
        private var pendingLaunch: Job? = null

        @Volatile
        private var coreDownload: Job? = null

        private const val PREVIOUS_GAME_TIMEOUT_MS = 20_000L
        private const val SAVES_WORK_TIMEOUT_MS = 120_000L
        private const val POLL_MS = 250L
        private const val CORE_STEP_BYTES = 100_000L
        private val SAVES_WORK = listOf(Operation.SAVES_SYNC, Operation.SAVES_IMPORT)
    }
}
