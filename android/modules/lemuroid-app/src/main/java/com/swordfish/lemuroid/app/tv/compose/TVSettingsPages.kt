package com.swordfish.lemuroid.app.tv.compose

import android.app.Application
import androidx.compose.foundation.focusGroup
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.lifecycle.ViewModelStore
import androidx.lifecycle.ViewModelStoreOwner
import androidx.lifecycle.viewmodel.compose.LocalViewModelStoreOwner
import androidx.lifecycle.viewmodel.compose.viewModel
import androidx.tv.material3.MaterialTheme
import androidx.tv.material3.Text
import com.swordfish.lemuroid.app.mobile.feature.main.MainRoute
import com.swordfish.lemuroid.app.mobile.feature.settings.about.AboutScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.about.CreditsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.about.LicensesScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.about.LogScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.about.SystemsListScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.artwork.ArtworkSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.bios.BiosScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.bios.BiosSettingsViewModel
import com.swordfish.lemuroid.app.mobile.feature.settings.cores.CoreSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.general.CoreDownloads
import com.swordfish.lemuroid.app.mobile.feature.settings.general.DownloadsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.general.LocalCoreDownloads
import com.swordfish.lemuroid.app.mobile.feature.settings.inputdevices.InputDevicesSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.inputdevices.InputDevicesSettingsViewModel
import com.swordfish.lemuroid.app.mobile.feature.settings.savesync.SaveSyncSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.savesync.SaveSyncSettingsViewModel
import com.swordfish.lemuroid.app.mobile.feature.settings.videofilter.VideoFilterSettingsScreen
import com.swordfish.lemuroid.app.shared.input.InputDeviceManager
import com.swordfish.lemuroid.app.shared.settings.SettingsInteractor
import com.swordfish.lemuroid.app.utils.android.settings.LocalTVSettingsPage
import com.swordfish.lemuroid.lib.bios.BiosCheck
import com.swordfish.lemuroid.lib.bios.BiosManager
import kotlinx.coroutines.delay

/** What the bigger settings pages need. */
class TVPageSources(
    val biosManager: BiosManager,
    val biosCheck: BiosCheck,
    val inputDeviceManager: InputDeviceManager,
    val coreDownloads: CoreDownloads,
    val settingsInteractor: SettingsInteractor,
)

/** The page open in the settings, and the row that opened it, which gets the focus back. */
internal class TVPageState(
    private val focus: TVFocus,
    open: MainRoute?,
) {
    var open by mutableStateOf(open)
        private set
    var last = open
        private set
    val row = FocusRequester()
    private var closing = false

    /** The page that opened this one. */
    private var under: MainRoute? = null

    fun show(route: MainRoute) {
        // The rows go away under the focus.
        focus.holdPageFocus()
        last = route
        under = open
        open = route
    }

    fun close() {
        focus.holdPageFocus()
        closing = true
        last = open
        open = under
        under = null
    }

    /** True once after a page closes: its row may also come back later, by scrolling to it. */
    fun hasClosed() = closing.also { closing = false }

    /** Another category was chosen. */
    fun leave() {
        last = null
        under = null
        open = null
    }
}

@Composable
internal fun rememberTVPageState(): TVPageState {
    val focus = LocalTVFocus.current
    var saved by rememberSaveable { mutableStateOf<MainRoute?>(null) }
    val state = remember(focus) { TVPageState(focus, saved) }
    LaunchedEffect(state.open) { saved = state.open }
    return state
}

/** Of what opens [route]: it gets the focus back when that closes. */
@Composable
private fun TVPageState.opener(route: MainRoute): Modifier {
    if (last != route) return Modifier
    LaunchedEffect(Unit) { if (hasClosed()) row.focusWhenReady() }
    return Modifier.focusRequester(row)
}

