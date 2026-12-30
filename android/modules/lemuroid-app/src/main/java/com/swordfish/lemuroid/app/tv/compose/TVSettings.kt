package com.swordfish.lemuroid.app.tv.compose

import android.content.Intent
import android.net.Uri
import android.os.Build
import android.provider.Settings
import androidx.activity.compose.BackHandler
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.focusGroup
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsFocusedAsState
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyListScope
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.HelpOutline
import androidx.compose.material.icons.automirrored.filled.VolumeDown
import androidx.compose.material.icons.automirrored.filled.VolumeUp
import androidx.compose.material.icons.filled.Apps
import androidx.compose.material.icons.filled.AspectRatio
import androidx.compose.material.icons.filled.AutoAwesome
import androidx.compose.material.icons.filled.BatterySaver
import androidx.compose.material.icons.filled.Build
import androidx.compose.material.icons.filled.Check
import androidx.compose.material.icons.filled.Cloud
import androidx.compose.material.icons.filled.CloudSync
import androidx.compose.material.icons.filled.Contrast
import androidx.compose.material.icons.filled.DarkMode
import androidx.compose.material.icons.filled.DeleteForever
import androidx.compose.material.icons.filled.Description
import androidx.compose.material.icons.filled.Download
import androidx.compose.material.icons.filled.FastForward
import androidx.compose.material.icons.filled.Folder
import androidx.compose.material.icons.filled.Gamepad
import androidx.compose.material.icons.filled.Gradient
import androidx.compose.material.icons.filled.Home
import androidx.compose.material.icons.filled.Image
import androidx.compose.material.icons.filled.Info
import androidx.compose.material.icons.filled.Language
import androidx.compose.material.icons.filled.Memory
import androidx.compose.material.icons.filled.Palette
import androidx.compose.material.icons.filled.PhotoLibrary
import androidx.compose.material.icons.filled.PictureInPicture
import androidx.compose.material.icons.filled.PlayArrow
import androidx.compose.material.icons.filled.Refresh
import androidx.compose.material.icons.filled.RestartAlt
import androidx.compose.material.icons.filled.Save
import androidx.compose.material.icons.filled.SaveAlt
import androidx.compose.material.icons.filled.Schedule
import androidx.compose.material.icons.filled.Settings
import androidx.compose.material.icons.filled.Speed
import androidx.compose.material.icons.filled.SportsEsports
import androidx.compose.material.icons.filled.Stop
import androidx.compose.material.icons.filled.Timer
import androidx.compose.material.icons.filled.Tune
import androidx.compose.material.icons.filled.Tv
import androidx.compose.material.icons.filled.Vibration
import androidx.compose.material.icons.filled.VideogameAsset
import androidx.compose.material3.SwitchDefaults
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.key
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.ExperimentalComposeUiApi
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusProperties
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.focus.focusRestorer
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.input.key.Key
import androidx.compose.ui.input.key.KeyEventType
import androidx.compose.ui.input.key.key
import androidx.compose.ui.input.key.onPreviewKeyEvent
import androidx.compose.ui.input.key.type
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalLayoutDirection
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.LayoutDirection
import androidx.compose.ui.unit.dp
import androidx.lifecycle.Lifecycle
import androidx.tv.material3.DenseListItem
import androidx.tv.material3.Icon
import androidx.tv.material3.ListItem
import androidx.tv.material3.ListItemDefaults
import androidx.tv.material3.MaterialTheme
import androidx.tv.material3.Text
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.gamemenu.framerateModeNames
import com.swordfish.lemuroid.app.mobile.feature.main.AppUpdateRequests
import com.swordfish.lemuroid.app.mobile.feature.main.MainRoute
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.mobile.feature.settings.about.HelpAction
import com.swordfish.lemuroid.app.mobile.feature.settings.general.FactoryResetDialog
import com.swordfish.lemuroid.app.mobile.feature.settings.general.FactoryResetWarning
import com.swordfish.lemuroid.app.mobile.feature.settings.general.ImportSavesDialog
import com.swordfish.lemuroid.app.mobile.feature.settings.general.ReopenNotice
import com.swordfish.lemuroid.app.mobile.feature.settings.general.ResolutionWarnings
import com.swordfish.lemuroid.app.mobile.feature.settings.general.SETTINGS_BOX_PADDING
import com.swordfish.lemuroid.app.mobile.feature.settings.general.graphicsApiNames
import com.swordfish.lemuroid.app.mobile.feature.settings.general.rerunFirstLaunchSetup
import com.swordfish.lemuroid.app.mobile.feature.settings.general.resolutionNames
import com.swordfish.lemuroid.app.mobile.feature.settings.general.resolutionState
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_PRESETS
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_WALLPAPER
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_WALLPAPER_VIVID
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LocalDarkTheme
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LocalPureBlack
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.THEME_SYSTEM
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.appColorSample
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.defaultAppColor
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.panel
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.wallpaperColorsSupported
import com.swordfish.lemuroid.app.shared.covers.ArtworkType
import com.swordfish.lemuroid.app.shared.game.GraphicsApi
import com.swordfish.lemuroid.app.shared.library.LibraryIndexScheduler
import com.swordfish.lemuroid.app.shared.savesync.SaveSyncWork
import com.swordfish.lemuroid.app.tv.home.TVHomeViewModel
import com.swordfish.lemuroid.app.tv.shared.TVHelper
import com.swordfish.lemuroid.app.utils.android.ComposableLifecycle
import com.swordfish.lemuroid.app.utils.android.settings.booleanPreferenceState
import com.swordfish.lemuroid.app.utils.android.settings.indexPreferenceState
import com.swordfish.lemuroid.app.utils.android.settings.intPreferenceState
import com.swordfish.lemuroid.app.utils.android.stringListResource
import com.swordfish.lemuroid.ext.feature.update.AppUpdater
import kotlinx.coroutines.cancel
import kotlinx.coroutines.launch
import androidx.compose.material3.AlertDialog as M3AlertDialog
import androidx.compose.material3.MaterialTheme as M3Theme
import androidx.compose.material3.Switch as M3Switch
import androidx.compose.material3.Text as M3Text
import androidx.compose.material3.TextButton as M3TextButton
import androidx.tv.material3.LocalContentColor as TVLocalContentColor
import com.swordfish.lemuroid.lib.R as SharedR

