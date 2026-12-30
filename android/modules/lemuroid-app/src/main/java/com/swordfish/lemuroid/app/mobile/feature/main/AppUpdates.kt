package com.swordfish.lemuroid.app.mobile.feature.main

import android.content.Context
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.State
import androidx.compose.runtime.derivedStateOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.DialogProperties
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.compose.LocalLifecycleOwner
import androidx.lifecycle.repeatOnLifecycle
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.shared.library.DownloadSettings
import com.swordfish.lemuroid.app.shared.loading.LoadingBar
import com.swordfish.lemuroid.app.shared.notices.AppNotices
import com.swordfish.lemuroid.ext.feature.update.AppUpdater
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.launch

/** NeoBandit: asks the update dialog to check GitHub now (Settings > Check for updates). */
object AppUpdateRequests {
    val manualCheck = MutableSharedFlow<Unit>(extraBufferCapacity = 1)

    // The dialogs' state and the download live with the app, not the screen: rotating the phone (or
    // the screen being recreated) doesn't cancel a download.
    internal var state by mutableStateOf<UpdateState>(UpdateState.Idle)
    internal val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main)
    internal var download: Job? = null

    /** Asking GitHub, because the user wants to. */
    val checking = MutableStateFlow(false)
}

internal sealed interface UpdateState {
    data object Idle : UpdateState

    data class Available(
        val release: AppUpdater.Release,
    ) : UpdateState

    /** NeoBandit: Data saver is on and the phone is on mobile data: ask before downloading. */
    data class ConfirmMobileData(
        val release: AppUpdater.Release,
    ) : UpdateState

    data class Downloading(
        val release: AppUpdater.Release,
        /** From 0 to 1, or null when it isn't known. */
        val progress: State<Float?>,
    ) : UpdateState

    /** Downloaded ([apk] null: it failed): the screen in front opens the installer (or the release page). */
    data class Downloaded(
        val release: AppUpdater.Release,
        val apk: java.io.File?,
    ) : UpdateState
}

/**
 * GitHub version only: checks for a new release when due (and when asked from Settings), offers it,
 * downloads it with progress and opens Android's installer. If the download fails, the release page
 * on GitHub opens instead.
 */
@Composable
fun AppUpdateDialogs() {
    val context = LocalContext.current
    val updater = remember { AppUpdater(context.applicationContext) }
    if (!updater.isSupported) return

    var state by AppUpdateRequests::state

    LaunchedEffect(Unit) {
        updater.checkIfDue()?.let { state = UpdateState.Available(it) }
    }
    // Only the screen in front answers "Check for updates now" (on TV both the home and the settings
    // screen show these dialogs).
    val lifecycle = LocalLifecycleOwner.current.lifecycle
    LaunchedEffect(Unit) {
        lifecycle.repeatOnLifecycle(Lifecycle.State.RESUMED) {
            AppUpdateRequests.manualCheck.collect {
                AppUpdateRequests.checking.value = true
                val result =
                    try {
                        updater.checkNow()
                    } finally {
                        AppUpdateRequests.checking.value = false
                    }
                val release = result.getOrNull()
                if (release != null) {
                    state = UpdateState.Available(release)
                } else {
                    val message = if (result.isSuccess) R.string.update_up_to_date else R.string.update_check_failed
                    AppNotices.show(context, message, problem = result.isFailure)
                }
            }
        }
    }

    fun startDownload(release: AppUpdater.Release) {
        val progress = mutableStateOf<Float?>(null)
        state = UpdateState.Downloading(release, progress)
        AppUpdateRequests.download =
            AppUpdateRequests.scope.launch {
                val apk = updater.download(release) { progress.value = it }
                AppUpdateRequests.state = UpdateState.Downloaded(release, apk)
            }
    }

    fun cancelDownload() {
        AppUpdateRequests.download?.cancel()
        state = UpdateState.Idle
    }

    // Handled once, by the screen in front when the download ends (or the next one shown).
    val downloaded = state as? UpdateState.Downloaded
    LaunchedEffect(downloaded) {
        if (downloaded == null || AppUpdateRequests.state != downloaded) return@LaunchedEffect
        AppUpdateRequests.state = UpdateState.Idle
        val apk = downloaded.apk
        val installed = apk != null && runCatching { context.startActivity(updater.installIntent(apk)) }.isSuccess
        if (!installed) {
            AppNotices.show(context, R.string.update_download_failed, problem = true)
            openReleasePage(context, updater, downloaded.release)
        }
    }

    when (val current = state) {
        is UpdateState.Available -> {
            AlertDialog(
                onDismissRequest = { state = UpdateState.Idle },
                title = { Text(stringResource(R.string.update_available_title, current.release.version)) },
                text = {
                    Column(
                        modifier = Modifier.verticalScroll(rememberScrollState()),
                        verticalArrangement = Arrangement.spacedBy(8.dp),
                    ) {
                        if (current.release.notes.isNotBlank()) {
                            Text(current.release.notes, style = MaterialTheme.typography.bodySmall)
                        }
                    }
                },
                confirmButton = {
                    TextButton(
                        onClick = {
                            val release = current.release
                            if (!updater.canInstallInApp || release.apkUrl == null) {
                                openReleasePage(context, updater, release)
                                state = UpdateState.Idle
                                return@TextButton
                            }
                            if (DownloadSettings.savingMobileData(context)) {
                                state = UpdateState.ConfirmMobileData(release)
                            } else {
                                startDownload(release)
                            }
                        },
                    ) { Text(stringResource(R.string.update_action)) }
                },
                dismissButton = {
                    TextButton(onClick = { state = UpdateState.Idle }) { Text(stringResource(R.string.update_later)) }
                },
            )
        }

        is UpdateState.Downloading -> {
            AlertDialog(
                onDismissRequest = ::cancelDownload,
                properties = DialogProperties(dismissOnClickOutside = false),
                title = { Text(stringResource(R.string.update_downloading, current.release.version)) },
                text = {
                    val known by remember(current) { derivedStateOf { current.progress.value != null } }
                    LoadingBar(
                        modifier = Modifier.fillMaxWidth().height(6.dp),
                        progress = if (known) ({ current.progress.value ?: 0f }) else null,
                    )
                },
                confirmButton = {
                    TextButton(onClick = ::cancelDownload) { Text(stringResource(R.string.cancel)) }
                },
            )
        }

        is UpdateState.ConfirmMobileData -> {
            AlertDialog(
                onDismissRequest = { state = UpdateState.Idle },
                text = { Text(stringResource(R.string.update_mobile_data_message)) },
                confirmButton = {
                    TextButton(onClick = { startDownload(current.release) }) {
                        Text(stringResource(R.string.update_download_anyway))
                    }
                },
                dismissButton = {
                    TextButton(onClick = { state = UpdateState.Idle }) { Text(stringResource(R.string.update_later)) }
                },
            )
        }

        UpdateState.Idle, is UpdateState.Downloaded -> {
            Unit
        }
    }
}

private fun openReleasePage(
    context: Context,
    updater: AppUpdater,
    release: AppUpdater.Release,
) {
    runCatching { context.startActivity(updater.releasePageIntent(release)) }
}