/** A row that opens one of the bigger pages. */
@Composable
internal fun PageRow(
    pages: TVPageState,
    route: MainRoute,
    icon: ImageVector,
    description: String? = null,
    trailing: (@Composable () -> Unit)? = null,
) {
    TVListRow(
        stringResource(route.titleId),
        { pages.show(route) },
        modifier = pages.opener(route),
        supporting = description,
        icon = icon,
        trailing = trailing,
    )
}

/** One of the bigger pages, opened from a row: it has the focus. */
@Composable
internal fun OpenedPage(
    route: MainRoute,
    actions: TVActions,
    pages: TVPageState,
) {
    val content = remember { FocusRequester() }
    Column(modifier = Modifier.fillMaxSize()) {
        // About has the app's name at its top, and needs the room.
        if (route != MainRoute.SETTINGS_ABOUT) {
            Text(
                stringResource(route.titleId),
                modifier = Modifier.padding(start = 16.dp, end = 16.dp, top = 14.dp),
                style = MaterialTheme.typography.titleLarge,
                fontWeight = FontWeight.SemiBold,
            )
        }
        Box(modifier = Modifier.weight(1f).focusRequester(content).focusGroup()) {
            SettingsPage(route, actions, pages)
        }
    }
    // Back from a page that this one opened, the focus goes to its row.
    LaunchedEffect(route) { if (pages.last == route) content.focusWhenReady() }
}

/** The phone's own page, which looks here as the rest of the TV interface does. */
@Composable
private fun SettingsPage(
    route: MainRoute,
    actions: TVActions,
    pages: TVPageState,
) {
    val sources = actions.pages
    val context = actions.appContext
    val saveSync = SaveSyncSettingsViewModel.Factory(context as Application, actions.saveSyncManager)
    // What it has loaded goes with it: opened again, it's read again.
    val owner =
        remember(route) {
            object : ViewModelStoreOwner {
                override val viewModelStore = ViewModelStore()
            }
        }
    DisposableEffect(owner) { onDispose { owner.viewModelStore.clear() } }
    CompositionLocalProvider(
        LocalTVSettingsPage provides true,
        LocalViewModelStoreOwner provides owner,
        LocalCoreDownloads provides sources.coreDownloads,
    ) {
        when (route) {
            MainRoute.SETTINGS_DOWNLOADS -> {
                DownloadsScreen(onStarted = pages::close)
            }

            MainRoute.SETTINGS_BIOS -> {
                BiosScreen(
                    viewModel =
                        viewModel(
                            factory = BiosSettingsViewModel.Factory(sources.biosManager, sources.biosCheck),
                        ),
                )
            }

            MainRoute.SETTINGS_ARTWORK -> {
                ArtworkSettingsScreen()
            }

            MainRoute.SETTINGS_VIDEO_FILTER -> {
                VideoFilterSettingsScreen()
            }

            MainRoute.SETTINGS_CORES -> {
                CoreSettingsScreen()
            }

            MainRoute.SETTINGS_INPUT_DEVICES -> {
                InputDevicesSettingsScreen(
                    viewModel =
                        viewModel(
                            factory = InputDevicesSettingsViewModel.Factory(context, sources.inputDeviceManager),
                        ),
                )
            }

            MainRoute.SETTINGS_SAVE_SYNC -> {
                SaveSyncSettingsScreen(viewModel = viewModel(factory = saveSync))
            }

            MainRoute.SETTINGS_LOG -> {
                LogScreen()
            }

            MainRoute.SETTINGS_SYSTEMS -> {
                SystemsListScreen()
            }

            MainRoute.SETTINGS_CREDITS -> {
                CreditsScreen()
            }

            MainRoute.SETTINGS_LICENSES -> {
                LicensesScreen()
            }

            else -> {
                AboutScreen(onOpen = pages::show, opener = { pages.opener(it) })
            }
        }
    }
}

/** What takes the focus may still be loading. */
private suspend fun FocusRequester.focusWhenReady() {
    repeat(FOCUS_TRIES) {
        delay(FOCUS_DELAY_MS)
        if (tryFocus()) return
    }
}

private const val FOCUS_TRIES = 60
private const val FOCUS_DELAY_MS = 50L