private enum class TVSettingsCategory(
    val label: Int,
    val icon: ImageVector,
    /** What it shows, instead of rows. */
    val page: MainRoute? = null,
) {
    GENERAL(R.string.settings_category_general, Icons.Filled.Tune),
    LIBRARY(R.string.settings_category_library, Icons.Filled.Apps),
    VIDEO_AND_SOUND(R.string.settings_category_video_and_sound, Icons.Filled.Tv),
    GAMES(R.string.title_games, Icons.Filled.VideogameAsset),
    CONTROLS(R.string.settings_category_controls, Icons.Filled.SportsEsports),
    ADVANCED(R.string.settings_category_advanced, Icons.Filled.Build),
    HELP(R.string.settings_category_help, Icons.AutoMirrored.Filled.HelpOutline),
    ABOUT(R.string.settings_title_about, Icons.Filled.Info, MainRoute.SETTINGS_ABOUT),
}

/** A setting with a few options, chosen in a dialog. */
private class TVChoice(
    val title: String,
    val options: List<String>,
    val selected: Int,
    val leading: (@Composable (Int) -> Unit)? = null,
    val onSelect: (Int) -> Unit,
    /** NeoBandit: a note above the options. */
    val note: String? = null,
    /** NeoBandit: rows above the options, under the note (e.g. a second setting). */
    val extra: (@Composable () -> Unit)? = null,
)

/**
 * The TV's settings: the phone's, without those for touch and small screens, with the categories at
 * the start and the focused one's rows next to them. They change the same preferences. The bigger
 * pages open in place of the rows ([OpenedPage]).
 */
