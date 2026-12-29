package com.swordfish.lemuroid.app.shared.game

import android.app.Activity
import android.app.AlertDialog
import android.app.Dialog
import android.text.format.Formatter
import androidx.activity.ComponentDialog
import androidx.compose.ui.platform.ComposeView
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.AppTheme
import com.swordfish.lemuroid.app.shared.library.PendingOperationsMonitor
import com.swordfish.lemuroid.app.shared.loading.LoadingLayer
import com.swordfish.lemuroid.app.shared.main.GameLaunchTaskHandler
import com.swordfish.lemuroid.app.tv.compose.TVAppTheme
import com.swordfish.lemuroid.app.tv.shared.TVHelper
import com.swordfish.lemuroid.common.displayToast
import com.swordfish.lemuroid.lib.core.CoreUpdater
import com.swordfish.lemuroid.lib.core.CoresSelection
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.storage.LowStorage
import com.swordfish.lemuroid.lib.storage.MainFolder
import kotlinx.coroutines.DelicateCoroutinesApi
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.GlobalScope
import kotlinx.coroutines.Job
import kotlinx.coroutines.NonCancellable
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.first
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
            activity.displayToast(R.string.main_folder_lost_title)
            return false
        }

        // NeoBandit: one launch at a time. A launch can wait (previous game, saves work, a core
        // download); more taps meanwhile would start the game screen several times.
        if (pendingLaunch?.isActive == true) return true
        GameLaunchHosts.register(activity.application)

        val previousGameRunning = GameProcessLock.isHeldByAnotherProcess(activity.applicationContext)

        pendingLaunch =
            GlobalScope.launch {
                var started = false
                try {
                    started = launch(activity, game, loadSave, leanback, previousGameRunning)
                } finally {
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
        GameLaunchHosts.alive(activity)?.displayToast(stringId)
    }

    /**
     * NeoBandit: a Drive sync or saves import may be writing save files (e.g. the sync that runs when
     * the app opens). Instead of refusing the game, it starts as soon as that work is done. Returns
     * false if it takes too long.
     */
    private suspend fun waitForSavesWork(activity: Activity): Boolean {
        val blocked = PendingOperationsMonitor(activity.applicationContext).gameLaunchBlocked()
        if (!blocked.first()) return true
        toast(activity, R.string.game_launcher_waiting_saves)
        return withTimeoutOrNull(SAVES_WORK_TIMEOUT_MS) { blocked.first { !it } } != null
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

        val progress =
            withContext(
                Dispatchers.Main,
            ) { GameLaunchHosts.alive(activity)?.let { showCoreDownloadProgress(it, coreID) } }
        var error: Throwable? = null
        try {
            runCatching { coreUpdater.downloadCores(context, listOf(coreID)) }
                .onFailure {
                    error = it
                    Timber.e(it, "Could not download core $coreID")
                }
        } finally {
            withContext(Dispatchers.Main) { runCatching { progress?.dismiss() } }
        }

        val installed = runCatching { coreUpdater.coreStatus(context, listOf(coreID))[coreID]?.installed }.getOrNull()
        if (installed == false) {
            // NeoBandit: out of storage gets its own message, so the user knows what to do.
            val noStorage = LowStorage.explains(context, error, (status.sizeBytes ?: 0L) * 2)
            withContext(Dispatchers.Main) {
                val host = GameLaunchHosts.alive(activity) ?: return@withContext
                if (noStorage) {
                    showNoStorage(host, host.getString(R.string.storage_full_core, coreID.coreDisplayName))
                } else {
                    host.displayToast(R.string.core_download_failed)
                }
            }
            return false
        }
        return true
    }

    private fun showNoStorage(
        activity: Activity,
        message: String,
    ) {
        if (activity.isFinishing || activity.isDestroyed) return
        AlertDialog
            .Builder(activity, android.R.style.Theme_DeviceDefault_Dialog_Alert)
            .setTitle(R.string.storage_full_title)
            .setMessage(message)
            .setPositiveButton(R.string.ok, null)
            .show()
    }

    private suspend fun askToDownloadCore(
        activity: Activity,
        system: GameSystem,
        coreID: CoreID,
        sizeBytes: Long?,
    ): Boolean =
        suspendCancellableCoroutine { continuation ->
            if (activity.isFinishing || activity.isDestroyed) {
                continuation.resume(false)
                return@suspendCancellableCoroutine
            }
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
            val answer = { value: Boolean -> if (continuation.isActive) continuation.resume(value) }
            val dialog =
                AlertDialog
                    .Builder(activity, android.R.style.Theme_DeviceDefault_Dialog_Alert)
                    .setTitle(R.string.core_download_title)
                    .setMessage(message)
                    .setPositiveButton(R.string.downloads_action) { _, _ -> answer(true) }
                    .setNegativeButton(R.string.cancel) { _, _ -> answer(false) }
                    .setOnCancelListener { answer(false) }
                    // Closed without an answer (the screen was recreated): no download.
                    .setOnDismissListener { answer(false) }
                    .show()
            continuation.invokeOnCancellation { runCatching { dialog.dismiss() } }
        }

    /** Over the whole app: nothing else can be done meanwhile. */
    private fun showCoreDownloadProgress(
        activity: Activity,
        coreID: CoreID,
    ): Dialog? {
        if (activity.isFinishing || activity.isDestroyed) return null
        val message = activity.getString(R.string.core_downloading, coreID.coreDisplayName)
        val isTV = TVHelper.isTV(activity.applicationContext)
        return ComponentDialog(activity, android.R.style.Theme_Translucent_NoTitleBar).apply {
            setContentView(
                ComposeView(activity).apply {
                    setContent {
                        if (isTV) {
                            TVAppTheme { LoadingLayer(message) }
                        } else {
                            AppTheme { LoadingLayer(message) }
                        }
                    }
                },
            )
            setCancelable(false)
            show()
        }
    }

    private suspend fun waitForPreviousGame(activity: Activity): Boolean {
        toast(activity, R.string.game_saving_previous)
        return withTimeoutOrNull(PREVIOUS_GAME_TIMEOUT_MS) {
            while (GameProcessLock.isHeldByAnotherProcess(activity.applicationContext)) delay(POLL_MS)
            true
        } ?: false
    }

    companion object {
        @Volatile
        private var pendingLaunch: Job? = null

        private const val PREVIOUS_GAME_TIMEOUT_MS = 20_000L
        private const val SAVES_WORK_TIMEOUT_MS = 120_000L
        private const val POLL_MS = 250L
    }
}
