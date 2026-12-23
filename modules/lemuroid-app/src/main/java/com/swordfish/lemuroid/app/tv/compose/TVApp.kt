package com.swordfish.lemuroid.app.tv.compose

import android.app.Activity
import android.content.Context
import android.content.Intent
import android.content.SharedPreferences
import android.net.Uri
import android.widget.Toast.LENGTH_LONG
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.animation.Crossfade
import androidx.compose.animation.core.tween
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.focusGroup
import androidx.compose.foundation.focusable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsFocusedAsState
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyListScope
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.lazy.grid.rememberLazyGridState
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.VolumeUp
import androidx.compose.material.icons.filled.AutoAwesome
import androidx.compose.material.icons.filled.BatterySaver
import androidx.compose.material.icons.filled.Check
import androidx.compose.material.icons.filled.Clear
import androidx.compose.material.icons.filled.Cloud
import androidx.compose.material.icons.filled.CloudSync
import androidx.compose.material.icons.filled.Contrast
import androidx.compose.material.icons.filled.DarkMode
import androidx.compose.material.icons.filled.Download
import androidx.compose.material.icons.filled.Edit
import androidx.compose.material.icons.filled.FastForward
import androidx.compose.material.icons.filled.Favorite
import androidx.compose.material.icons.filled.FavoriteBorder
import androidx.compose.material.icons.filled.Folder
import androidx.compose.material.icons.filled.Gamepad
import androidx.compose.material.icons.filled.Home
import androidx.compose.material.icons.filled.Image
import androidx.compose.material.icons.filled.Info
import androidx.compose.material.icons.filled.Palette
import androidx.compose.material.icons.filled.PictureInPicture
import androidx.compose.material.icons.filled.PlayArrow
import androidx.compose.material.icons.filled.Refresh
import androidx.compose.material.icons.filled.RestartAlt
import androidx.compose.material.icons.filled.Save
import androidx.compose.material.icons.filled.Schedule
import androidx.compose.material.icons.filled.Search
import androidx.compose.material.icons.filled.Settings
import androidx.compose.material.icons.filled.SportsEsports
import androidx.compose.material.icons.filled.Stop
import androidx.compose.material.icons.filled.Timer
import androidx.compose.material.icons.filled.Tune
import androidx.compose.material.icons.filled.Vibration
import androidx.compose.material3.SwitchDefaults
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.SideEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.runtime.snapshotFlow
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.Alignment
import androidx.compose.ui.ExperimentalComposeUiApi
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.focus.FocusDirection
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusProperties
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.focus.focusRestorer
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.RectangleShape
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.input.key.Key
import androidx.compose.ui.input.key.KeyEventType
import androidx.compose.ui.input.key.key
import androidx.compose.ui.input.key.onPreviewKeyEvent
import androidx.compose.ui.input.key.type
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalFocusManager
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.pluralStringResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.core.content.edit
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.viewmodel.compose.viewModel
import androidx.paging.LoadState
import androidx.paging.PagingData
import androidx.paging.PagingSource
import androidx.paging.compose.LazyPagingItems
import androidx.paging.compose.collectAsLazyPagingItems
import androidx.tv.material3.Border
import androidx.tv.material3.Button
import androidx.tv.material3.ButtonDefaults
import androidx.tv.material3.Card
import androidx.tv.material3.CardDefaults
import androidx.tv.material3.DrawerValue
import androidx.tv.material3.Icon
import androidx.tv.material3.ListItem
import androidx.tv.material3.ListItemDefaults
import androidx.tv.material3.MaterialTheme
import androidx.tv.material3.ModalNavigationDrawer
import androidx.tv.material3.NavigationDrawerItem
import androidx.tv.material3.NavigationDrawerItemDefaults
import androidx.tv.material3.Text
import androidx.tv.material3.darkColorScheme
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.gamemenu.framerateModeNames
import com.swordfish.lemuroid.app.mobile.feature.main.CustomNameDialog
import com.swordfish.lemuroid.app.mobile.feature.main.MainRoute
import com.swordfish.lemuroid.app.mobile.feature.main.softCornerLight
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_DEFAULT
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_PRESETS
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_WALLPAPER
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_WALLPAPER_VIVID
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.AppTheme
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LemuroidCoverImage
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LemuroidLayout
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LocalDarkTheme
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.THEME_LIGHT
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.THEME_SYSTEM
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.appColorScheme
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.defaultAppColor
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.rememberStringPreference
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.wallpaperColorsSupported
import com.swordfish.lemuroid.app.shared.GameInteractor
import com.swordfish.lemuroid.app.shared.covers.ArtworkType
import com.swordfish.lemuroid.app.shared.covers.CoverMemory
import com.swordfish.lemuroid.app.shared.library.LibraryIndexScheduler
import com.swordfish.lemuroid.app.shared.savesync.SaveSyncWork
import com.swordfish.lemuroid.app.shared.systems.MetaSystemInfo
import com.swordfish.lemuroid.app.tv.home.TVHomeViewModel
import com.swordfish.lemuroid.app.tv.shared.TVHelper
import com.swordfish.lemuroid.app.utils.android.ComposableLifecycle
import com.swordfish.lemuroid.app.utils.android.settings.booleanPreferenceState
import com.swordfish.lemuroid.app.utils.android.settings.indexPreferenceState
import com.swordfish.lemuroid.app.utils.android.settings.intPreferenceState
import com.swordfish.lemuroid.app.utils.android.stringListResource
import com.swordfish.lemuroid.common.paging.buildFlowPaging
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.MetaSystemID
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.lemuroid.lib.savesync.SaveSyncManager
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.launch
import androidx.compose.material3.AlertDialog as M3AlertDialog
import androidx.compose.material3.CircularProgressIndicator as M3ProgressIndicator
import androidx.compose.material3.LocalContentColor as M3LocalContentColor
import androidx.compose.material3.MaterialTheme as M3Theme
import androidx.compose.material3.OutlinedTextField as M3OutlinedTextField
import androidx.compose.material3.Switch as M3Switch
import androidx.compose.material3.Text as M3Text
import androidx.compose.material3.TextButton as M3TextButton
import androidx.tv.material3.LocalContentColor as TVLocalContentColor

/**
 * NeoBandit: the TV interface, built with Compose for TV (androidx.tv tv-material): a side menu that
 * opens when focused, rows, grids or a list of covers, on the same coloured background as the phone.
 * Its colours come from the app theme (App color, dark or light, pure black), mapped once in
 * [TVTheme]. Focus effects are kept light for weak TVs: a small zoom (drawn on the GPU, no relayout)
 * and an outline in the theme colour, no glow.
 */

private enum class TVSection(
    val icon: ImageVector,
    val label: Int,
) {
    HOME(Icons.Filled.Home, R.string.title_home),
    FAVORITES(Icons.Filled.Favorite, R.string.favorites),
    SYSTEMS(Icons.Filled.SportsEsports, R.string.title_systems),
    SEARCH(Icons.Filled.Search, R.string.title_search),
    SETTINGS(Icons.Filled.Settings, R.string.title_settings),
}

/** What the TV screens need from the activity. */
class TVActions(
    val appContext: Context,
    val gameInteractor: GameInteractor,
    val openSettings: (MainRoute?) -> Unit,
    val chooseRomsFolder: () -> Unit,
    val saveSyncManager: SaveSyncManager,
)

private class GameCallbacks(
    val onGame: (Game) -> Unit,
    val onOptions: (Game) -> Unit,
)

/** The closed side menu (its items fill it) plus a gap; the pages start after it. */
private val CLOSED_MENU_WIDTH = NavigationDrawerItemDefaults.CollapsedDrawerItemWidth + 12.dp
private val HOME_CARD_WIDTH = 150.dp
private val HOME_SMALL_CARD_WIDTH = 110.dp
private val LARGE_CARD_WIDTH = 180.dp
private val SMALL_CARD_WIDTH = 120.dp
private val COVER_SHAPE = RoundedCornerShape(12.dp)