@OptIn(ExperimentalComposeUiApi::class)
@Composable
internal fun SettingsScreen(
    home: TVHomeViewModel.HomeViewState,
    actions: TVActions,
) {
    var choice by remember { mutableStateOf<TVChoice?>(null) }
    var category by rememberSaveable { mutableStateOf(TVSettingsCategory.GENERAL) }
    var inRows by remember { mutableStateOf(false) }
    val categories = remember { TVSettingsCategory.entries.associateWith { FocusRequester() } }
    val focus = LocalTVFocus.current
    val panel = remember { FocusRequester() }
    val pages = rememberTVPageState()
    var resets by remember { mutableIntStateOf(0) }

    // Back goes from a page to its row, from the rows to their category, and only then to the tabs.
    BackHandler(enabled = inRows || pages.open != null) {
        if (pages.open != null) pages.close() else categories.getValue(category).tryFocus()
    }

    Row(
        modifier =
            Modifier
                .fillMaxSize()
                .padding(start = PAGE_MARGIN, end = PAGE_MARGIN, bottom = 14.dp)
                // From the tabs onto the open category, wherever the tab was above.
                .focusProperties {
                    onEnter = {
                        // A page opening or closing gives the focus itself.
                        if (!focus.holdingPage && !categories.getValue(category).requestFocus()) cancelFocusChange()
                    }
                }.focusGroup(),
        horizontalArrangement = Arrangement.spacedBy(24.dp),
    ) {
        Column(
            modifier =
                Modifier
                    .width(230.dp)
                    .fillMaxHeight()
                    .verticalScroll(rememberScrollState())
                    // Always onto the open category, not the one nearest to where the cursor was.
                    .focusProperties {
                        onEnter = {
                            if (!categories.getValue(category).requestFocus()) cancelFocusChange()
                        }
                    }.focusGroup(),
            verticalArrangement = Arrangement.spacedBy(4.dp),
        ) {
            TVSettingsCategory.entries.forEach { each ->
                CategoryRow(
                    each,
                    selected = each == category,
                    modifier =
                        Modifier
                            .focusRequester(categories.getValue(each))
                            // Its first row (or the last one used), not the one nearest to it.
                            .focusProperties { end = panel }
                            .onFocusChanged {
                                if (!it.isFocused) return@onFocusChanged
                                category = each
                                pages.leave()
                            },
                ) { panel.tryFocus() }
            }
        }
        Box(
            modifier =
                Modifier
                    .weight(1f)
                    .fillMaxHeight()
                    .background(M3Theme.colorScheme.panel, PANEL_SHAPE)
                    .clip(PANEL_SHAPE)
                    .onFocusChanged { inRows = it.hasFocus }
                    .focusRequester(panel)
                    .focusGroup(),
        ) {
            Box(modifier = Modifier.fillMaxSize().entering(category to pages.open, ::wayBetween)) {
                // Each category starts at its top.
                key(category) {
                    val rows = rememberLazyListState()
                    val open = pages.open
                    val page = category.page
                    if (open != null) {
                        OpenedPage(open, actions, pages::close)
                    } else if (page != null) {
                        SettingsPage(page, actions, onClose = {}, pages)
                    } else {
                        val onReset = {
                            actions.pages.settingsInteractor.resetAllSettings()
                            categories.getValue(category).tryFocus()
                            resets += 1
                        }
                        // They are read again after a factory reset.
                        key(resets) {
                            LazyColumn(
                                modifier = Modifier.fillMaxSize().focusRestorer(),
                                state = rows,
                                contentPadding = PaddingValues(10.dp),
                                verticalArrangement = Arrangement.spacedBy(2.dp),
                            ) { settingsRows(category, home, actions, pages, onReset) { choice = it } }
                        }
                    }
                }
            }
        }
    }

    choice?.let { ChoiceDialog(it) { choice = null } }
}

/** Categories are one below another; a page comes from the end side, and the rows come back from the other. */
private fun wayBetween(
    last: Pair<TVSettingsCategory, MainRoute?>,
    now: Pair<TVSettingsCategory, MainRoute?>,
): Way =
    when {
        last.first != now.first -> Way(y = if (now.first > last.first) 1 else -1)
        else -> Way(x = if (now.second != null) 1 else -1)
    }

@Composable
private fun CategoryRow(
    category: TVSettingsCategory,
    selected: Boolean,
    modifier: Modifier,
    onClick: () -> Unit,
) {
    val colors = MaterialTheme.colorScheme
    // All of them fit on a TV without scrolling.
    DenseListItem(
        selected = selected,
        onClick = onClick,
        modifier = modifier.height(48.dp),
        headlineContent = {
            Text(
                stringResource(category.label),
                fontWeight = FontWeight.SemiBold,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
            )
        },
        leadingContent = { Icon(category.icon, contentDescription = null) },
        shape = ListItemDefaults.shape(ROW_SHAPE),
        scale = ListItemDefaults.scale(focusedScale = 1f, focusedSelectedScale = 1f),
        colors =
            ListItemDefaults.colors(
                contentColor = colors.onBackground,
                selectedContainerColor = colors.onBackground.copy(alpha = 0.08f),
                selectedContentColor = colors.onBackground,
                focusedContainerColor = colors.primary,
                focusedContentColor = colors.onPrimary,
                focusedSelectedContainerColor = colors.primary,
                focusedSelectedContentColor = colors.onPrimary,
            ),
    )
}

