package com.swordfish.lemuroid.ext.feature.core

import android.content.Context
import android.util.Log
import com.google.android.play.core.ktx.hasTerminalStatus
import com.google.android.play.core.ktx.requestCancelInstall
import com.google.android.play.core.ktx.requestInstall
import com.google.android.play.core.ktx.requestSessionState
import com.google.android.play.core.ktx.requestSessionStates
import com.google.android.play.core.ktx.sessionId
import com.google.android.play.core.splitinstall.SplitInstallManager
import com.google.android.play.core.splitinstall.SplitInstallManagerFactory
import com.google.android.play.core.splitinstall.model.SplitInstallSessionStatus
import com.swordfish.lemuroid.common.coroutines.retry
import com.swordfish.lemuroid.lib.android.ForegroundActivity
import com.swordfish.lemuroid.lib.core.CoreUpdater
import com.swordfish.lemuroid.lib.core.CoresRelease
import com.swordfish.lemuroid.lib.core.NativeLibraries
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.NonCancellable
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.asFlow
import kotlinx.coroutines.flow.catch
import kotlinx.coroutines.flow.collect
import kotlinx.coroutines.flow.filter
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.flow.onEach
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeoutOrNull
import retrofit2.Retrofit
import java.io.File
import kotlin.time.Duration.Companion.seconds

