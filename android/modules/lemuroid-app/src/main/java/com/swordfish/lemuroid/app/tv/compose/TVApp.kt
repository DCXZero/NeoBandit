package com.swordfish.lemuroid.app.tv.compose

import android.app.Activity
import android.content.Context
import android.text.format.DateFormat
import androidx.activity.compose.BackHandler
import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.focusGroup
import androidx.compose.foundation.focusable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material.icons.filled.Home
import androidx.compose.material.icons.filled.Image
import androidx.compose.material.icons.filled.Settings
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.SideEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.key
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.Alignment
import androidx.compose.ui.ExperimentalComposeUiApi
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.focus.FocusDirection
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusProperties
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.input.key.Key
import androidx.compose.ui.input.key.KeyEventType
import androidx.compose.ui.input.key.key
import androidx.compose.ui.input.key.onPreviewKeyEvent
import androidx.compose.ui.input.key.type
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.LocalFocusManager
import androidx.compose.ui.platform.LocalLayoutDirection
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.LayoutDirection
import androidx.compose.ui.unit.dp
import androidx.lifecycle.viewmodel.compose.viewModel
import androidx.tv.material3.Border
import androidx.tv.material3.Button
import androidx.tv.material3.ButtonDefaults
import androidx.tv.material3.MaterialTheme
import androidx.tv.material3.Text
import androidx.tv.material3.darkColorScheme
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.main.FirstLaunchSetup
import com.swordfish.lemuroid.app.mobile.feature.main.tintedBackground
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.AppTheme
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LocalDarkTheme
import com.swordfish.lemuroid.app.shared.GameInteractor
import com.swordfish.lemuroid.app.shared.library.PendingOperationsMonitor
import com.swordfish.lemuroid.app.shared.loading.WorkStacked
import com.swordfish.lemuroid.app.shared.notices.NoticeLayer
import com.swordfish.lemuroid.app.tv.home.TVHomeViewModel
import com.swordfish.lemuroid.common.paging.buildFlowPaging
import com.swordfish.lemuroid.lib.library.MetaSystemID
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.lemuroid.lib.savesync.SaveSyncManager
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.launch
import java.util.Date
import androidx.compose.material3.AlertDialog as M3AlertDialog
import androidx.compose.material3.LocalContentColor as M3LocalContentColor
import androidx.compose.material3.MaterialTheme as M3Theme
import androidx.compose.material3.Text as M3Text
import androidx.compose.material3.TextButton as M3TextButton
import androidx.tv.material3.LocalContentColor as TVLocalContentColor

/**
 * NeoBandit: the TV interface, built with Compose for TV (androidx.tv tv-material), with the look of the
 * desktop app's full screen interface: tabs at the top, the page under them on the same coloured
 * background as the phone, and what the buttons do at the bottom.
 * Its colours come from the app theme (App color, dark or light, pure black), mapped once in
 * [TVTheme]. Focus effects are kept light for weak TVs: a small zoom (drawn on the GPU, no relayout)
 * and an outline in the theme colour, no glow.
 */

internal enum class TVSection(
    val label: Int,
) {
    HOME(R.string.title_home),
    GAMES(R.string.title_all_games),
    FAVORITES(R.string.favorites),
    SYSTEMS(R.string.title_systems),
    SEARCH(R.string.title_search),
    SETTINGS(R.string.title_settings),
}

/** What the TV screens need from the activity. */
class TVActions(
    val appContext: Context,
    val gameInteractor: GameInteractor,
    val chooseRomsFolder: () -> Unit,
    val saveSyncManager: SaveSyncManager,
    val pages: TVPageSources,
)

internal class GameCallbacks(
    val onGame: (Game) -> Unit,
    val onOptions: (Game) -> Unit,
)

/** Around every page: TVs may cut a little off the edges of the picture. */
internal val PAGE_MARGIN = 40.dp

/** Where the focus goes (the tabs, the first game at start, the console just closed), and what has it. */
internal class TVFocus {
    val tabs = TVSection.entries.associateWith { FocusRequester() }
    var selected = TVSection.HOME

    fun focusTabs() {
        tabs.getValue(selected).tryFocus()
    }

    val startCard = FocusRequester()
    var tabsHaveFocus by mutableStateOf(false)
    var startDone by mutableStateOf(false)
    var returnToSystem by mutableStateOf<String?>(null)

    /** The focused game, for the gamepad's buttons and the hints; its place in its page, for the views. */
    var game by mutableStateOf<Game?>(null)
    var gameIndex = 0