/** The same rows, in the same order, as on the phone. */
private fun LazyListScope.settingsRows(
    category: TVSettingsCategory,
    home: TVHomeViewModel.HomeViewState,
    actions: TVActions,
    pages: TVPageState,
    onReset: () -> Unit,
    onChoice: (TVChoice) -> Unit,
) {
    when (category) {
        TVSettingsCategory.GENERAL -> {
            heading(R.string.settings_category_appearance)
            item("theme") { ThemeRow(onChoice) }
            item("color") { ThemeColorRow(onChoice) }
            item("tint") {
                SwitchRow(
                    R.string.pref_key_background_tint,
                    R.string.settings_title_background_tint,
                    R.string.settings_description_background_tint,
                    Icons.Filled.Contrast,
                    enabled = !LocalPureBlack.current,
                    default = true,
                )
            }
            item("language") { LanguageRow() }
            heading(R.string.settings_category_start)
            item("start") {
                val state =
                    indexPreferenceState(
                        R.string.pref_key_start_screen,
                        "home",
                        stringListResource(R.array.tv_start_screen_values),
                    )
                ChoiceRow(
                    stringResource(R.string.settings_title_start_screen),
                    stringListResource(R.array.tv_start_screen_display_names),
                    state.value,
                    Icons.Filled.Home,
                    onChoice,
                ) { state.value = it }
            }
            item("last") {
                SwitchRow(
                    R.string.pref_key_open_last_game,
                    R.string.settings_title_open_last_game,
                    R.string.settings_description_open_last_game,
                    Icons.Filled.PlayArrow,
                )
            }
            // GitHub version only.
            if (AppUpdater(actions.appContext).isSupported) {
                heading(R.string.settings_category_updates)
                item("updates") {
                    val state =
                        indexPreferenceState(
                            AppUpdater.PREF_FREQUENCY,
                            AppUpdater.DEFAULT_FREQUENCY,
                            stringListResource(R.array.pref_key_update_frequency_values),
                        )
                    ChoiceRow(
                        stringResource(R.string.settings_title_update_frequency),
                        stringListResource(R.array.pref_key_update_frequency_display_names),
                        state.value,
                        Icons.Filled.Schedule,
                        onChoice,
                    ) { state.value = it }
                }
                item("update") {
                    TVListRow(
                        stringResource(R.string.settings_title_check_updates),
                        { AppUpdateRequests.manualCheck.tryEmit(Unit) },
                        supporting = stringResource(R.string.settings_description_check_updates),
                        icon = Icons.Filled.Refresh,
                    )
                }
            }
        }

        TVSettingsCategory.LIBRARY -> {
            heading(R.string.settings_category_games_folders)
            item("rescan") {
                // One row that changes, not two: the focus stays on it when the scan starts or ends.
                val scanning = home.scanInProgress
                TVListRow(
                    stringResource(if (scanning) R.string.stop else R.string.rescan),
                    {
                        if (scanning) {
                            LibraryIndexScheduler.cancelLibrarySync(actions.appContext)
                        } else {
                            LibraryIndexScheduler.scheduleLibrarySync(actions.appContext)
                        }
                    },
                    supporting =
                        stringResource(
                            if (scanning) {
                                R.string.library_index_notification_title
                            } else {
                                R.string.settings_description_rescan
                            },
                        ),
                    icon = if (scanning) Icons.Filled.Stop else Icons.Filled.Refresh,
                )
            }
            item("roms") {
                TVListRow(
                    stringResource(R.string.tv_choose_roms_folder),
                    actions.chooseRomsFolder,
                    icon = Icons.Filled.Folder,
                )
            }
            item("bios") {
                PageRow(
                    pages,
                    MainRoute.SETTINGS_BIOS,
                    Icons.Filled.Memory,
                    R.string.settings_description_display_bios_info,
                )
            }
            heading(R.string.settings_category_downloads)
            item("downloads") {
                PageRow(pages, MainRoute.SETTINGS_DOWNLOADS, Icons.Filled.Download, R.string.downloads_description)
            }
            heading(R.string.settings_category_artwork)
            item("artwork") {
                val state =
                    indexPreferenceState(
                        R.string.pref_key_artwork_type,
                        ArtworkType.DEFAULT.prefValue,
                        stringListResource(R.array.pref_key_artwork_type_values),
                    )
                ChoiceRow(
                    stringResource(R.string.settings_title_artwork_type),
                    stringListResource(R.array.pref_key_artwork_type_display_names),
                    state.value,
                    Icons.Filled.Image,
                    onChoice,
                ) { state.value = it }
            }
            item("artworks") {
                PageRow(
                    pages,
                    MainRoute.SETTINGS_ARTWORK,
                    Icons.Filled.PhotoLibrary,
                    R.string.settings_description_artwork_per_system,
                )
            }
            if (TVHelper.canPickFolders(actions.appContext)) {
                heading(R.string.settings_category_other_emulators)
                item("import") { ImportSavesRow() }
            }
        }

        TVSettingsCategory.VIDEO_AND_SOUND -> {
            heading(R.string.settings_category_picture)
            item("filter") {
                val filterNames = stringListResource(R.array.pref_key_shader_filter_display_names)
                val filter =
                    indexPreferenceState(
                        R.string.pref_key_shader_filter,
                        SettingsManager.DEFAULT_SHADER_FILTER,
                        stringListResource(R.array.pref_key_shader_filter_values),
                    )
                PageRow(pages, MainRoute.SETTINGS_VIDEO_FILTER, Icons.Filled.AutoAwesome, trailing = {
                    RowValue(filterNames.getOrNull(filter.value).orEmpty())
                })
            }
            item("resolution") {
                val resolution = resolutionState()
                Column {
                    ChoiceRow(
                        stringResource(SharedR.string.setting_ppsspp_internal_resolution),
                        resolutionNames(),
                        resolution.value,
                        Icons.Filled.AspectRatio,
                        onChoice,
                        note = stringResource(SharedR.string.setting_note_internal_resolution),
                    ) { resolution.value = it }
                    ResolutionWarnings(SETTINGS_BOX_PADDING)
                }
            }
            item("immersive") {
                SwitchRow(
                    R.string.pref_key_enable_immersive_mode,
                    R.string.settings_title_immersive_mode,
                    R.string.settings_description_immersive_mode,
                    Icons.Filled.Gradient,
                )
            }
            heading(R.string.settings_category_frame_rate)
            item("fps") {
                // Off, FPS or Detailed, with a note on values devices don't let apps read.
                val context = LocalContext.current
                var mode by remember { mutableIntStateOf(SettingsManager.framerateMode(context)) }
                // Also changed from the game menu: read again when coming back.
                ComposableLifecycle { _, event ->
                    if (event == Lifecycle.Event.ON_RESUME) mode = SettingsManager.framerateMode(context)
                }
                ChoiceRow(
                    stringResource(R.string.settings_title_show_framerate),
                    framerateModeNames(),
                    mode,
                    Icons.Filled.Timer,
                    onChoice,
                    note = stringResource(R.string.framerate_detailed_note),
                    extra = { FrameratePositionRow() },
                ) {
                    mode = it
                    SettingsManager.setFramerateMode(context, it)
                }
            }
            item("half") {
                SwitchRow(
                    R.string.pref_key_half_frame_rate,
                    R.string.settings_title_half_frame_rate,
                    R.string.settings_description_half_frame_rate,
                    Icons.Filled.BatterySaver,
                )
            }
            heading(R.string.settings_category_graphics)
            item("graphics") {
                val api = indexPreferenceState(R.string.pref_key_graphics_api, GraphicsApi.AUTOMATIC, GraphicsApi.ALL)
                Column {
                    ChoiceRow(
                        stringResource(R.string.settings_title_graphics_api),
                        graphicsApiNames(),
                        api.value,
                        Icons.Filled.Memory,
                        onChoice,
                    ) { api.value = it }
                    ReopenNotice(SETTINGS_BOX_PADDING)
                }
            }
            heading(R.string.settings_category_sound)
            item("volume") {
                SliderRow(
                    R.string.pref_key_game_volume,
                    R.string.settings_title_volume,
                    Icons.AutoMirrored.Filled.VolumeUp,
                    SettingsManager.DEFAULT_GAME_VOLUME,
                )
            }
            item("latency") {
                SwitchRow(
                    R.string.pref_key_low_latency_audio,
                    R.string.settings_title_low_latency_audio,
                    R.string.settings_description_low_latency_audio,
                    Icons.Filled.Speed,
                )
            }
        }

        TVSettingsCategory.GAMES -> {
            heading(R.string.game_menu_state_autosave)
            item("autosave") {
                SwitchRow(
                    R.string.pref_key_autosave,
                    R.string.settings_title_enable_autosave,
                    R.string.settings_description_enable_autosave,
                    Icons.Filled.Save,
                    default = true,
                )
            }
            item("periodic") {
                val state =
                    indexPreferenceState(
                        R.string.pref_key_periodic_autosave_minutes,
                        "30",
                        stringListResource(R.array.pref_key_periodic_autosave_values),
                    )
                ChoiceRow(
                    stringResource(R.string.settings_title_periodic_autosave),
                    stringListResource(R.array.pref_key_periodic_autosave_display_names),
                    state.value,
                    Icons.Filled.Schedule,
                    onChoice,
                ) { state.value = it }
            }
            if (actions.saveSyncManager.isSupported()) {
                item("cloud") {
                    PageRow(
                        pages,
                        MainRoute.SETTINGS_SAVE_SYNC,
                        Icons.Filled.Cloud,
                        R.string.settings_description_save_sync,
                    )
                }
            }
            heading(R.string.settings_category_fast_forward)
            item("ffspeed") {
                val state =
                    indexPreferenceState(
                        R.string.pref_key_fast_forward_speed,
                        SettingsManager.DEFAULT_FAST_FORWARD_SPEED,
                        stringListResource(R.array.pref_key_fast_forward_speed_values),
                    )
                ChoiceRow(
                    stringResource(R.string.settings_title_fast_forward_speed),
                    stringListResource(R.array.pref_key_fast_forward_speed_display_names),
                    state.value,
                    Icons.Filled.FastForward,
                    onChoice,
                ) { state.value = it }
            }
            item("ffsound") { FastForwardSoundRows(onChoice) }
            heading(R.string.about_cores)
            item("cores") {
                PageRow(
                    pages,
                    MainRoute.SETTINGS_CORES,
                    Icons.Filled.Settings,
                    R.string.settings_description_core_settings,
                )
            }
        }

        TVSettingsCategory.CONTROLS -> {
            heading(R.string.core_settings_category_controllers)
            item("mapping") {
                PageRow(
                    pages,
                    MainRoute.SETTINGS_INPUT_DEVICES,
                    Icons.Filled.Gamepad,
                    R.string.settings_description_gamepad_settings,
                )
            }
            item("rumble") {
                SwitchRow(
                    R.string.pref_key_enable_rumble,
                    R.string.settings_title_enable_rumble,
                    R.string.settings_description_enable_rumble,
                    Icons.Filled.Vibration,
                    default = true,
                )
            }
            item("strength") {
                SliderRow(
                    R.string.pref_key_rumble_strength,
                    R.string.settings_title_rumble_strength,
                    Icons.Filled.Tune,
                    SettingsManager.DEFAULT_RUMBLE_STRENGTH_STEPS,
                )
            }
        }

        TVSettingsCategory.ADVANCED -> {
            item("setup") { SetupRow() }
            item("reset") { FactoryResetRow(onReset) }
        }

        TVSettingsCategory.HELP -> {
            item("report") { HelpRow(HelpAction.REPORT) }
            item("copy") { HelpRow(HelpAction.COPY_VERSION) }
            item("log") {
                PageRow(pages, MainRoute.SETTINGS_LOG, Icons.Filled.Description, R.string.about_log_description)
            }
            item("systems") {
                PageRow(
                    pages,
                    MainRoute.SETTINGS_SYSTEMS,
                    Icons.Filled.VideogameAsset,
                    R.string.about_systems_description,
                )
            }
        }

        // Only a page.
        TVSettingsCategory.ABOUT -> {}
    }
}