/** The standard Compose for TV zoom for focused cards; drawn on top, the other cards don't move. */
private const val FOCUSED_SCALE = 1.1f

/** Where the focus goes: the side menu, the first game at start, the console just closed. */
private class TVFocus {
    val menuItems = TVSection.entries.associateWith { FocusRequester() }
    var selected = TVSection.HOME

    fun focusMenu() {
        runCatching { menuItems.getValue(selected).requestFocus() }
    }

    val startCard = FocusRequester()
    var menuHasFocus by mutableStateOf(false)
    var startDone by mutableStateOf(false)
    var returnToSystem by mutableStateOf<String?>(null)

    /**
     * While a page is replaced under the focus (a console's games opening or closing), the page area
     * holds the focus until the new page's first item takes it; otherwise Android would hand it to
     * the side menu, which would open (and switch pages).
     */
    val page = FocusRequester()
    var holdingPage by mutableStateOf(false)

    /**
     * The page area had the focus while holding it. Asking for the focus reports "not focused" once
     * before it arrives, so the hold only ends when the focus leaves after having been there.
     */
    var pageHadFocus = false

    fun onPageFocusChanged(
        focused: Boolean,
        hasFocus: Boolean,
    ) {
        if (focused) {
            pageHadFocus = true
        } else if (pageHadFocus || hasFocus) {
            // Left after holding it, or an item in the page took the focus: the hold is over.
            pageHadFocus = false
            holdingPage = false
        }
    }

    fun holdPageFocus() {
        holdingPage = true
        pageHadFocus = false
        // If the page can't take it, nothing is held (the page area must not stay focusable).
        if (runCatching { page.requestFocus() }.getOrDefault(false) != true) holdingPage = false
    }
}

private val LocalTVFocus = staticCompositionLocalOf { TVFocus() }

@Composable
fun TVApp(
    retrogradeDb: RetrogradeDatabase,
    actions: TVActions,
    busy: Flow<Boolean>,
) {
    TVAppTheme {
        TVContent(retrogradeDb, actions, busy)
    }
}

/** The TV interface's theme: the app's theme (dark unless the light theme is chosen) for TV components. */
@Composable
fun TVAppTheme(content: @Composable () -> Unit) {
    val themeChoice by rememberStringPreference(stringResource(R.string.pref_key_theme), THEME_SYSTEM)
    AppTheme(darkTheme = themeChoice != THEME_LIGHT) {
        TVTheme(content)
    }
}

/** The app theme's colours (Material 3) for the TV components, which read their own theme. */
@Composable
private fun TVTheme(content: @Composable () -> Unit) {
    val c = M3Theme.colorScheme
    val tvColors =
        darkColorScheme(
            primary = c.primary,
            onPrimary = c.onPrimary,
            primaryContainer = c.primaryContainer,
            onPrimaryContainer = c.onPrimaryContainer,
            inversePrimary = c.inversePrimary,
            secondary = c.secondary,
            onSecondary = c.onSecondary,
            secondaryContainer = c.secondaryContainer,
            onSecondaryContainer = c.onSecondaryContainer,
            tertiary = c.tertiary,
            onTertiary = c.onTertiary,
            tertiaryContainer = c.tertiaryContainer,
            onTertiaryContainer = c.onTertiaryContainer,
            background = c.background,
            onBackground = c.onBackground,
            surface = c.surface,
            onSurface = c.onSurface,
            surfaceVariant = c.surfaceVariant,
            onSurfaceVariant = c.onSurfaceVariant,
            surfaceTint = c.surfaceTint,
            inverseSurface = c.inverseSurface,
            inverseOnSurface = c.inverseOnSurface,
            error = c.error,
            onError = c.onError,
            errorContainer = c.errorContainer,
            onErrorContainer = c.onErrorContainer,
            border = c.primary,
            borderVariant = c.outlineVariant,
            scrim = c.scrim,
        )
    MaterialTheme(colorScheme = tvColors) {
        CompositionLocalProvider(
            TVLocalContentColor provides c.onBackground,
            M3LocalContentColor provides c.onBackground,
            content = content,
        )
    }
}

@Composable
private fun TVContent(
    retrogradeDb: RetrogradeDatabase,
    actions: TVActions,
    busy: Flow<Boolean>,
) {
    val context = LocalContext.current
    val homeViewModel: TVHomeViewModel =
        viewModel(factory = TVHomeViewModel.Factory(retrogradeDb, context.applicationContext))
    val home by homeViewModel.getViewStates().collectAsState(TVHomeViewModel.HomeViewState())
    val isBusy by busy.collectAsState(false)

    var section by rememberSaveable { mutableStateOf(startSection(context)) }
    var confirmExit by remember { mutableStateOf(false) }
    var openSystem by rememberSaveable { mutableStateOf<String?>(null) }
    // Kept when the app is closed in the background (e.g. while the cover picker is open).
    var optionsFor by rememberSaveable { mutableStateOf<Game?>(null) }

    val focus = remember { TVFocus() }

    // Back: closes a console's games (back to its tile), then goes to the side menu, then asks before
    // leaving the app. Later handlers take precedence.
    BackHandler(enabled = openSystem == null && focus.menuHasFocus) {
        confirmExit = true
    }
    BackHandler(enabled = openSystem == null && !focus.menuHasFocus) {
        focus.focusMenu()
    }
    BackHandler(enabled = openSystem != null) {
        focus.holdPageFocus()
        focus.returnToSystem = openSystem
        openSystem = null
    }

    val callbacks =
        remember(actions) { GameCallbacks({ actions.gameInteractor.onGamePlay(it) }, { optionsFor = it }) }

    CompositionLocalProvider(LocalTVFocus provides focus) {
        Box(modifier = Modifier.fillMaxSize().softCornerLight()) {
            SideMenu(
                selected = section,
                onSelected = { item, clicked ->
                    focus.startDone = true
                    // Systems chosen again from a console's games goes back to the consoles.
                    if (item != section || (clicked && item == TVSection.SYSTEMS && openSystem != null)) {
                        if (item == TVSection.SYSTEMS) focus.returnToSystem = openSystem
                        openSystem = null
                    }
                    section = item
                },
            ) {
                Box(
                    modifier =
                        Modifier
                            .fillMaxSize()
                            .padding(start = CLOSED_MENU_WIDTH)
                            .onFocusChanged { focus.onPageFocusChanged(it.isFocused, it.hasFocus) }
                            .focusProperties { canFocus = focus.holdingPage }
                            .focusRequester(focus.page)
                            .focusable(),
                ) {
                    SectionPage(section, openSystem, home, retrogradeDb, callbacks, actions) { system ->
                        // A console opened from Home shows its games in Systems.
                        if (!focus.menuHasFocus) focus.holdPageFocus()
                        openSystem = system
                        if (system != null) section = TVSection.SYSTEMS
                    }
                    if (isBusy || home.scanInProgress) {
                        Row(
                            modifier = Modifier.align(Alignment.BottomEnd).padding(24.dp),
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.spacedBy(8.dp),
                        ) {
                            if (home.scanInProgress) {
                                Text(stringResource(R.string.tv_scanning), style = MaterialTheme.typography.labelLarge)
                            }
                            M3ProgressIndicator(modifier = Modifier.size(20.dp), strokeWidth = 2.dp)
                        }
                    }
                }
            }
        }
    }

    optionsFor?.let { game ->
        GameOptionsDialog(game, actions.gameInteractor) { optionsFor = null }
    }
    if (confirmExit) {
        ExitDialog(onExit = { (context as? Activity)?.finish() }) { confirmExit = false }
    }
}