class CoreUpdaterImpl(
    private val directoriesManager: DirectoriesManager,
    retrofit: Retrofit,
) : CoreUpdater {
    private val api = retrofit.create(CoreUpdater.CoreManagerApi::class.java)

    override suspend fun downloadCores(
        context: Context,
        coreIDs: List<CoreID>,
        onProgress: (done: Long, all: Long) -> Unit,
    ) {
        // NeoBandit: cores shipped inside the app (see lemuroid-included-cores) need no download.
        val includedLibraries = NativeLibraries.names(context)
        val coresToDownload = coreIDs.filter { it.libretroFileName !in includedLibraries }

        val installManager = SplitInstallManagerFactory.create(context)
        val installSession = installCores(installManager, coresToDownload, context, onProgress)

        try {
            cancelPendingInstalls(installManager, installSession)
        } catch (e: Throwable) {
            log("Error while canceling pending installs: ${e.message}")
        }

        log("downloadCores has terminated")
    }

    // NeoBandit: Google Play doesn't say how big a core is before installing it, so the size is
    // the one of the same core in the release (CoresRelease).
    override suspend fun coreStatus(
        context: Context,
        coreIDs: List<CoreID>,
    ): Map<CoreID, CoreUpdater.CoreStatus> {
        val bundled = NativeLibraries.names(context)
        val installedModules = SplitInstallManagerFactory.create(context).installedModules
        val sharedPreferences = SharedPreferencesHelper.getSharedPreferences(context.applicationContext)
        return coreIDs.associateWith {
            val downloaded = computePlayModuleName(it) in installedModules
            val isBundled = !downloaded && it.libretroFileName in bundled
            val assetsReady = CoreID.getAssetManager(it).assetsReady(directoriesManager, sharedPreferences)
            CoreUpdater.CoreStatus(
                (downloaded || isBundled) && assetsReady,
                CoresRelease.downloadSize(NativeLibraries.runtimeAbi(context), it.libretroFileName),
                isBundled,
            )
        }
    }

    private suspend fun installCores(
        installManager: SplitInstallManager,
        coreIDs: List<CoreID>,
        context: Context,
        onProgress: (done: Long, all: Long) -> Unit,
    ): Int? {
        // PPSSPP's own files come after what Google Play downloads.
        val sharedPreferences = SharedPreferencesHelper.getSharedPreferences(context.applicationContext)
        val withAssets =
            coreIDs.any { !CoreID.getAssetManager(it).assetsReady(directoriesManager, sharedPreferences) }
        val assets = if (withAssets) CoresRelease.PPSSPP_ASSETS_SIZE else 0L
        var fromPlay = 0L
        val installSession = requestCoresInstall(installManager, coreIDs)

        // NeoBandit: a failed install is reported (it used to look like a success).
        if (installSession != null) {
            val status =
                try {
                    waitForCompletion(installSession, installManager) { done, all ->
                        fromPlay = all
                        onProgress(done, if (all > 0) all + assets else 0L)
                    }
                } catch (e: CancellationException) {
                    // Google Play would go on with it.
                    withContext(NonCancellable) { cancelPendingInstall(installManager, installSession) }
                    throw e
                }
            if (status != SplitInstallSessionStatus.INSTALLED) {
                throw java.io.IOException("Core install ended with status $status")
            }
        }

        // NeoBandit: also when the core was already installed (a failed or outdated download of its
        // files is retried), and a failure is reported.
        installAssets(context, coreIDs) { onProgress(fromPlay + it.coerceAtMost(assets), fromPlay + assets) }

        return installSession
    }

    private fun computePlayModuleName(it: CoreID) = "lemuroid_core_${it.coreName}"

    /**
     * NeoBandit: the session's state is polled rather than only listened to: a session that ended
     * before the listener was registered (an instant install or failure) waited forever.
     */
    private suspend fun waitForCompletion(
        sessionId: Int,
        installManager: SplitInstallManager,
        onProgress: (done: Long, all: Long) -> Unit,
    ): Int? {
        // Id 0: nothing needed installing (the modules were there already).
        if (sessionId == 0) return SplitInstallSessionStatus.INSTALLED
        var confirmationShown = false
        return withTimeoutOrNull(INSTALL_TIMEOUT) {
            while (true) {
                val state = runCatching { installManager.requestSessionState(sessionId) }.getOrNull()
                log("Session status for id $sessionId updated to $state")
                state?.let { onProgress(it.bytesDownloaded(), it.totalBytesToDownload()) }
                if (state != null && state.hasTerminalStatus) return@withTimeoutOrNull state.status()
                // NeoBandit: Google Play asks the user to approve large downloads. The dialog needs a
                // screen: it's shown on the one in front, or once the app is opened again.
                if (state?.status() == SplitInstallSessionStatus.REQUIRES_USER_CONFIRMATION && !confirmationShown) {
                    val activity = ForegroundActivity.get()
                    if (activity != null) {
                        confirmationShown =
                            withContext(Dispatchers.Main) {
                                runCatching {
                                    installManager.startConfirmationDialogForResult(
                                        state,
                                        activity,
                                        CONFIRMATION_REQUEST,
                                    )
                                }.isSuccess
                            }
                    }
                }
                delay(INSTALL_POLL_INTERVAL)
            }
            @Suppress("UNREACHABLE_CODE")
            null
        }
    }

    private suspend fun requestCoresInstall(
        installManager: SplitInstallManager,
        coreIDs: List<CoreID>,
    ): Int? {
        val modulesToInstall =
            coreIDs
                .map { computePlayModuleName(it) }
                .filter { it !in installManager.installedModules }

        if (modulesToInstall.isEmpty()) {
            return null
        }

        log("Starting request install for the following modules: $modulesToInstall")

        val result =
            retry(RETRY_ATTEMPTS, RETRY_DELAY) {
                installManager.requestInstall(modulesToInstall)
            }

        return result.getOrThrow()
    }

    private suspend fun installAssets(
        context: Context,
        coreIDs: List<CoreID>,
        onDownloaded: (Long) -> Unit,
    ) {
        val sharedPreferences = SharedPreferencesHelper.getSharedPreferences(context.applicationContext)
        // One core failing doesn't stop the others; the first error is reported at the end.
        var error: Throwable? = null
        coreIDs.forEach { coreID ->
            runCatching {
                CoreID
                    .getAssetManager(
                        coreID,
                    ).retrieveAssetsIfNeeded(api, directoriesManager, sharedPreferences, onDownloaded)
            }.onFailure { if (error == null) error = it }
        }
        error?.let { throw it }
    }

    private suspend fun cancelPendingInstalls(
        installManager: SplitInstallManager,
        currentSession: Int?,
    ) {
        log("Starting cancelPendingInstalls")

        val pending =
            retry(RETRY_ATTEMPTS, RETRY_DELAY) { installManager.requestSessionStates() }
                .getOrNull() ?: return

        pending
            .asFlow()
            .filter { !it.hasTerminalStatus && it.sessionId != currentSession }
            .onEach { cancelPendingInstall(installManager, it.sessionId) }
            .catch { log("Failed to cancel pending installs: ${it.message}") }
            .collect()

        log("Terminating cancelPendingInstalls")
    }

    private suspend fun cancelPendingInstall(
        installManager: SplitInstallManager,
        sessionId: Int,
    ) {
        try {
            installManager.requestCancelInstall(sessionId)
        } catch (e: Throwable) {
            log("Failed to cancel pending install for session: $sessionId")
        }
        log("Terminated cancel for session: $sessionId")
    }

    private fun log(message: String) {
        if (VERBOSE) {
            Log.i(TAG_LOG, message)
        }
    }

    companion object {
        // Sadly dynamic features need to be tested directly on GooglePlay. Let's leave logging on.
        private const val TAG_LOG = "CoreUpdaterImpl"
        private const val VERBOSE = true
        private const val RETRY_ATTEMPTS = 5
        private val INSTALL_TIMEOUT = kotlin.time.Duration.parse("30m")
        private val INSTALL_POLL_INTERVAL = 1.seconds
        private const val CONFIRMATION_REQUEST = 4210
        private val RETRY_DELAY = 2.seconds
    }
}