/** What's chosen now, at the end of its row. */
@Composable
private fun RowValue(text: String) {
    Text(
        text,
        style = MaterialTheme.typography.bodyMedium,
        color = TVLocalContentColor.current.copy(alpha = 0.75f),
        maxLines = 1,
        overflow = TextOverflow.Ellipsis,
        modifier = Modifier.widthIn(max = 260.dp),
    )
}

@Composable
private fun ThemeRow(onChoice: (TVChoice) -> Unit) {
    val state =
        indexPreferenceState(R.string.pref_key_theme, THEME_SYSTEM, stringListResource(R.array.pref_key_theme_values))
    ChoiceRow(
        stringResource(R.string.settings_title_theme),
        stringListResource(R.array.pref_key_theme_display_names),
        state.value,
        Icons.Filled.DarkMode,
        onChoice,
    ) { state.value = it }
}

/** Theme color, with each colour's dot, as on the phone. */
@Composable
private fun ThemeColorRow(onChoice: (TVChoice) -> Unit) {
    val context = LocalContext.current
    val dark = LocalDarkTheme.current
    val presetNames = stringListResource(R.array.app_color_preset_names)
    val entries =
        buildList {
            if (wallpaperColorsSupported()) {
                add(APP_COLOR_WALLPAPER to stringResource(R.string.app_color_wallpaper))
                add(APP_COLOR_WALLPAPER_VIVID to stringResource(R.string.app_color_wallpaper_vivid))
            }
            APP_COLOR_PRESETS.forEachIndexed { i, (value, _) -> add(value to presetNames[i]) }
        }
    val dots = remember(dark) { entries.map { (value, _) -> appColorSample(context, value, dark) } }
    val state = indexPreferenceState(R.string.pref_key_app_color, defaultAppColor(), entries.map { it.first })
    ChoiceRow(
        stringResource(R.string.settings_title_app_color),
        entries.map { it.second },
        state.value,
        Icons.Filled.Palette,
        onChoice,
        leading = { Box(modifier = Modifier.size(20.dp).background(dots[it], CircleShape)) },
    ) { state.value = it }
}