/** The Start screen setting (Home, Favorites or Systems). */
private fun startSection(context: Context): TVSection {
    val value =
        SharedPreferencesHelper
            .getSharedPreferences(context.applicationContext)
            .getString(context.getString(R.string.pref_key_start_screen), "home")
    return when (value) {
        "favorites" -> TVSection.FAVORITES
        "systems" -> TVSection.SYSTEMS
        else -> TVSection.HOME
    }
}

@Composable
private fun ExitDialog(
    onExit: () -> Unit,
    onDismiss: () -> Unit,
) {
    val exitButton = remember { FocusRequester() }
    LaunchedEffect(Unit) {
        delay(START_FOCUS_DELAY_MS)
        runCatching { exitButton.requestFocus() }
    }
    M3AlertDialog(
        onDismissRequest = onDismiss,
        title = { M3Text(stringResource(R.string.tv_exit_title)) },
        confirmButton = {
            M3TextButton(onClick = onExit, modifier = Modifier.focusRequester(exitButton)) {
                M3Text(stringResource(R.string.tv_exit))
            }
        },
        dismissButton = {
            M3TextButton(onClick = onDismiss) { M3Text(stringResource(android.R.string.cancel)) }
        },
    )
}

@Composable
private fun SectionPage(
    section: TVSection,
    openSystem: String?,
    home: TVHomeViewModel.HomeViewState,
    retrogradeDb: RetrogradeDatabase,
    callbacks: GameCallbacks,
    actions: TVActions,
    onOpenSystem: (String?) -> Unit,
) {
    // Favorites stay loaded while switching pages, so coming back to them shows the games at once.
    val scope = rememberCoroutineScope()
    val favorites =
        remember { buildFlowPaging(PAGE_SIZE, scope) { retrogradeDb.gameDao().selectFavorites() } }
    when (section) {
        TVSection.HOME -> {
            HomeScreen(home, callbacks, actions)
        }

        TVSection.FAVORITES -> {
            val games = favorites
            GamesPage(stringResource(R.string.favorites), TVLayoutKey.FAVORITES, games, callbacks)
        }

        TVSection.SYSTEMS -> {
            val system = openSystem?.let { name -> MetaSystemID.entries.firstOrNull { it.name == name } }
            if (system == null) {
                SystemsScreen(home.metaSystems) { onOpenSystem(it.name) }
            } else {
                val games =
                    rememberPagedGames(system) {
                        val ids = system.systemIDs.map { it.dbname }
                        if (ids.size == 1) {
                            retrogradeDb.gameDao().selectBySystem(ids[0])
                        } else {
                            retrogradeDb.gameDao().selectBySystems(ids)
                        }
                    }
                GamesPage(
                    stringResource(system.titleResId),
                    TVLayoutKey.SYSTEM_GAMES,
                    games,
                    callbacks,
                    autoFocus = true,
                )
            }
        }

        TVSection.SEARCH -> {
            SearchScreen(retrogradeDb, callbacks)
        }

        TVSection.SETTINGS -> {
            SettingsScreen(home, actions)
        }
    }
}

/**
 * The side menu: icons only, opening over the page (with its names) while it has the focus, as on
 * Google TV. Pages switch while moving up and down it, after a short pause.
 */
@OptIn(ExperimentalComposeUiApi::class)
@Composable
private fun SideMenu(
    selected: TVSection,
    onSelected: (TVSection, Boolean) -> Unit,
    content: @Composable () -> Unit,
) {
    val focus = LocalTVFocus.current
    val focusManager = LocalFocusManager.current
    val scope = rememberCoroutineScope()

    // A click closes the menu and passes the focus to the page, once its first items are there.
    fun focusPage() {
        scope.launch {
            repeat(PAGE_FOCUS_TRIES) {
                delay(PAGE_FOCUS_DELAY_MS)
                if (!focus.menuHasFocus) return@launch
                focusManager.moveFocus(FocusDirection.Right)
            }
        }
    }
    // After composing, not during it (composition may run more than once, or be thrown away).
    SideEffect { focus.selected = selected }
    LaunchedEffect(Unit) {
        focus.focusMenu()
        // Another start screen (Settings): its page takes the focus, as Home's first game does.
        if (selected != TVSection.HOME) {
            focus.startDone = true
            focusPage()
        }
    }

    // The page follows the focus while it moves through the menu, after a short pause so moving fast
    // through it doesn't build every page on the way. Only Up and Down in the menu switch: the switch
    // happens when the key is let go, on the item the focus is then on (the focus arriving in the
    // menu, from the page or on start, switches nothing). The menu reports losing the focus for an
    // instant while it moves from item to item, so nothing here is reset on that.
    var menuFocusItem by remember { mutableStateOf<TVSection?>(null) }
    var switchTo by remember { mutableStateOf<TVSection?>(null) }
    var switchRequest by remember { mutableIntStateOf(0) }
    val currentSelected by rememberUpdatedState(selected)
    val currentOnSelected by rememberUpdatedState(onSelected)
    LaunchedEffect(switchRequest) {
        val target = switchTo ?: return@LaunchedEffect
        delay(SECTION_SWITCH_DELAY_MS)
        if (target == currentSelected || !focus.menuHasFocus || menuFocusItem != target) return@LaunchedEffect
        focus.startDone = true
        currentOnSelected(target, false)
    }
    val colors = MaterialTheme.colorScheme

    ModalNavigationDrawer(
        scrimBrush = SolidColor(colors.scrim.copy(alpha = 0.4f)),
        drawerContent = { value ->
            val open = value == DrawerValue.Open
            Column(
                modifier =
                    Modifier
                        .fillMaxHeight()
                        .background(if (open) colors.surface else colors.surface.copy(alpha = 0.35f))
                        .padding(vertical = 32.dp)
                        .onFocusChanged { focus.menuHasFocus = it.hasFocus }
                        .onPreviewKeyEvent { event ->
                            if (event.type == KeyEventType.KeyUp &&
                                (event.key == Key.DirectionUp || event.key == Key.DirectionDown)
                            ) {
                                switchTo = menuFocusItem
                                switchRequest++
                            }
                            false
                        }
                        // NeoBandit: entering the menu (from any page, any row) always lands on the
                        // open page's item, not the one nearest to where the cursor was.
                        .focusProperties {
                            onEnter = {
                                val target = focus.menuItems.getValue(selected)
                                if (!target.requestFocus()) cancelFocusChange()
                            }
                        }.focusGroup(),
                verticalArrangement = Arrangement.spacedBy(6.dp),
            ) {
                // The app icon, centred above the menu's icons.
                Row(
                    modifier = Modifier.height(48.dp).padding(start = APP_ICON_START),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(12.dp),
                ) {
                    AppIcon(APP_ICON_SIZE)
                    if (open) {
                        Text(
                            text = stringResource(R.string.lemuroid_name),
                            style = MaterialTheme.typography.titleLarge,
                            color = colors.onSurface,
                            maxLines = 1,
                        )
                    }
                }
                TVSection.entries.forEach { item ->
                    NavigationDrawerItem(
                        selected = item == selected,
                        onClick = {
                            onSelected(item, true)
                            focusPage()
                        },
                        leadingContent = { Icon(item.icon, contentDescription = null) },
                        modifier =
                            Modifier
                                .focusRequester(focus.menuItems.getValue(item))
                                .onFocusChanged {
                                    if (it.isFocused) {
                                        menuFocusItem = item
                                    } else if (menuFocusItem == item) {
                                        menuFocusItem = null
                                    }
                                },
                        // Square bars across the whole menu, without zoom.
                        shape = NavigationDrawerItemDefaults.shape(RectangleShape),
                        scale = NavigationDrawerItemDefaults.scale(focusedScale = 1f),
                        colors =
                            NavigationDrawerItemDefaults.colors(
                                contentColor = colors.onSurface,
                                // Only the cursor is marked, and only while the menu is open: the closed
                                // menu shows no highlight (at start it holds the focus while Home loads).
                                focusedContainerColor = if (open) colors.primary else Color.Transparent,
                                focusedContentColor = if (open) colors.onPrimary else colors.onSurface,
                                focusedSelectedContainerColor = if (open) colors.primary else Color.Transparent,
                                focusedSelectedContentColor = if (open) colors.onPrimary else colors.onSurface,
                                selectedContainerColor = Color.Transparent,
                                selectedContentColor = colors.onSurface,
                            ),
                    ) {
                        Text(stringResource(item.label), maxLines = 1)
                    }
                }
            }
        },
        content = content,
    )
}