    /** The last one that had the focus, also after losing it. */
    var lastGameId: Int? = null
    var onSystem by mutableStateOf(false)

    /** The page's views, if it has any. */
    var view by mutableStateOf<TVLayoutKey?>(null)

    /**
     * While a page is replaced under the focus (a console's games opening or closing), the page area
     * holds the focus until the new page's first item takes it; otherwise Android would hand it to
     * the tabs.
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
        if (!page.tryFocus()) holdingPage = false
    }
}

/** Gives it the focus; false when it isn't on screen (asking for it then is an error in Compose). */
internal fun FocusRequester.tryFocus(): Boolean = runCatching { requestFocus() }.getOrDefault(false)

internal val LocalTVFocus = staticCompositionLocalOf { TVFocus() }

@Composable
fun TVApp(
    retrogradeDb: RetrogradeDatabase,
    actions: TVActions,
    inProgress: Flow<PendingOperationsMonitor.Running?>,
) {
    TVAppTheme {
        TVContent(retrogradeDb, actions, inProgress)
        NoticeLayer(bottom = FOOTER_HEIGHT, start = PAGE_MARGIN - NOTICE_GAP)
    }
}

/** The TV interface's theme: the app's theme (dark unless the light theme is chosen) for TV components. */
@Composable
fun TVAppTheme(content: @Composable () -> Unit) {
    AppTheme { TVTheme(content) }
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
    inProgress: Flow<PendingOperationsMonitor.Running?>,
) {
    val context = LocalContext.current
    val homeViewModel: TVHomeViewModel =
        viewModel(factory = TVHomeViewModel.Factory(retrogradeDb, context.applicationContext))
    val home by homeViewModel.getViewStates().collectAsState(TVHomeViewModel.HomeViewState())
    val running by inProgress.collectAsState(null)

    var section by rememberSaveable { mutableStateOf(startSection(context)) }
    var confirmExit by remember { mutableStateOf(false) }
    var openSystem by rememberSaveable { mutableStateOf<String?>(null) }
    // Kept when the app is closed in the background (e.g. while the cover picker is open).
    var optionsFor by rememberSaveable { mutableStateOf<Game?>(null) }
    var buttons by remember { mutableStateOf(TVButtons.REMOTE) }

    val focus = remember { TVFocus() }

    val callbacks =
        remember(actions) { GameCallbacks({ actions.gameInteractor.onGamePlay(it) }, { optionsFor = it }) }
    val focusPage = rememberFocusPage(focus)

    fun openTab(
        item: TVSection,
        clicked: Boolean,
    ) {
        focus.startDone = true
        // Systems chosen again from a console's games goes back to the consoles.
        if (item != section || (clicked && item == TVSection.SYSTEMS && openSystem != null)) {
            if (item == TVSection.SYSTEMS) focus.returnToSystem = openSystem
            openSystem = null
        }
        section = item
        focus.selected = item
    }

    val goToStart by FirstLaunchSetup.goToStart.collectAsState()
    LaunchedEffect(goToStart) {
        if (!goToStart) return@LaunchedEffect
        FirstLaunchSetup.goToStart(false)
        val start = startSection(context)
        if (section != start) {
            openTab(start, false)
            focus.focusTabs()
        }
    }

    // Back: closes a console's games (back to its tile), then goes to the start screen's tab, then
    // asks before leaving the app. In the start screen's own page it goes up to the tabs first.
    // Later handlers take precedence.
    BackHandler(enabled = openSystem == null) {
        // Read now: it may have been changed in Settings.
        val start = startSection(context)
        when {
            section != start -> {
                openTab(start, false)
                focus.focusTabs()
            }

            focus.tabsHaveFocus -> {
                confirmExit = true
            }

            else -> {
                focus.focusTabs()
            }
        }
    }
    BackHandler(enabled = openSystem != null) {
        if (!focus.tabsHaveFocus) focus.holdPageFocus()
        focus.returnToSystem = openSystem
        openSystem = null
    }

    val rightToLeft = LocalLayoutDirection.current == LayoutDirection.Rtl

    /** What only a gamepad has buttons for. */
    fun onGamepadButton(button: Key) {
        when (button) {
            Key.ButtonL1, Key.ButtonR1 -> {
                val step = if ((button == Key.ButtonR1) != rightToLeft) 1 else -1
                val next = TVSection.entries.getOrNull(section.ordinal + step) ?: return
                val inPage = !focus.tabsHaveFocus
                openTab(next, false)
                focus.focusTabs()
                if (inPage) focusPage()
            }

            Key.ButtonX -> {
                focus.game?.let(callbacks.onOptions)
            }

            Key.ButtonY -> {
                focus.game?.let { actions.gameInteractor.onFavoriteToggle(it, !it.isFavorite) }
            }

            Key.ButtonSelect -> {
                focus.view?.let {
                    // The other view has its own items: the page holds the focus until they're there.
                    if (!it.tilesOnly && focus.game != null) focus.holdPageFocus()
                    switchTVLayout(context, it)
                }
            }
        }
    }

    CompositionLocalProvider(LocalTVFocus provides focus) {
        Column(
            modifier =
                Modifier
                    .fillMaxSize()
                    .tintedBackground()
                    .onPreviewKeyEvent { event ->
                        buttons = buttonsOf(event.nativeKeyEvent) ?: buttons
                        if (event.key !in GAMEPAD_BUTTONS) return@onPreviewKeyEvent false
                        if (event.type == KeyEventType.KeyDown && event.nativeKeyEvent.repeatCount == 0) {
                            onGamepadButton(event.key)
                        }
                        true
                    },
        ) {
            TVHeader(section, buttons, ::openTab, focusPage)
            Box(
                modifier =
                    Modifier
                        .weight(1f)
                        .fillMaxWidth()
                        .onFocusChanged { focus.onPageFocusChanged(it.isFocused, it.hasFocus) }
                        .focusProperties { canFocus = focus.holdingPage }
                        .focusRequester(focus.page)
                        .focusable(),
            ) {
                Box(modifier = Modifier.fillMaxSize().entering(section to openSystem, ::wayBetween)) {
                    SectionPage(section, openSystem, home, retrogradeDb, callbacks, actions) { system ->
                        focus.holdPageFocus()
                        openSystem = system
                    }
                }
            }
            val onStart = remember(section) { section == startSection(context) }
            TVFooter(buttons, running, backExits = onStart && openSystem == null && focus.tabsHaveFocus)
        }
    }

    optionsFor?.let { game ->
        GameOptionsDialog(game, actions.gameInteractor) { optionsFor = null }
    }
    if (confirmExit) {
        ExitDialog(onExit = { (context as? Activity)?.finish() }) { confirmExit = false }
    }
}

/** A page comes from the side where its tab is, and a console's games from the end side. */
private fun wayBetween(
    last: Pair<TVSection, String?>,
    now: Pair<TVSection, String?>,
): Way {
    val after = if (last.first != now.first) now.first > last.first else now.second != null
    return Way(x = if (after) 1 else -1)
}

/** Passes the focus from the tabs to the page, once its first items are there. */
@Composable
private fun rememberFocusPage(focus: TVFocus): () -> Unit {
    val focusManager = LocalFocusManager.current
    val scope = rememberCoroutineScope()
    return remember(focus, focusManager, scope) {
        {
            scope.launch {
                repeat(PAGE_FOCUS_TRIES) {
                    delay(PAGE_FOCUS_DELAY_MS)
                    if (!focus.tabsHaveFocus) return@launch
                    focusManager.moveFocus(FocusDirection.Down)
                }
            }
        }
    }
}

/** The Start screen setting (Home, All games, Favorites or Systems). */
private fun startSection(context: Context): TVSection {
    val value =
        SharedPreferencesHelper
            .getSharedPreferences(context.applicationContext)
            .getString(context.getString(R.string.pref_key_start_screen), "home")
    return when (value) {
        "games" -> TVSection.GAMES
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
        exitButton.tryFocus()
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
    // They stay loaded while switching pages, so coming back to them shows the games at once.
    val scope = rememberCoroutineScope()
    val allGames =
        remember { buildFlowPaging(PAGE_SIZE, scope) { retrogradeDb.gameDao().selectAllByTitle() } }
    val favorites =
        remember { buildFlowPaging(PAGE_SIZE, scope) { retrogradeDb.gameDao().selectFavorites() } }
    when (section) {
        TVSection.HOME -> {
            HomeScreen(home, callbacks, actions)
        }

        TVSection.GAMES -> {
            GamesPage(stringResource(R.string.title_all_games), TVLayoutKey.GAMES, allGames, callbacks)
        }

        TVSection.FAVORITES -> {
            GamesPage(stringResource(R.string.favorites), TVLayoutKey.FAVORITES, favorites, callbacks)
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
 * The app icon, the tabs, and the clock at the other end. Pages switch while moving along the tabs,
 * after a short pause; Down or OK goes into the page.
 */
@OptIn(ExperimentalComposeUiApi::class)
@Composable
private fun TVHeader(
    selected: TVSection,
    buttons: TVButtons,
    onSelected: (TVSection, Boolean) -> Unit,
    focusPage: () -> Unit,
) {
    val focus = LocalTVFocus.current
    // After composing, not during it (composition may run more than once, or be thrown away).
    SideEffect { focus.selected = selected }
    LaunchedEffect(Unit) {
        focus.focusTabs()
        // Another start screen (Settings): its page takes the focus, as Home's first game does.
        if (selected != TVSection.HOME) {
            focus.startDone = true
            focusPage()
        }
    }

    // The page follows the focus along the tabs at once. While Left or Right is held down it waits for
    // the key to be let go, so the pages on the way aren't built. Only those keys switch: the focus
    // arriving on the tabs, from the page or on start, switches nothing.
    var focusedTab by remember { mutableStateOf<TVSection?>(null) }
    val keys = remember { TabKeys() }
    val currentSelected by rememberUpdatedState(selected)
    val currentOnSelected by rememberUpdatedState(onSelected)
    val rightToLeft = LocalLayoutDirection.current == LayoutDirection.Rtl
    val (tabStyle, tabPadding) = rememberTabLook()
    val mark = remember { TabMark() }

    Row(
        modifier = Modifier.fillMaxWidth().padding(horizontal = PAGE_MARGIN).height(HEADER_HEIGHT),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        AppIcon(30.dp)
        ButtonGlyph(buttons, if (rightToLeft) TVButton.RIGHT_SHOULDER else TVButton.LEFT_SHOULDER)
        Row(
            modifier =
                Modifier
                    .tabMark(mark, selected, MaterialTheme.colorScheme.primary)
                    .onFocusChanged { focus.tabsHaveFocus = it.hasFocus }
                    .onPreviewKeyEvent { event ->
                        val along = event.key == Key.DirectionLeft || event.key == Key.DirectionRight
                        keys.moving = along && event.type == KeyEventType.KeyDown
                        keys.held = keys.moving && event.nativeKeyEvent.repeatCount > 0
                        if (along && event.type == KeyEventType.KeyUp) {
                            focusedTab?.takeIf { it != currentSelected }?.let { currentOnSelected(it, false) }
                        }
                        false
                    }
                    // Entering the tabs (from any page, any place) always lands on the open page's
                    // tab, not the one nearest to where the cursor was.
                    .focusProperties {
                        onEnter = {
                            if (!focus.tabs.getValue(focus.selected).requestFocus()) cancelFocusChange()
                        }
                    }.focusGroup(),
            horizontalArrangement = Arrangement.spacedBy(TAB_GAP),
        ) {
            TVSection.entries.forEach { item ->
                Tab(
                    text = stringResource(item.label),
                    selected = item == selected,
                    style = tabStyle,
                    padding = tabPadding,
                    modifier =
                        Modifier
                            .tabPlace(mark, item)
                            .focusRequester(focus.tabs.getValue(item))
                            .onFocusChanged {
                                if (it.isFocused) {
                                    focusedTab = item
                                    if (keys.moving && !keys.held && item != currentSelected) {
                                        currentOnSelected(item, false)
                                    }
                                } else if (focusedTab == item) {
                                    focusedTab = null
                                }
                            },
                ) {
                    onSelected(item, true)
                    focusPage()
                }
            }
        }
        ButtonGlyph(buttons, if (rightToLeft) TVButton.LEFT_SHOULDER else TVButton.RIGHT_SHOULDER)
        val muted = MaterialTheme.colorScheme.onSurfaceVariant
        Spacer(Modifier.weight(1f))
        Text(rememberClock(), style = MaterialTheme.typography.titleMedium, color = muted, maxLines = 1)
    }
}

/** Whether Left or Right is moving the focus along the tabs now, and by being held down. */
private class TabKeys {
    var moving = false
    var held = false
}

/** The tabs' texts and the room beside them: closer, and then smaller, where a language's names need it. */
@Composable
private fun rememberTabLook(): Pair<TextStyle, Dp> {
    val usual = MaterialTheme.typography.titleMedium.copy(fontWeight = FontWeight.SemiBold)
    val measurer = rememberTextMeasurer()
    val names = TVSection.entries.map { stringResource(it.label) }
    val screen = LocalConfiguration.current.screenWidthDp.dp
    val density = LocalDensity.current
    return remember(names, screen, density, usual) {
        val texts = with(density) { names.sumOf { measurer.measure(it, usual, maxLines = 1).size.width }.toDp() }
        val room = screen - PAGE_MARGIN * 2 - BESIDE_TABS - TAB_GAP * (names.size - 1)
        val padding = ((room - texts) / (names.size * 2)).coerceIn(9.dp, 16.dp)
        val scale = ((room - padding * (names.size * 2)) / texts).coerceAtMost(1f)
        usual.copy(fontSize = usual.fontSize * scale) to padding
    }
}

@Composable
private fun Tab(
    text: String,
    selected: Boolean,
    style: TextStyle,
    padding: Dp,
    modifier: Modifier,
    onClick: () -> Unit,
) {
    val colors = MaterialTheme.colorScheme
    val content by animateColorAsState(
        if (selected) colors.onPrimary else colors.onSurfaceVariant,
        tween(ENTERING_MS),
        label = "tab",
    )
    Button(
        onClick = onClick,
        modifier = modifier,
        scale = ButtonDefaults.scale(focusedScale = 1f),
        colors =
            ButtonDefaults.colors(
                // The open one's pill is drawn under them all (TabMark).
                containerColor = Color.Transparent,
                contentColor = content,
                focusedContainerColor = Color.Transparent,
                focusedContentColor = if (selected) content else colors.onBackground,
            ),
        border =
            ButtonDefaults.border(
                focusedBorder = Border(BorderStroke(2.dp, colors.primary), inset = 4.dp, shape = CircleShape),
            ),
        contentPadding = PaddingValues(horizontal = padding, vertical = 7.dp),
    ) {
        Text(text, style = style, maxLines = 1)
    }
}

/** The time, as the TV writes it. */
@Composable
private fun rememberClock(): String {
    val context = LocalContext.current
    var now by remember { mutableLongStateOf(System.currentTimeMillis()) }
    LaunchedEffect(Unit) {
        while (true) {
            delay(MINUTE_MS - now % MINUTE_MS)
            now = System.currentTimeMillis()
        }
    }
    return remember(now) { DateFormat.getTimeFormat(context).format(Date(now)) }
}

/** What's running ([running]) and what the buttons do here, at the bottom as in the desktop app. */
@Composable
private fun TVFooter(
    buttons: TVButtons,
    running: PendingOperationsMonitor.Running?,
    backExits: Boolean,
) {
    val focus = LocalTVFocus.current
    val gamepad = buttons != TVButtons.REMOTE
    val hints =
        buildList {
            add(
                TVButton.ACCEPT to
                    when {
                        focus.tabsHaveFocus -> R.string.tv_choose
                        focus.game != null -> R.string.tv_play
                        focus.onSystem -> R.string.tv_open
                        else -> R.string.tv_choose
                    },
            )
            if (focus.game != null) {
                add(TVButton.OPTIONS to R.string.tv_options)
                if (gamepad) add(TVButton.FAVORITE to R.string.tv_favorite)
            }
            if (gamepad && focus.view != null) add(TVButton.VIEW to R.string.tv_view)
            add(TVButton.BACK to if (backExits) R.string.tv_exit else R.string.back)
        }
    val dark = LocalDarkTheme.current
    Row(
        modifier =
            Modifier
                .fillMaxWidth()
                .height(FOOTER_HEIGHT)
                .background(Color.Black.copy(alpha = if (dark) 0.28f else 0.08f))
                .padding(horizontal = PAGE_MARGIN),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(20.dp),
    ) {
        // TVs don't show the app's notifications, which say it on phones.
        Box(modifier = Modifier.weight(1f)) {
            if (running != null) WorkStacked(running, MaterialTheme.typography.labelLarge)
        }
        hints.forEach { (button, text) ->
            Row(
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(8.dp),
            ) {
                ButtonGlyph(buttons, button)
                Text(stringResource(text), style = MaterialTheme.typography.labelLarge, maxLines = 1)
            }
        }
    }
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

private val HEADER_HEIGHT = 68.dp
private val TAB_GAP = 6.dp

/** The icon, the two buttons, the clock, and the space between them. */
private val BESIDE_TABS = 240.dp
private val FOOTER_HEIGHT = 40.dp

/** Around a notice already. */
private val NOTICE_GAP = 8.dp
private const val MINUTE_MS = 60_000L
private const val PAGE_FOCUS_DELAY_MS = 80L
private const val PAGE_FOCUS_TRIES = 8