@Composable
private fun ChoiceRow(
    title: String,
    options: List<String>,
    selected: Int,
    icon: ImageVector,
    onChoice: (TVChoice) -> Unit,
    leading: (@Composable (Int) -> Unit)? = null,
    note: String? = null,
    extra: (@Composable () -> Unit)? = null,
    onSelect: (Int) -> Unit,
) {
    TVListRow(
        title,
        { onChoice(TVChoice(title, options, selected, leading, onSelect, note, extra)) },
        icon = icon,
        trailing = { RowValue(options.getOrNull(selected).orEmpty()) },
    )
}

/** Android 13+ lets each app have its own language; some TVs lack its page. */
@Composable
private fun LanguageRow() {
    val context = LocalContext.current
    if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) return
    val page =
        remember {
            Intent(Settings.ACTION_APP_LOCALE_SETTINGS, Uri.fromParts("package", context.packageName, null))
                .takeIf { it.resolveActivity(context.packageManager) != null }
        } ?: return
    TVListRow(
        stringResource(R.string.settings_title_language),
        { runCatching { context.startActivity(page) } },
        supporting = stringResource(R.string.settings_description_language),
        icon = Icons.Filled.Language,
    )
}

/** The name of the rows below it, as on the phone's cards. */
private fun LazyListScope.heading(label: Int) {
    item("heading$label", contentType = "heading") {
        Text(
            stringResource(label),
            modifier = Modifier.padding(start = 16.dp, end = 16.dp, top = 8.dp, bottom = 4.dp),
            color = MaterialTheme.colorScheme.primary,
            style = MaterialTheme.typography.titleSmall,
        )
    }
}