/** The launcher icon (its background and Lemuroid on top), round. */
@Composable
private fun AppIcon(size: Dp) {
    Box(modifier = Modifier.size(size).clip(CircleShape)) {
        Image(
            painter = painterResource(R.mipmap.lemuroid_launcher_background),
            contentDescription = null,
            modifier = Modifier.fillMaxSize(),
            contentScale = ContentScale.Crop,
        )
        // An adaptive icon's foreground is drawn 1.5 times bigger than the part a launcher shows.
        Image(
            painter = painterResource(R.drawable.lemuroid_launcher_foreground),
            contentDescription = null,
            modifier = Modifier.fillMaxSize().graphicsLayer(scaleX = 1.5f, scaleY = 1.5f),
        )
    }
}

private val APP_ICON_SIZE = 32.dp

/** Half a menu item (where its icon is centred) less half the app icon. */
private val APP_ICON_START = NavigationDrawerItemDefaults.CollapsedDrawerItemWidth / 2 - APP_ICON_SIZE / 2

/**
 * The page's view (large tiles, small tiles, list), in its header at the top right. It never takes the
 * focus straight from the side menu (it sits level with the menu's first items): entering a page goes
 * to its content, and the button is reached with Up from there.
 */
@Composable
private fun ViewButton(key: TVLayoutKey) {
    val context = LocalContext.current
    val focus = LocalTVFocus.current
    val layout = rememberTVLayout(key)
    ActionButton(
        stringResource(layout.labelId),
        modifier = Modifier.focusProperties { canFocus = !focus.menuHasFocus },
        icon = layout.icon,
    ) { nextTVLayout(context, key, layout) }
}

@OptIn(ExperimentalComposeUiApi::class)
@Composable
private fun HomeScreen(
    home: TVHomeViewModel.HomeViewState,
    callbacks: GameCallbacks,
    actions: TVActions,
) {
    // At start the first game takes the focus, so the page is in view, not the open menu.
    val focus = LocalTVFocus.current
    val firstRow =
        when {
            home.recentGames.isNotEmpty() -> "recents"
            home.favoritesGames.isNotEmpty() -> "favorites"
            else -> null
        }
    LaunchedEffect(firstRow) {
        if (firstRow != null && !focus.startDone) {
            delay(START_FOCUS_DELAY_MS) // the row's first card is laid out by then
            if (!focus.startDone && focus.menuHasFocus) runCatching { focus.startCard.requestFocus() }
        }
        if (firstRow != null) focus.startDone = true
    }

    fun first(row: String) = if (row == firstRow) Modifier.focusRequester(focus.startCard) else Modifier

    // The view button sits beside the first row's title.
    fun viewButton(row: String): (@Composable () -> Unit)? =
        if (row == firstRow) {
            { ViewButton(TVLayoutKey.HOME) }
        } else {
            null
        }
    val cardWidth =
        if (rememberTVLayout(TVLayoutKey.HOME) == LemuroidLayout.TILES_SMALL) HOME_SMALL_CARD_WIDTH else HOME_CARD_WIDTH
    LazyColumn(
        modifier = Modifier.fillMaxSize().focusRestorer(),
        contentPadding = PaddingValues(vertical = 28.dp),
        verticalArrangement = Arrangement.spacedBy(20.dp),
    ) {
        if (home.recentGames.isNotEmpty()) {
            item(
                "recents",
            ) {
                GameRow(
                    R.string.tv_home_section_recents,
                    home.recentGames,
                    cardWidth,
                    callbacks,
                    first("recents"),
                    viewButton("recents"),
                )
            }
        }
        if (home.favoritesGames.isNotEmpty()) {
            item(
                "favorites",
            ) {
                GameRow(
                    R.string.favorites,
                    home.favoritesGames,
                    cardWidth,
                    callbacks,
                    first("favorites"),
                    viewButton("favorites"),
                )
            }
        }
        if (firstRow == null && home.metaSystems.isNotEmpty()) {
            item("nothing") {
                Text(
                    stringResource(R.string.tv_home_nothing_yet),
                    modifier = Modifier.padding(horizontal = 32.dp),
                    style = MaterialTheme.typography.titleMedium,
                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
            }
        }
        if (home.loaded && home.metaSystems.isEmpty() && !home.scanInProgress && !home.indexInProgress) {
            item("empty") {
                Column(
                    modifier = Modifier.padding(horizontal = 32.dp),
                    verticalArrangement = Arrangement.spacedBy(16.dp),
                ) {
                    Text(stringResource(R.string.tv_library_empty), style = MaterialTheme.typography.titleMedium)
                    Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                        ActionButton(
                            stringResource(R.string.tv_choose_roms_folder),
                            icon = Icons.Filled.Folder,
                            onClick = actions.chooseRomsFolder,
                        )
                        ActionButton(stringResource(R.string.rescan), icon = Icons.Filled.Refresh) {
                            LibraryIndexScheduler.scheduleLibrarySync(actions.appContext)
                        }
                    }
                }
            }
        }
    }
}

/** Room above and below a row for the focused card's zoom. */
private val ROW_PADDING = PaddingValues(horizontal = 32.dp, vertical = 10.dp)

@OptIn(ExperimentalComposeUiApi::class)
@Composable
private fun GameRow(
    title: Int,
    games: List<Game>,
    cardWidth: Dp,
    callbacks: GameCallbacks,
    firstModifier: Modifier = Modifier,
    trailing: (@Composable () -> Unit)? = null,
) {
    RowSection(title, trailing) {
        // A game played moves to the front of its row (Recents): the row follows, so the focus that
        // went with it stays on screen.
        val rowState = rememberLazyListState()
        val firstId = games.firstOrNull()?.id
        LaunchedEffect(firstId) { if (firstId != null) rowState.scrollToItem(0) }
        LazyRow(
            modifier = Modifier.focusRestorer(),
            state = rowState,
            contentPadding = ROW_PADDING,
            horizontalArrangement = Arrangement.spacedBy(16.dp),
        ) {
            itemsIndexed(games, key = { _, it -> it.id }) { index, game ->
                GameCard(game, cardWidth, callbacks, if (index == 0) firstModifier else Modifier)
            }
        }
    }
}

@Composable
private fun RowSection(
    title: Int,
    trailing: (@Composable () -> Unit)? = null,
    content: @Composable () -> Unit,
) {
    Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
        Row(
            modifier = Modifier.fillMaxWidth().padding(horizontal = 32.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Text(
                text = stringResource(title),
                style = MaterialTheme.typography.titleMedium,
                modifier = Modifier.weight(1f),
            )
            trailing?.invoke()
        }
        content()
    }
}

/** The remote's Menu key opens the game options, like a long press. */
private fun Modifier.onMenuKey(action: (() -> Unit)?): Modifier =
    if (action == null) {
        this
    } else {
        onPreviewKeyEvent { event ->
            if (event.key == Key.Menu && event.type == KeyEventType.KeyUp) {
                action()
                true
            } else {
                false
            }
        }
    }

/**
 * A tile: a TV card with the artwork (rounded, zooming a little and outlined in the theme colour
 * when focused), with its texts below.
 */