@Composable
private fun HelpRow(action: HelpAction) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    TVListRow(
        stringResource(action.title),
        { scope.launch { action.does(context) } },
        supporting = stringResource(action.description),
        icon = action.icon,
    )
}

@Composable
private fun SetupRow() {
    val context = LocalContext.current
    TVListRow(
        stringResource(R.string.settings_title_first_launch_setup),
        { rerunFirstLaunchSetup(context) },
        supporting = stringResource(R.string.settings_description_first_launch_setup),
        icon = Icons.Filled.RestartAlt,
    )
}

@Composable
private fun FactoryResetRow(onReset: () -> Unit) {
    var asked by remember { mutableStateOf(false) }
    Column {
        TVListRow(
            stringResource(R.string.settings_title_reset_settings),
            { asked = true },
            supporting = stringResource(R.string.settings_description_reset_settings),
            icon = Icons.Filled.DeleteForever,
            danger = true,
        )
        FactoryResetWarning(Modifier.padding(start = 16.dp, end = 16.dp, top = 6.dp, bottom = 6.dp))
    }
    if (asked) FactoryResetDialog(onDismiss = { asked = false }, onReset = onReset)
}

@Composable
private fun ImportSavesRow() {
    var asked by remember { mutableStateOf(false) }
    TVListRow(
        stringResource(R.string.settings_title_import_saves),
        { asked = true },
        supporting = stringResource(R.string.settings_description_import_saves),
        icon = Icons.Filled.SaveAlt,
    )
    ImportSavesDialog(show = asked, onDismiss = { asked = false })
}

/** Fast-forward's sound, and its volume when it's lower. */
@Composable
private fun FastForwardSoundRows(onChoice: (TVChoice) -> Unit) {
    val modes = stringListResource(R.array.pref_key_fast_forward_audio_values)
    val mode =
        indexPreferenceState(R.string.pref_key_fast_forward_audio, SettingsManager.DEFAULT_FAST_FORWARD_AUDIO, modes)
    Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
        ChoiceRow(
            stringResource(R.string.settings_title_fast_forward_audio),
            stringListResource(R.array.pref_key_fast_forward_audio_display_names),
            mode.value,
            Icons.AutoMirrored.Filled.VolumeDown,
            onChoice,
        ) { mode.value = it }
        if (modes.getOrNull(mode.value) == SettingsManager.FAST_FORWARD_AUDIO_LOWER) {
            SliderRow(
                R.string.pref_key_fast_forward_volume,
                R.string.settings_title_fast_forward_volume,
                Icons.AutoMirrored.Filled.VolumeUp,
                SettingsManager.DEFAULT_FAST_FORWARD_VOLUME_STEPS,
            )
        }
    }
}

/** From 0 to 100%, in steps of 10: Left and Right change it while the row has the focus. */
@Composable
private fun SliderRow(
    key: Int,
    title: Int,
    icon: ImageVector,
    default: Int,
) {
    val max = SettingsManager.GAME_VOLUME_STEPS
    val state = intPreferenceState(stringResource(key), default)
    val value = state.value.coerceIn(0, max)
    val rightToLeft = LocalLayoutDirection.current == LayoutDirection.Rtl
    TVListRow(
        stringResource(title),
        onClick = {},
        modifier =
            Modifier.onPreviewKeyEvent { event ->
                if (event.type != KeyEventType.KeyDown) return@onPreviewKeyEvent false
                // At either end the key moves on (Left reaches the categories at 0).
                val current = state.value.coerceIn(0, max)
                val step =
                    when (event.key) {
                        Key.DirectionLeft -> -1
                        Key.DirectionRight -> 1
                        else -> return@onPreviewKeyEvent false
                    }
                val next = current + if (rightToLeft) -step else step
                if (next !in 0..max) return@onPreviewKeyEvent false
                state.value = next
                true
            },
        icon = icon,
        below = {
            val content = TVLocalContentColor.current
            Row(
                modifier = Modifier.padding(top = 6.dp),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(12.dp),
            ) {
                Box(modifier = Modifier.weight(1f).height(6.dp).background(content.copy(alpha = 0.3f), CircleShape)) {
                    Box(
                        modifier =
                            Modifier
                                .fillMaxWidth(value / max.toFloat())
                                .fillMaxHeight()
                                .background(content, CircleShape),
                    )
                }
                Text(
                    stringResource(R.string.settings_description_fast_forward_volume, value * 10),
                    style = MaterialTheme.typography.labelMedium,
                )
            }
        },
    )
}

@Composable
private fun SwitchRow(
    key: Int,
    title: Int,
    description: Int,
    icon: ImageVector,
    enabled: Boolean = true,
    default: Boolean = false,
    onChange: ((Boolean) -> Unit)? = null,
) {
    val state = booleanPreferenceState(key, default)
    val interaction = remember { MutableInteractionSource() }
    val focused by interaction.collectIsFocusedAsState()
    val colors = MaterialTheme.colorScheme
    TVListRow(
        stringResource(title),
        {
            state.value = !state.value
            onChange?.invoke(state.value)
        },
        supporting = stringResource(description),
        icon = icon,
        enabled = enabled,
        interactionSource = interaction,
        trailing = {
            // On the focused row (in the theme colour) the switch's colours swap, so it stays clear.
            val track = if (focused) colors.onPrimary else colors.primary
            val thumb = if (focused) colors.primary else colors.onPrimary
            val content = TVLocalContentColor.current
            M3Switch(
                checked = state.value,
                onCheckedChange = null,
                enabled = enabled,
                colors =
                    SwitchDefaults.colors(
                        checkedTrackColor = track,
                        checkedThumbColor = thumb,
                        checkedBorderColor = track,
                        uncheckedTrackColor = Color.Transparent,
                        uncheckedBorderColor = content,
                        uncheckedThumbColor = content,
                    ),
            )
        },
    )
}

@Composable
private fun ChoiceDialog(
    choice: TVChoice,
    onDismiss: () -> Unit,
) {
    M3AlertDialog(
        onDismissRequest = onDismiss,
        title = { M3Text(choice.title) },
        text = {
            val selectedRow = remember { FocusRequester() }
            LaunchedEffect(Unit) { selectedRow.tryFocus() }
            CompositionLocalProvider(TVLocalContentColor provides M3Theme.colorScheme.onSurface) {
                Column(
                    modifier = Modifier.verticalScroll(rememberScrollState()),
                    verticalArrangement = Arrangement.spacedBy(2.dp),
                ) {
                    choice.note?.let {
                        M3Text(it, modifier = Modifier.padding(bottom = 8.dp))
                    }
                    choice.extra?.invoke()
                    choice.options.forEachIndexed { index, name ->
                        val isSelected = index == choice.selected
                        TVListRow(
                            name,
                            {
                                choice.onSelect(index)
                                onDismiss()
                            },
                            if (isSelected) Modifier.focusRequester(selectedRow) else Modifier,
                            leading = choice.leading?.let { leading -> { leading(index) } },
                            trailing =
                                if (isSelected) {
                                    { Icon(Icons.Filled.Check, contentDescription = null) }
                                } else {
                                    null
                                },
                        )
                    }
                }
            }
        },
        confirmButton = {
            M3TextButton(onClick = onDismiss) { M3Text(stringResource(android.R.string.cancel)) }
        },
    )
}

/** The FPS overlay's corner, in the Show FPS dialog: OK switches between top left and top right. */
@Composable
private fun FrameratePositionRow() {
    val context = LocalContext.current
    var right by remember { mutableStateOf(SettingsManager.framerateRight(context)) }
    TVListRow(
        stringResource(R.string.framerate_position),
        {
            right = !right
            SettingsManager.setFramerateRight(context, right)
        },
        supporting = stringResource(if (right) R.string.framerate_position_right else R.string.framerate_position_left),
        icon = Icons.Filled.PictureInPicture,
    )
}

/** A row of a list (games, settings, game options): the theme colour when focused. */
@Composable
internal fun TVListRow(
    headline: String,
    onClick: () -> Unit,
    modifier: Modifier = Modifier,
    supporting: String? = null,
    icon: ImageVector? = null,
    onLongClick: (() -> Unit)? = null,
    interactionSource: MutableInteractionSource? = null,
    enabled: Boolean = true,
    leading: (@Composable BoxScope.() -> Unit)? = null,
    trailing: (@Composable () -> Unit)? = null,
    below: (@Composable () -> Unit)? = null,
    /** Red: something is lost. */
    danger: Boolean = false,
) {
    val colors = MaterialTheme.colorScheme
    ListItem(
        selected = false,
        onClick = onClick,
        onLongClick = onLongClick,
        enabled = enabled,
        modifier = modifier.onMenuKey(onLongClick),
        headlineContent = {
            Text(
                headline,
                fontWeight = FontWeight.SemiBold,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
            )
        },
        supportingContent = supporting?.let { { Text(it, maxLines = 2, overflow = TextOverflow.Ellipsis) } } ?: below,
        leadingContent = leading ?: icon?.let { { Icon(it, contentDescription = null) } },
        trailingContent = trailing,
        shape = ListItemDefaults.shape(ROW_SHAPE),
        scale = ListItemDefaults.scale(focusedScale = 1f),
        colors =
            ListItemDefaults.colors(
                contentColor = if (danger) colors.error else colors.onBackground,
                focusedContainerColor = colors.primary,
                focusedContentColor = colors.onPrimary,
            ),
        interactionSource = interactionSource,
    )
}

private val PANEL_SHAPE = RoundedCornerShape(9.dp)
private val ROW_SHAPE = RoundedCornerShape(6.dp)