@Composable
private fun FocusTile(
    width: Dp,
    onClick: () -> Unit,
    onLongClick: (() -> Unit)? = null,
    modifier: Modifier = Modifier,
    artwork: @Composable (Modifier) -> Unit,
    texts: @Composable () -> Unit,
) {
    val interaction = remember { MutableInteractionSource() }
    val focused by interaction.collectIsFocusedAsState()
    val colors = MaterialTheme.colorScheme
    Column(
        modifier = Modifier.width(width).onMenuKey(onLongClick),
        verticalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        Card(
            onClick = onClick,
            onLongClick = onLongClick,
            modifier = modifier.fillMaxWidth().aspectRatio(1f),
            shape = CardDefaults.shape(COVER_SHAPE),
            colors = CardDefaults.colors(containerColor = colors.surfaceVariant),
            scale = CardDefaults.scale(focusedScale = FOCUSED_SCALE),
            border =
                CardDefaults.border(
                    focusedBorder = Border(BorderStroke(3.dp, colors.primary), shape = COVER_SHAPE),
                ),
            // Glow off for now (a decision for later; tv-material only draws it on Android 9+).
            glow = CardDefaults.glow(),
            interactionSource = interaction,
        ) {
            artwork(Modifier.fillMaxSize())
        }
        Column(modifier = Modifier.padding(horizontal = 4.dp)) {
            val textColor = if (focused) colors.primary else colors.onBackground
            CompositionLocalProvider(TVLocalContentColor provides textColor) {
                texts()
            }
        }
    }
}

@Composable
private fun GameCard(
    game: Game,
    width: Dp,
    callbacks: GameCallbacks,
    modifier: Modifier = Modifier,
) {
    FocusTile(
        width = width,
        onClick = { callbacks.onGame(game) },
        onLongClick = { callbacks.onOptions(game) },
        modifier = modifier,
        artwork = { LemuroidCoverImage(modifier = it, game = game) },
    ) {
        Text(
            text = game.displayName(),
            style = MaterialTheme.typography.bodyMedium,
            maxLines = 1,
            overflow = TextOverflow.Ellipsis,
        )
    }
}

@Composable
private fun SystemCard(
    system: MetaSystemInfo,
    width: Dp,
    modifier: Modifier = Modifier,
    onClick: () -> Unit,
) {
    val context = LocalContext.current
    FocusTile(
        width = width,
        onClick = onClick,
        modifier = modifier,
        artwork = {
            Box(modifier = it, contentAlignment = Alignment.Center) {
                Image(
                    painter = painterResource(system.metaSystem.imageResId),
                    contentDescription = null,
                    modifier = Modifier.fillMaxSize().padding(16.dp),
                )
            }
        },
    ) {
        Text(
            text = system.getName(context),
            style = MaterialTheme.typography.bodyMedium,
            maxLines = 1,
            overflow = TextOverflow.Ellipsis,
        )
        Text(
            text = pluralStringResource(R.plurals.tv_games_count, system.count, system.count),
            style = MaterialTheme.typography.labelMedium,
            color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
    }
}

/** A TV button in the theme colour when focused. */
@Composable
private fun ActionButton(
    text: String,
    modifier: Modifier = Modifier,
    icon: ImageVector? = null,
    onClick: () -> Unit,
) {
    val colors = MaterialTheme.colorScheme
    Button(
        onClick = onClick,
        modifier = modifier,
        scale = ButtonDefaults.scale(focusedScale = FOCUSED_SCALE),
        colors =
            ButtonDefaults.colors(
                containerColor = colors.surfaceVariant,
                contentColor = colors.onSurface,
                focusedContainerColor = colors.primary,
                focusedContentColor = colors.onPrimary,
            ),
    ) {
        if (icon != null) {
            Icon(icon, contentDescription = null, modifier = Modifier.size(20.dp))
            Spacer(Modifier.width(8.dp))
        }
        Text(text = text, style = MaterialTheme.typography.titleSmall)
    }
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
) {
    val colors = MaterialTheme.colorScheme
    ListItem(
        selected = false,
        onClick = onClick,
        onLongClick = onLongClick,
        enabled = enabled,
        modifier = modifier.onMenuKey(onLongClick),
        headlineContent = { Text(headline, maxLines = 1, overflow = TextOverflow.Ellipsis) },
        supportingContent = supporting?.let { { Text(it, maxLines = 2, overflow = TextOverflow.Ellipsis) } } ?: below,
        leadingContent = leading ?: icon?.let { { Icon(it, contentDescription = null) } },
        trailingContent = trailing,
        shape = ListItemDefaults.shape(RoundedCornerShape(10.dp)),
        colors =
            ListItemDefaults.colors(
                contentColor = colors.onBackground,
                focusedContainerColor = colors.primary,
                focusedContentColor = colors.onPrimary,
            ),
        interactionSource = interactionSource,
    )
}

/** NeoBandit: the layout each TV page uses (large tiles, small tiles or a list), remembered per page. */
private enum class TVLayoutKey(
    val preferenceKey: String,
    val default: LemuroidLayout,
    val tilesOnly: Boolean = false,
) {
    HOME("tv_view_layout_home", LemuroidLayout.TILES_LARGE, tilesOnly = true),
    FAVORITES("tv_view_layout_favorites", LemuroidLayout.TILES_LARGE),
    SYSTEMS("tv_view_layout_systems", LemuroidLayout.TILES_LARGE, tilesOnly = true),
    SYSTEM_GAMES("tv_view_layout_system_games", LemuroidLayout.TILES_LARGE),
    SEARCH("tv_view_layout_search", LemuroidLayout.LIST),
}

@Composable
private fun rememberTVLayout(key: TVLayoutKey): LemuroidLayout {
    val context = LocalContext.current
    val preferences = remember { SharedPreferencesHelper.getSharedPreferences(context.applicationContext) }

    fun read(prefs: SharedPreferences) =
        prefs
            .getString(key.preferenceKey, null)
            ?.let { name -> key.layouts().firstOrNull { it.name == name } }
            ?: key.default
    var layout by remember(key) { mutableStateOf(read(preferences)) }
    DisposableEffect(key) {
        val listener =
            SharedPreferences.OnSharedPreferenceChangeListener { prefs, changed ->
                if (changed == key.preferenceKey || changed == null) layout = read(prefs)
            }
        preferences.registerOnSharedPreferenceChangeListener(listener)
        onDispose { preferences.unregisterOnSharedPreferenceChangeListener(listener) }
    }
    return layout
}

private fun TVLayoutKey.layouts(): List<LemuroidLayout> =
    if (tilesOnly) listOf(LemuroidLayout.TILES_LARGE, LemuroidLayout.TILES_SMALL) else LemuroidLayout.entries

private fun nextTVLayout(
    context: Context,
    key: TVLayoutKey,
    current: LemuroidLayout,
) {
    val layouts = key.layouts()
    val next = layouts[(layouts.indexOf(current) + 1) % layouts.size]
    SharedPreferencesHelper.getSharedPreferences(context.applicationContext).edit {
        putString(key.preferenceKey, next.name)
    }
}

private fun systemName(
    context: Context,
    game: Game,
): String = runCatching { context.getString(GameSystem.findById(game.systemId).titleResId) }.getOrDefault("")

/** A page of games: a header (title and view button), then the games in the chosen layout. */
@Composable
private fun GamesPage(
    title: String,
    layoutKey: TVLayoutKey,
    gamesFlow: Flow<androidx.paging.PagingData<Game>>,
    callbacks: GameCallbacks,
    autoFocus: Boolean = false,
    header: (@Composable () -> Unit)? = null,
) {
    val games = gamesFlow.collectAsLazyPagingItems()
    val layout = rememberTVLayout(layoutKey)

    // [autoFocus]: the first game takes the focus once the page has games (a console's games, opened
    // from its tile), so the focus never falls back on the side menu.
    val firstGame = remember { FocusRequester() }
    var focusedOnce by remember { mutableStateOf(false) }
    LaunchedEffect(games.itemCount > 0) {
        if (autoFocus && !focusedOnce && games.itemCount > 0) {
            focusedOnce = true
            // The first card is laid out a frame or more after the games arrive (slow TVs: later).
            repeat(FIRST_GAME_FOCUS_TRIES) {
                if (runCatching { firstGame.requestFocus() }.isSuccess) return@LaunchedEffect
                delay(FIRST_GAME_FOCUS_DELAY_MS)
            }
        }
    }

    Column(modifier = Modifier.fillMaxSize()) {
        Row(
            modifier = Modifier.fillMaxWidth().padding(start = 32.dp, end = 32.dp, top = 28.dp, bottom = 4.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(16.dp),
        ) {
            if (header != null) {
                Box(modifier = Modifier.weight(1f)) { header() }
            } else {
                Text(
                    text = title,
                    style = MaterialTheme.typography.headlineSmall,
                    modifier = Modifier.weight(1f),
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis,
                )
            }
            ViewButton(layoutKey)
        }
        // Not while the games are still loading ("no games" would flash first).
        if (games.itemCount == 0 && games.loadState.refresh is LoadState.NotLoading) {
            Text(
                text = stringResource(R.string.empty_view_default),
                modifier = Modifier.padding(32.dp),
                color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
        }
        when (layout) {
            LemuroidLayout.LIST -> GamesList(games, callbacks, firstGame)
            LemuroidLayout.TILES_SMALL -> GamesGrid(games, SMALL_CARD_WIDTH, callbacks, firstGame)
            LemuroidLayout.TILES_LARGE -> GamesGrid(games, LARGE_CARD_WIDTH, callbacks, firstGame)
        }
    }
}

@OptIn(ExperimentalComposeUiApi::class)
@Composable
private fun GamesGrid(
    games: LazyPagingItems<Game>,
    cardWidth: Dp,
    callbacks: GameCallbacks,
    firstGame: FocusRequester,
) {
    val state = rememberLazyGridState()
    PrefetchCovers(games) {
        state.layoutInfo.visibleItemsInfo
            .lastOrNull()
            ?.index ?: 0
    }
    LazyVerticalGrid(
        columns = GridCells.Adaptive(cardWidth + 16.dp),
        state = state,
        modifier = Modifier.fillMaxSize().focusRestorer(),
        contentPadding = PaddingValues(start = 32.dp, end = 32.dp, top = 16.dp, bottom = 32.dp),
        verticalArrangement = Arrangement.spacedBy(20.dp),
        horizontalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        items(games.itemCount, key = { index -> games.peek(index)?.id ?: -index }) { index ->
            games[index]?.let { game ->
                GameCard(
                    game,
                    cardWidth,
                    callbacks,
                    if (index == 0) Modifier.focusRequester(firstGame) else Modifier,
                )
            }
        }
    }
}

/**
 * The list layout: names on the left, the focused game's artwork big on the right, which suits a
 * TV's wide screen.
 */
@OptIn(ExperimentalComposeUiApi::class)
@Composable
private fun GamesList(
    games: LazyPagingItems<Game>,
    callbacks: GameCallbacks,
    firstGame: FocusRequester,
) {
    val context = LocalContext.current
    val lowEnd = remember { TVHelper.isLowEndTV(context) }
    // Forgotten when the list changes (another search), and checked against the list (a game gone
    // from Favorites), so the big cover never shows a game no longer listed.
    var focusedGame by remember(games) { mutableStateOf<Game?>(null) }
    var focusedIndex by remember(games) { mutableIntStateOf(0) }
    val listed = focusedGame?.takeIf { focusedIndex < games.itemCount && games.peek(focusedIndex)?.id == it.id }
    val shown = listed ?: if (games.itemCount > 0) games.peek(0) else null

    val state = rememberLazyListState()
    // The big cover follows the focus: the next few games' covers are loaded ahead, at its size.
    PrefetchCovers(games, big = true) { focusedIndex }
    Row(modifier = Modifier.fillMaxSize()) {
        LazyColumn(
            state = state,
            modifier = Modifier.weight(1f).fillMaxHeight().focusRestorer(),
            contentPadding = PaddingValues(start = 24.dp, end = 16.dp, top = 8.dp, bottom = 32.dp),
            verticalArrangement = Arrangement.spacedBy(2.dp),
        ) {
            items(games.itemCount, key = { index -> games.peek(index)?.id ?: -index }) { index ->
                val game = games[index] ?: return@items
                val interaction = remember { MutableInteractionSource() }
                val focused by interaction.collectIsFocusedAsState()
                LaunchedEffect(focused) {
                    if (focused) {
                        focusedGame = game
                        focusedIndex = index
                    }
                }
                TVListRow(
                    headline = game.displayName(),
                    supporting = systemName(context, game),
                    onClick = { callbacks.onGame(game) },
                    onLongClick = { callbacks.onOptions(game) },
                    modifier = if (index == 0) Modifier.focusRequester(firstGame) else Modifier,
                    interactionSource = interaction,
                )
            }
        }
        Column(
            modifier = Modifier.weight(0.8f).fillMaxHeight().padding(end = 32.dp, top = 8.dp, bottom = 32.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp),
        ) {
            shown?.let { game ->
                Box(
                    modifier =
                        Modifier
                            .fillMaxWidth()
                            .aspectRatio(1f)
                            .background(MaterialTheme.colorScheme.primary, COVER_SHAPE)
                            .padding(3.dp)
                            .background(MaterialTheme.colorScheme.surfaceVariant, COVER_SHAPE)
                            .clip(COVER_SHAPE),
                ) {
                    // A short crossfade between covers while moving through the list (not on low-end TVs).
                    if (lowEnd) {
                        LemuroidCoverImage(modifier = Modifier.fillMaxSize(), game = game, tvBig = true)
                    } else {
                        Crossfade(targetState = game, animationSpec = tween(COVER_CROSSFADE_MS), label = "cover") {
                            LemuroidCoverImage(modifier = Modifier.fillMaxSize(), game = it, tvBig = true)
                        }
                    }
                }
                Text(
                    text = game.displayName(),
                    style = MaterialTheme.typography.titleMedium,
                    maxLines = 2,
                    overflow = TextOverflow.Ellipsis,
                )
                Text(
                    text = systemName(context, game),
                    style = MaterialTheme.typography.labelLarge,
                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
            }
        }
    }
}

/** Covers of the games just below the screen are loaded ahead, so they show at once when scrolled to. */
@Composable
private fun PrefetchCovers(
    games: LazyPagingItems<Game>,
    big: Boolean = false,
    lastVisible: () -> Int,
) {
    val context = LocalContext.current
    val count =
        remember {
            when {
                big -> BIG_COVER_PREFETCH_AHEAD
                TVHelper.isLowEndTV(context) -> LOW_END_PREFETCH_AHEAD
                else -> PREFETCH_AHEAD
            }
        }
    LaunchedEffect(games) {
        snapshotFlow(lastVisible).distinctUntilChanged().collect { last ->
            val ahead = (last + 1..last + count).filter { it < games.itemCount }
            CoverMemory.prefetch(context.applicationContext, ahead.mapNotNull { games.peek(it) }, big)
        }
    }
}

/**
 * Games paged from [source], for as long as [key] stays the same: the pager (and its database
 * query) stops when the key changes or the page closes, instead of running on in the background.
 */
@Composable
private fun rememberPagedGames(
    key: Any?,
    source: () -> PagingSource<Int, Game>,
): Flow<PagingData<Game>> {
    val scope = remember(key) { CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate) }
    DisposableEffect(scope) { onDispose { scope.cancel() } }
    return remember(scope) { buildFlowPaging(PAGE_SIZE, scope, source) }
}

/** Back from a console's games puts the focus back on its tile (or row). */
@Composable
private fun returnFocusModifier(system: MetaSystemInfo): Modifier {
    val focus = LocalTVFocus.current
    val returning = focus.returnToSystem == system.metaSystem.name
    val requester = remember { FocusRequester() }
    if (returning) {
        LaunchedEffect(Unit) {
            delay(START_FOCUS_DELAY_MS)
            runCatching { requester.requestFocus() }
            focus.returnToSystem = null
        }
    }
    return if (returning) Modifier.focusRequester(requester) else Modifier
}

@OptIn(ExperimentalComposeUiApi::class)
@Composable
private fun SystemsScreen(
    systems: List<MetaSystemInfo>,
    onSystem: (MetaSystemID) -> Unit,
) {
    val layout = rememberTVLayout(TVLayoutKey.SYSTEMS)
    Column(modifier = Modifier.fillMaxSize()) {
        Row(
            modifier = Modifier.fillMaxWidth().padding(start = 32.dp, end = 32.dp, top = 28.dp, bottom = 4.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Text(
                text = stringResource(R.string.title_systems),
                style = MaterialTheme.typography.headlineSmall,
                modifier = Modifier.weight(1f),
            )
            ViewButton(TVLayoutKey.SYSTEMS)
        }
        val width = if (layout == LemuroidLayout.TILES_SMALL) SMALL_CARD_WIDTH else LARGE_CARD_WIDTH
        // Back from a console's games: its tile is scrolled into view first, so it can take the focus.
        val focus = LocalTVFocus.current
        val gridState = rememberLazyGridState()
        LaunchedEffect(systems.isNotEmpty()) {
            val name = focus.returnToSystem ?: return@LaunchedEffect
            if (systems.isEmpty()) return@LaunchedEffect
            val index = systems.indexOfFirst { it.metaSystem.name == name }
            if (index >= 0) gridState.scrollToItem(index) else focus.returnToSystem = null
        }
        LazyVerticalGrid(
            columns = GridCells.Adaptive(width + 16.dp),
            state = gridState,
            modifier = Modifier.fillMaxSize().focusRestorer(),
            contentPadding = PaddingValues(start = 32.dp, end = 32.dp, top = 16.dp, bottom = 32.dp),
            verticalArrangement = Arrangement.spacedBy(20.dp),
            horizontalArrangement = Arrangement.spacedBy(16.dp),
        ) {
            items(systems, key = { it.metaSystem.name }) { system ->
                SystemCard(system, width, returnFocusModifier(system)) { onSystem(system.metaSystem) }
            }
        }
    }
}

@Composable
private fun SearchScreen(
    retrogradeDb: RetrogradeDatabase,
    callbacks: GameCallbacks,
) {
    var query by rememberSaveable { mutableStateOf("") }
    // The search runs once typing pauses, not on every letter.
    var searched by rememberSaveable { mutableStateOf(query) }
    LaunchedEffect(query) {
        if (query.isNotEmpty()) delay(SEARCH_DEBOUNCE_MS)
        searched = query
    }
    val games = rememberPagedGames(searched) { retrogradeDb.gameSearchDao().search(searched) }
    GamesPage(stringResource(R.string.title_search), TVLayoutKey.SEARCH, games, callbacks) {
        M3OutlinedTextField(
            value = query,
            onValueChange = { query = it },
            singleLine = true,
            placeholder = { M3Text(stringResource(R.string.tv_search_hint)) },
            leadingIcon = { androidx.compose.material3.Icon(Icons.Filled.Search, contentDescription = null) },
            modifier = Modifier.width(480.dp),
        )
    }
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
 * The TV's own settings: the ones most used from a sofa, by category in the order of All settings
 * (which has everything else, just above About). They change the same preferences.
 */
@OptIn(ExperimentalComposeUiApi::class)
@Composable
private fun SettingsScreen(
    home: TVHomeViewModel.HomeViewState,
    actions: TVActions,
) {
    var choice by remember { mutableStateOf<TVChoice?>(null) }
    LazyColumn(
        modifier = Modifier.width(SETTINGS_WIDTH + 48.dp).fillMaxHeight().focusRestorer(),
        contentPadding = PaddingValues(horizontal = 24.dp, vertical = 28.dp),
        verticalArrangement = Arrangement.spacedBy(4.dp),
    ) {
        item("title") {
            Text(
                stringResource(R.string.title_settings),
                style = MaterialTheme.typography.headlineSmall,
                modifier = Modifier.padding(start = 8.dp, bottom = 8.dp),
            )
        }
        // NeoBandit: the same cards, in the same order, as All settings; only what's worth changing
        // from the sofa (the rest is in All settings).
        settingsCategory(R.string.settings_category_library)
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
        item("downloads") {
            TVListRow(
                stringResource(R.string.downloads_title),
                { actions.openSettings(MainRoute.SETTINGS_DOWNLOADS) },
                supporting = stringResource(R.string.downloads_description),
                icon = Icons.Filled.Download,
            )
        }

        settingsCategory(R.string.settings_category_appearance)
        item("last") {
            SwitchRow(
                R.string.pref_key_open_last_game,
                R.string.settings_title_open_last_game,
                R.string.settings_description_open_last_game,
                Icons.Filled.PlayArrow,
            )
        }
        item("start") {
            val state =
                indexPreferenceState(
                    R.string.pref_key_start_screen,
                    "home",
                    stringListResource(R.array.pref_key_start_screen_values),
                )
            ChoiceRow(
                stringResource(R.string.settings_title_start_screen),
                stringListResource(R.array.pref_key_start_screen_display_names),
                state.value,
                Icons.Filled.Home,
                { choice = it },
            ) { state.value = it }
        }
        item("theme") { ThemeRow { choice = it } }
        item("color") { ThemeColorRow { choice = it } }
        item("black") {
            SwitchRow(
                R.string.pref_key_pure_black,
                R.string.settings_title_pure_black,
                R.string.settings_description_pure_black,
                Icons.Filled.Contrast,
                enabled = LocalDarkTheme.current,
            )
        }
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
                { choice = it },
            ) { state.value = it }
        }

        settingsCategory(R.string.settings_category_video_and_sound)
        item("filter") {
            val filterNames = stringListResource(R.array.pref_key_shader_filter_display_names)
            val filter =
                indexPreferenceState(
                    R.string.pref_key_shader_filter,
                    SettingsManager.DEFAULT_SHADER_FILTER,
                    stringListResource(R.array.pref_key_shader_filter_values),
                )
            TVListRow(
                stringResource(R.string.display_filter),
                { actions.openSettings(MainRoute.SETTINGS_VIDEO_FILTER) },
                supporting = filterNames.getOrNull(filter.value),
                icon = Icons.Filled.AutoAwesome,
            )
        }
        item("volume") { VolumeRow() }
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
                { choice = it },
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

        settingsCategory(R.string.settings_category_saves)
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
                { choice = it },
            ) { state.value = it }
        }
        if (actions.saveSyncManager.isSupported()) {
            item("cloud") {
                TVListRow(
                    stringResource(R.string.settings_title_save_sync),
                    { actions.openSettings(MainRoute.SETTINGS_SAVE_SYNC) },
                    icon = Icons.Filled.Cloud,
                )
            }
        }
        if (actions.saveSyncManager.isSupported() && actions.saveSyncManager.isConfigured()) {
            item("sync") {
                // Never disabled (a disabled row drops the focus): ignored while work is running.
                TVListRow(
                    stringResource(R.string.save_sync),
                    { if (!home.indexInProgress) SaveSyncWork.enqueueManualWork(actions.appContext) },
                    icon = Icons.Filled.CloudSync,
                )
            }
        }

        settingsCategory(R.string.settings_category_controls)
        item("mapping") {
            TVListRow(
                stringResource(R.string.settings_title_gamepad_settings),
                { actions.openSettings(MainRoute.SETTINGS_INPUT_DEVICES) },
                icon = Icons.Filled.Gamepad,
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
                { choice = it },
            ) { state.value = it }
        }

        settingsCategory(R.string.settings_category_more)
        item("all") {
            TVListRow(
                stringResource(R.string.tv_all_settings),
                { actions.openSettings(null) },
                icon = Icons.Filled.Tune,
            )
        }
        item("about") {
            TVListRow(
                stringResource(R.string.settings_title_about),
                { actions.openSettings(MainRoute.SETTINGS_ABOUT) },
                icon = Icons.Filled.Info,
            )
        }
    }

    choice?.let { ChoiceDialog(it) { choice = null } }
}

private fun LazyListScope.settingsCategory(title: Int) {
    item("category$title") {
        Text(
            text = stringResource(title),
            style = MaterialTheme.typography.titleSmall,
            color = MaterialTheme.colorScheme.primary,
            modifier = Modifier.padding(start = 16.dp, top = 16.dp, bottom = 4.dp),
        )
    }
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

/** Theme color, with each colour's dot, as in All settings. */
@Composable
private fun ThemeColorRow(onChoice: (TVChoice) -> Unit) {
    val context = LocalContext.current
    val dark = LocalDarkTheme.current
    val presetNames = stringListResource(R.array.app_color_preset_names)
    val entries =
        buildList {
            add(APP_COLOR_DEFAULT to stringResource(R.string.app_color_default))
            if (wallpaperColorsSupported()) {
                add(APP_COLOR_WALLPAPER to stringResource(R.string.app_color_wallpaper))
                add(APP_COLOR_WALLPAPER_VIVID to stringResource(R.string.app_color_wallpaper_vivid))
            }
            APP_COLOR_PRESETS.forEachIndexed { i, (value, _) -> add(value to presetNames[i]) }
        }
    val dots = remember(dark) { entries.map { (value, _) -> appColorScheme(context, value, dark).primary } }
    val state = indexPreferenceState(R.string.pref_key_app_color, defaultAppColor(context), entries.map { it.first })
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
        supporting = options.getOrNull(selected),
        icon = icon,
    )
}

/** Volume as a slider: Left and Right change it while the row has the focus. */
@Composable
private fun VolumeRow() {
    val max = SettingsManager.DEFAULT_GAME_VOLUME_STEPS
    val state = intPreferenceState(stringResource(R.string.pref_key_game_volume), max)
    val value = state.value.coerceIn(0, max)
    TVListRow(
        stringResource(R.string.settings_title_volume),
        onClick = {},
        modifier =
            Modifier.onPreviewKeyEvent { event ->
                if (event.type != KeyEventType.KeyDown) return@onPreviewKeyEvent false
                // At either end the key moves on (Left reaches the side menu at 0).
                val current = state.value.coerceIn(0, max)
                when (event.key) {
                    Key.DirectionLeft -> {
                        if (current > 0) state.value = current - 1 else return@onPreviewKeyEvent false
                    }

                    Key.DirectionRight -> {
                        if (current <
                            max
                        ) {
                            state.value = current + 1
                        } else {
                            return@onPreviewKeyEvent false
                        }
                    }

                    else -> {
                        return@onPreviewKeyEvent false
                    }
                }
                true
            },
        icon = Icons.AutoMirrored.Filled.VolumeUp,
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
            LaunchedEffect(Unit) { runCatching { selectedRow.requestFocus() } }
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

private val SETTINGS_WIDTH = 560.dp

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

@Composable
private fun GameOptionsDialog(
    game: Game,
    gameInteractor: GameInteractor,
    onDismiss: () -> Unit,
) {
    val context = LocalContext.current
    var renaming by remember { mutableStateOf(false) }
    val coverPicker =
        rememberLauncherForActivityResult(ActivityResultContracts.GetContent()) { uri: Uri? ->
            if (uri != null) {
                runCatching {
                    context.contentResolver.takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION)
                }
                gameInteractor.onSetCustomCoverUri(game, uri.toString())
                onDismiss()
            }
        }
    if (renaming) {
        CustomNameDialog(
            initialName = game.customName ?: game.fileName.substringBeforeLast('.'),
            onDismiss = { renaming = false },
            onConfirm = { name ->
                gameInteractor.onSetCustomName(game, name)
                onDismiss()
            },
        )
        return
    }

    fun act(block: () -> Unit): () -> Unit =
        {
            block()
            onDismiss()
        }
    M3AlertDialog(
        onDismissRequest = onDismiss,
        title = { M3Text(game.displayName(), maxLines = 2, overflow = TextOverflow.Ellipsis) },
        text = {
            val firstAction = remember { FocusRequester() }
            LaunchedEffect(Unit) { runCatching { firstAction.requestFocus() } }
            CompositionLocalProvider(TVLocalContentColor provides M3Theme.colorScheme.onSurface) {
                Column(
                    modifier = Modifier.verticalScroll(rememberScrollState()),
                    verticalArrangement = Arrangement.spacedBy(2.dp),
                ) {
                    TVListRow(
                        stringResource(R.string.game_context_menu_resume),
                        act { gameInteractor.onGamePlay(game) },
                        Modifier.focusRequester(firstAction),
                        icon = Icons.Filled.PlayArrow,
                    )
                    TVListRow(
                        stringResource(R.string.game_context_menu_restart),
                        act { gameInteractor.onGameRestart(game) },
                        icon = Icons.Filled.RestartAlt,
                    )
                    if (game.isFavorite) {
                        TVListRow(
                            stringResource(R.string.game_context_menu_remove_from_favorites),
                            act { gameInteractor.onFavoriteToggle(game, false) },
                            icon = Icons.Filled.FavoriteBorder,
                        )
                    } else {
                        TVListRow(
                            stringResource(R.string.game_context_menu_add_to_favorites),
                            act { gameInteractor.onFavoriteToggle(game, true) },
                            icon = Icons.Filled.Favorite,
                        )
                    }
                    if (game.customName != null) {
                        TVListRow(
                            stringResource(R.string.game_context_menu_remove_custom_name),
                            act { gameInteractor.onClearCustomName(game) },
                            icon = Icons.Filled.Clear,
                        )
                    } else {
                        TVListRow(
                            stringResource(R.string.game_context_menu_add_custom_name),
                            { renaming = true },
                            icon = Icons.Filled.Edit,
                        )
                    }
                    if (game.customCoverUri != null) {
                        TVListRow(
                            stringResource(R.string.game_context_menu_remove_custom_artwork),
                            act { gameInteractor.onClearCustomCoverUri(game) },
                            icon = Icons.Filled.Clear,
                        )
                    } else {
                        TVListRow(
                            stringResource(R.string.game_context_menu_add_custom_artwork),
                            {
                                runCatching { coverPicker.launch("image/*") }
                                    .onFailure {
                                        android.widget.Toast
                                            .makeText(
                                                context,
                                                R.string.tv_no_file_picker,
                                                android.widget.Toast.LENGTH_LONG,
                                            ).show()
                                    }
                            },
                            icon = Icons.Filled.Image,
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

private const val PAGE_SIZE = 30
private const val SEARCH_DEBOUNCE_MS = 300L
private const val START_FOCUS_DELAY_MS = 100L
private const val SECTION_SWITCH_DELAY_MS = 60L
private const val PAGE_FOCUS_DELAY_MS = 80L
private const val PAGE_FOCUS_TRIES = 8
private const val PREFETCH_AHEAD = 12
private const val LOW_END_PREFETCH_AHEAD = 6
private const val BIG_COVER_PREFETCH_AHEAD = 3
private const val COVER_CROSSFADE_MS = 150

private const val FIRST_GAME_FOCUS_TRIES = 10
private const val FIRST_GAME_FOCUS_DELAY_MS = 100L
