package com.swordfish.lemuroid.app.tv.compose

import android.content.Context
import android.content.SharedPreferences
import android.text.format.DateUtils
import androidx.compose.animation.Crossfade
import androidx.compose.animation.core.tween
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsFocusedAsState
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyListState
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.lazy.grid.rememberLazyGridState
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Folder
import androidx.compose.material.icons.filled.Home
import androidx.compose.material.icons.filled.Image
import androidx.compose.material.icons.filled.PlayArrow
import androidx.compose.material.icons.filled.Refresh
import androidx.compose.material.icons.filled.Search
import androidx.compose.material.icons.filled.Star
import androidx.compose.material3.OutlinedTextFieldDefaults
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.key
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.runtime.snapshotFlow
import androidx.compose.runtime.withFrameNanos
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.focus.FocusDirection
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusProperties
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.focus.focusRestorer
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.input.key.Key
import androidx.compose.ui.input.key.KeyEventType
import androidx.compose.ui.input.key.key
import androidx.compose.ui.input.key.onPreviewKeyEvent
import androidx.compose.ui.input.key.type
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.LocalFocusManager
import androidx.compose.ui.platform.LocalLayoutDirection
import androidx.compose.ui.platform.LocalSoftwareKeyboardController
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.pluralStringResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.LayoutDirection
import androidx.compose.ui.unit.dp
import androidx.core.content.edit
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
import androidx.tv.material3.Icon
import androidx.tv.material3.MaterialTheme
import androidx.tv.material3.Text
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LemuroidCoverImage
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LemuroidLayout
import com.swordfish.lemuroid.app.shared.covers.CoverMemory
import com.swordfish.lemuroid.app.shared.library.LibraryIndexScheduler
import com.swordfish.lemuroid.app.shared.systems.MetaSystemInfo
import com.swordfish.lemuroid.app.tv.home.TVHomeViewModel
import com.swordfish.lemuroid.app.tv.shared.TVHelper
import com.swordfish.lemuroid.common.paging.buildFlowPaging
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.MetaSystemID
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.launch
import androidx.compose.material3.OutlinedTextField as M3OutlinedTextField
import androidx.compose.material3.Text as M3Text

/** NeoBandit: the TV interface's pages of games: Home, Games, Systems and Search. */

private val LARGE_CARD_WIDTH = 150.dp
private val SMALL_CARD_WIDTH = 110.dp
private val COVER_SHAPE = RoundedCornerShape(6.dp)

/** Between a tile and its texts. */
private val TILE_TEXTS_SPACE = 10.dp

/** Under a tile: its name, in up to two lines, and console. Higher with the system's bigger letters. */
@Composable
private fun tileTextsHeight(): Dp {
    val name = MaterialTheme.typography.bodyMedium.lineHeight
    val console = MaterialTheme.typography.labelMedium.lineHeight
    // Line by line: Android makes big letters less bigger than small ones.
    return with(LocalDensity.current) { name.toDp() * 2 + console.toDp() }
}

/** Drawn on top, the other cards don't move. */
private const val FOCUSED_SCALE = 1.04f

/** Around what's focused, a little away from it as in the desktop app. */
@Composable
private fun focusBorder() =
    Border(BorderStroke(3.dp, MaterialTheme.colorScheme.primary), inset = 3.dp, shape = RoundedCornerShape(8.dp))

/**
 * The page's view (large tiles, small tiles, list), in its header at the end. It never takes the
 * focus straight from the tabs: entering a page goes to its content, and the button is reached with
 * Up from there. Gamepads have a button for it too.
 */
@Composable
private fun ViewButton(key: TVLayoutKey) {
    val context = LocalContext.current
    val focus = LocalTVFocus.current
    val layout = rememberTVLayout(key)
    DisposableEffect(key) {
        focus.view = key
        onDispose { if (focus.view == key) focus.view = null }
    }
    ActionButton(
        stringResource(layout.labelId),
        modifier = Modifier.focusProperties { canFocus = !focus.tabsHaveFocus },
        icon = layout.icon,
    ) { switchTVLayout(context, key) }
}

/** A page's title, how many it has, and its view. */
@Composable
private fun PageTitle(
    title: String,
    detail: String? = null,
    trailing: (@Composable () -> Unit)? = null,
) {
    Row(
        modifier = Modifier.fillMaxWidth().heightIn(min = 36.dp).padding(horizontal = PAGE_MARGIN),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        Text(
            text = title,
            style = MaterialTheme.typography.titleLarge,
            fontWeight = FontWeight.SemiBold,
            maxLines = 1,
        )
        Text(
            text = detail.orEmpty(),
            style = MaterialTheme.typography.bodyMedium,
            color = MaterialTheme.colorScheme.onSurfaceVariant,
            maxLines = 1,
            overflow = TextOverflow.Ellipsis,
            modifier = Modifier.weight(1f),
        )
        trailing?.invoke()
    }
}

/** The game to go on with, the favorites, and games to discover. */
@Composable
internal fun HomeScreen(
    home: TVHomeViewModel.HomeViewState,
    callbacks: GameCallbacks,
    actions: TVActions,
) {
    // At start the first game takes the focus, so it can be played at once.
    val focus = LocalTVFocus.current
    val rows =
        listOf(
            HomeRow(R.string.tv_continue, home.recentGames, hero = true),
            HomeRow(R.string.favorites, home.favoritesGames),
            HomeRow(R.string.discover, home.discoverGames, detail = R.string.tv_discover_detail),
        ).filter { it.games.isNotEmpty() }
    val firstRow = rows.firstOrNull()?.title
    LaunchedEffect(firstRow) {
        if (firstRow != null && !focus.startDone) {
            delay(START_FOCUS_DELAY_MS) // the row's first card is laid out by then
            if (!focus.startDone && focus.tabsHaveFocus) focus.startCard.tryFocus()
        }
        if (firstRow != null) focus.startDone = true
    }

    // A row that goes away under the focus (its last favorite removed) passes it to the first game.
    var focusedRow by remember { mutableStateOf<Int?>(null) }
    LaunchedEffect(rows.map { it.title }) {
        if (focusedRow == null || rows.any { it.title == focusedRow }) return@LaunchedEffect
        focusedRow = null
        if (focus.game != null || focus.tabsHaveFocus) return@LaunchedEffect
        if (!focus.startCard.tryFocus()) focus.focusTabs()
    }

    val small = rememberTVLayout(TVLayoutKey.HOME) == LemuroidLayout.TILES_SMALL
    LazyColumn(
        modifier = Modifier.fillMaxSize().focusRestorer(),
        contentPadding = PaddingValues(top = 4.dp, bottom = 12.dp),
        verticalArrangement = Arrangement.spacedBy(8.dp),
    ) {
        items(rows, key = { it.title }) { row ->
            val first = row.title == firstRow
            GameRow(
                row,
                if (small) SMALL_CARD_WIDTH else LARGE_CARD_WIDTH,
                callbacks,
                if (first) focus.startCard else null,
                onFocus = { focusedRow = row.title },
            ) { if (first) ViewButton(TVLayoutKey.HOME) }
        }
        if (home.loaded && home.metaSystems.isEmpty() && !home.scanInProgress && !home.indexInProgress) {
            item("empty") { EmptyLibrary(actions) }
        }
    }
}

private class HomeRow(
    val title: Int,
    val games: List<Game>,
    val detail: Int? = null,
    /** The first game is shown bigger. */
    val hero: Boolean = false,
)

@Composable
private fun EmptyLibrary(actions: TVActions) {
    Column(
        modifier = Modifier.padding(horizontal = PAGE_MARGIN, vertical = 12.dp),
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

@Composable
private fun GameRow(
    row: HomeRow,
    cardWidth: Dp,
    callbacks: GameCallbacks,
    startCard: FocusRequester?,
    onFocus: () -> Unit,
    trailing: @Composable () -> Unit,
) {
    val focus = LocalTVFocus.current
    val games = row.games
    Column {
        PageTitle(stringResource(row.title), row.detail?.let { stringResource(it) }, trailing)
        // A game played moves to the front of its row (Continue): the row follows, so the focus that
        // went with it stays on screen.
        val rowState = rememberLazyListState()
        val firstId = games.first().id
        LaunchedEffect(firstId) { rowState.scrollToItem(0) }

        // A focused game that leaves the row (no longer a favorite) passes the focus to the next one.
        var lastId by remember { mutableStateOf<Int?>(null) }
        var lastIndex by remember { mutableIntStateOf(0) }
        val next = remember { FocusRequester() }
        val nextIndex = lastIndex.coerceAtMost(games.lastIndex)
        LaunchedEffect(games) {
            if (lastId == null || games.any { it.id == lastId }) return@LaunchedEffect
            lastId = null
            if (focus.game == null && !focus.tabsHaveFocus) next.tryFocus()
        }
        LazyRow(
            modifier = Modifier.focusRestorer(),
            state = rowState,
            // Room above and below for the focused card's zoom.
            contentPadding = PaddingValues(horizontal = PAGE_MARGIN, vertical = 10.dp),
            horizontalArrangement = Arrangement.spacedBy(TILE_GAP),
        ) {
            itemsIndexed(games, key = { _, it -> it.id }) { index, game ->
                GameCard(
                    game,
                    callbacks,
                    modifier =
                        Modifier
                            .then(if (index == 0 && startCard != null) Modifier.focusRequester(startCard) else Modifier)
                            .then(if (index == nextIndex) Modifier.focusRequester(next) else Modifier),
                    width = cardWidth,
                    hero = row.hero && index == 0,
                ) {
                    lastId = game.id
                    lastIndex = index
                    onFocus()
                }
            }
        }
    }
}

/** The remote's Menu key opens the game options, like a long press. */
internal fun Modifier.onMenuKey(action: (() -> Unit)?): Modifier =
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

/** Keeps [TVFocus.game] while [focused], also when the game itself changes (made a favorite). */
@Composable
private fun TellFocusedGame(
    focused: Boolean,
    game: Game,
) {
    if (!focused) return
    val focus = LocalTVFocus.current
    DisposableEffect(game) {
        focus.game = game
        focus.lastGameId = game.id
        onDispose { if (focus.game === game) focus.game = null }
    }
}

/**
 * A game's tile: its artwork (rounded, zooming a little and outlined in the theme colour when focused),
 * with its texts below. [width] null fills its place in a grid. The [hero] is wide, with the texts on it.
 */
@Composable
private fun GameCard(
    game: Game,
    callbacks: GameCallbacks,
    modifier: Modifier = Modifier,
    width: Dp? = null,
    hero: Boolean = false,
    onFocus: () -> Unit = {},
) {
    val context = LocalContext.current
    val interaction = remember { MutableInteractionSource() }
    val focused by interaction.collectIsFocusedAsState()
    val colors = MaterialTheme.colorScheme
    TellFocusedGame(focused, game)
    val textsHeight = tileTextsHeight()
    val heroHeight = (width ?: LARGE_CARD_WIDTH) + TILE_TEXTS_SPACE + textsHeight
    val place =
        when {
            hero -> Modifier.width(heroHeight * HERO_SHAPE)
            width != null -> Modifier.width(width)
            else -> Modifier.fillMaxWidth()
        }
    Column(modifier = place.onMenuKey { callbacks.onOptions(game) }) {
        Card(
            onClick = { callbacks.onGame(game) },
            onLongClick = { callbacks.onOptions(game) },
            modifier =
                modifier
                    .onFocusChanged { if (it.isFocused) onFocus() }
                    .fillMaxWidth()
                    .then(if (hero) Modifier.height(heroHeight) else Modifier.aspectRatio(1f)),
            shape = CardDefaults.shape(COVER_SHAPE),
            colors = CardDefaults.colors(containerColor = colors.surfaceVariant),
            scale = CardDefaults.scale(focusedScale = if (hero) 1.02f else FOCUSED_SCALE),
            border = CardDefaults.border(focusedBorder = focusBorder()),
            // No glow (tv-material only draws it on Android 9+).
            glow = CardDefaults.glow(),
            interactionSource = interaction,
        ) {
            Box(modifier = Modifier.fillMaxSize()) {
                LemuroidCoverImage(modifier = Modifier.fillMaxSize(), game = game, tvBig = hero)
                if (hero) HeroTexts(game, focused)
                if (game.isFavorite) {
                    Icon(
                        Icons.Filled.Star,
                        contentDescription = null,
                        tint = FAVORITE_COLOR,
                        modifier =
                            Modifier
                                .align(Alignment.TopEnd)
                                .padding(6.dp)
                                .background(Color.Black.copy(alpha = 0.56f), CircleShape)
                                .padding(3.dp)
                                .size(16.dp),
                    )
                }
            }
        }
        if (!hero) {
            Column(modifier = Modifier.padding(top = TILE_TEXTS_SPACE).height(textsHeight)) {
                Text(
                    text = game.displayName(),
                    style = MaterialTheme.typography.bodyMedium,
                    fontWeight = FontWeight.SemiBold,
                    maxLines = 2,
                    overflow = TextOverflow.Ellipsis,
                )
                Text(
                    text = systemName(context, game),
                    style = MaterialTheme.typography.labelMedium,
                    color = colors.onSurfaceVariant,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis,
                )
            }
        }
    }
}

/** The big tile's texts, over a shade that keeps them clear on any artwork. */
@Composable
private fun HeroTexts(
    game: Game,
    focused: Boolean,
) {
    val context = LocalContext.current
    val colors = MaterialTheme.colorScheme
    val shade = Brush.verticalGradient(listOf(Color.Black.copy(alpha = 0.05f), Color.Black.copy(alpha = 0.85f)))
    Column(
        modifier = Modifier.fillMaxSize().background(shade).padding(18.dp),
        verticalArrangement = Arrangement.Bottom,
    ) {
        Text(
            text = game.displayName(),
            style = MaterialTheme.typography.titleLarge,
            fontWeight = FontWeight.SemiBold,
            color = Color.White,
            maxLines = 1,
            overflow = TextOverflow.Ellipsis,
        )
        val played = remember(game) { game.lastPlayedAt?.let { DateUtils.getRelativeTimeSpanString(it).toString() } }
        Text(
            text = listOfNotNull(systemName(context, game), played).joinToString(" · "),
            style = MaterialTheme.typography.bodyMedium,
            color = Color.White.copy(alpha = 0.8f),
            maxLines = 1,
            overflow = TextOverflow.Ellipsis,
        )
        Row(
            modifier =
                Modifier
                    .padding(top = 12.dp)
                    .background(if (focused) colors.primary else Color.White.copy(alpha = 0.16f), CircleShape)
                    .padding(start = 10.dp, end = 16.dp, top = 5.dp, bottom = 5.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(6.dp),
        ) {
            val content = if (focused) colors.onPrimary else Color.White
            Icon(Icons.Filled.PlayArrow, contentDescription = null, tint = content, modifier = Modifier.size(20.dp))
            Text(
                stringResource(R.string.tv_continue),
                style = MaterialTheme.typography.titleSmall,
                fontWeight = FontWeight.SemiBold,
                color = content,
                maxLines = 1,
            )
        }
    }
}

@Composable
private fun SystemCard(
    system: MetaSystemInfo,
    small: Boolean,
    modifier: Modifier = Modifier,
    onClick: () -> Unit,
) {
    val context = LocalContext.current
    val focus = LocalTVFocus.current
    val colors = MaterialTheme.colorScheme
    Card(
        onClick = onClick,
        modifier =
            modifier
                .onFocusChanged { focus.onSystem = it.isFocused }
                .fillMaxWidth()
                .height(if (small) 104.dp else 132.dp),
        shape = CardDefaults.shape(COVER_SHAPE),
        colors =
            CardDefaults.colors(
                containerColor = colors.onBackground.copy(alpha = 0.06f),
                contentColor = colors.onBackground,
                focusedContainerColor = colors.onBackground.copy(alpha = 0.1f),
                focusedContentColor = colors.onBackground,
            ),
        scale = CardDefaults.scale(focusedScale = 1.04f),
        border = CardDefaults.border(focusedBorder = focusBorder()),
        glow = CardDefaults.glow(),
    ) {
        Column(
            modifier = Modifier.fillMaxSize().padding(10.dp),
            horizontalAlignment = Alignment.CenterHorizontally,
        ) {
            Image(
                painter = painterResource(system.metaSystem.imageResId),
                contentDescription = null,
                modifier = Modifier.weight(1f).fillMaxWidth().padding(bottom = 6.dp),
            )
            Text(
                text = system.getName(context),
                style = if (small) MaterialTheme.typography.labelLarge else MaterialTheme.typography.bodyMedium,
                fontWeight = FontWeight.SemiBold,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
            )
            Text(
                text = pluralStringResource(R.plurals.tv_games_count, system.count, system.count),
                style = MaterialTheme.typography.labelMedium,
                color = colors.onSurfaceVariant,
                maxLines = 1,
            )
        }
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
        scale = ButtonDefaults.scale(focusedScale = 1.05f),
        colors =
            ButtonDefaults.colors(
                containerColor = colors.onBackground.copy(alpha = 0.08f),
                contentColor = colors.onBackground,
                focusedContainerColor = colors.primary,
                focusedContentColor = colors.onPrimary,
            ),
        contentPadding = PaddingValues(horizontal = 14.dp, vertical = 7.dp),
    ) {
        if (icon != null) {
            Icon(icon, contentDescription = null, modifier = Modifier.size(18.dp))
            Spacer(Modifier.width(8.dp))
        }
        Text(text = text, style = MaterialTheme.typography.titleSmall, maxLines = 1)
    }
}

/** NeoBandit: the layout each TV page uses (large tiles, small tiles or a list), remembered per page. */
internal enum class TVLayoutKey(
    val preferenceKey: String,
    val default: LemuroidLayout,
    val tilesOnly: Boolean = false,
) {
    HOME("tv_view_layout_home", LemuroidLayout.TILES_LARGE, tilesOnly = true),
    GAMES("tv_view_layout_games", LemuroidLayout.TILES_LARGE),
    FAVORITES("tv_view_layout_favorites", LemuroidLayout.TILES_LARGE),
    SYSTEMS("tv_view_layout_systems", LemuroidLayout.TILES_LARGE, tilesOnly = true),
    SYSTEM_GAMES("tv_view_layout_system_games", LemuroidLayout.TILES_LARGE),
    SEARCH("tv_view_layout_search", LemuroidLayout.LIST),
}

@Composable
internal fun rememberTVLayout(key: TVLayoutKey): LemuroidLayout {
    val context = LocalContext.current
    val preferences = remember { SharedPreferencesHelper.getSharedPreferences(context.applicationContext) }
    var layout by remember(key) { mutableStateOf(readTVLayout(preferences, key)) }
    DisposableEffect(key) {
        val listener =
            SharedPreferences.OnSharedPreferenceChangeListener { prefs, changed ->
                if (changed == key.preferenceKey || changed == null) layout = readTVLayout(prefs, key)
            }
        preferences.registerOnSharedPreferenceChangeListener(listener)
        onDispose { preferences.unregisterOnSharedPreferenceChangeListener(listener) }
    }
    return layout
}

private fun TVLayoutKey.layouts(): List<LemuroidLayout> =
    if (tilesOnly) listOf(LemuroidLayout.TILES_LARGE, LemuroidLayout.TILES_SMALL) else LemuroidLayout.entries

private fun readTVLayout(
    preferences: SharedPreferences,
    key: TVLayoutKey,
): LemuroidLayout =
    preferences
        .getString(key.preferenceKey, null)
        ?.let { name -> key.layouts().firstOrNull { it.name == name } }
        ?: key.default

/** The page's next view. */
internal fun switchTVLayout(
    context: Context,
    key: TVLayoutKey,
) {
    val preferences = SharedPreferencesHelper.getSharedPreferences(context.applicationContext)
    val layouts = key.layouts()
    val next = layouts[(layouts.indexOf(readTVLayout(preferences, key)) + 1) % layouts.size]
    preferences.edit { putString(key.preferenceKey, next.name) }
}

private fun systemName(
    context: Context,
    game: Game,
): String = runCatching { context.getString(GameSystem.findById(game.systemId).titleResId) }.getOrDefault("")

/** A page of games: a header (title, or [header], and view button), then the games in the chosen layout. */
@Composable
internal fun GamesPage(
    title: String,
    layoutKey: TVLayoutKey,
    gamesFlow: Flow<PagingData<Game>>,
    callbacks: GameCallbacks,
    autoFocus: Boolean = false,
    header: (@Composable () -> Unit)? = null,
) {
    val games = gamesFlow.collectAsLazyPagingItems()
    val focus = LocalTVFocus.current
    val layout = rememberTVLayout(layoutKey)
    LaunchedEffect(gamesFlow) { focus.gameIndex = 0 }

    // Another view starts at the game that had the focus.
    var shownLayout by remember { mutableStateOf(layout) }
    var startAt by remember(gamesFlow) { mutableIntStateOf(0) }
    if (layout != shownLayout) {
        startAt = focus.gameIndex
        shownLayout = layout
    }

    // [autoFocus]: the first game takes the focus once the page has games (a console's games, opened
    // from its tile), so the focus never falls back on the tabs. Also when the view changed under it.
    val startGame = remember { FocusRequester() }
    var focusedOnce by remember { mutableStateOf(false) }
    LaunchedEffect(games.itemCount > 0, layout) {
        if (games.itemCount == 0 || !(focus.holdingPage || (autoFocus && !focusedOnce))) return@LaunchedEffect
        focusedOnce = true
        // The card is laid out a frame or more after the games arrive (slow TVs: later).
        repeat(FIRST_GAME_FOCUS_TRIES) {
            if (startGame.tryFocus()) return@LaunchedEffect
            delay(FIRST_GAME_FOCUS_DELAY_MS)
        }
    }

    // The focused game may leave the page (no longer a favorite): the next one takes the focus, or the tabs.
    var countBefore by remember(gamesFlow) { mutableIntStateOf(0) }
    LaunchedEffect(gamesFlow, games.itemCount) {
        val fewer = games.itemCount < countBefore
        countBefore = games.itemCount
        val listed = games.itemSnapshotList.items.any { it.id == focus.lastGameId }
        if (!fewer || listed || focus.game != null || focus.tabsHaveFocus) return@LaunchedEffect
        startAt = focus.gameIndex.coerceIn(0, (games.itemCount - 1).coerceAtLeast(0))
        repeat(if (games.itemCount > 0) FIRST_GAME_FOCUS_TRIES else 0) {
            delay(FIRST_GAME_FOCUS_DELAY_MS)
            if (focus.game != null || startGame.tryFocus()) return@LaunchedEffect
        }
        focus.focusTabs()
    }

    Column(modifier = Modifier.fillMaxSize()) {
        // Not while the games are still loading ("no games" would flash first).
        val none = games.itemCount == 0 && games.loadState.refresh is LoadState.NotLoading
        if (header != null) {
            Row(
                modifier = Modifier.fillMaxWidth().padding(horizontal = PAGE_MARGIN),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Box(modifier = Modifier.weight(1f)) { header() }
                ViewButton(layoutKey)
            }
        } else {
            val count = games.itemCount
            PageTitle(title, if (count > 0) pluralStringResource(R.plurals.tv_games_count, count, count) else null) {
                ViewButton(layoutKey)
            }
        }
        if (none) {
            Text(
                text = stringResource(R.string.empty_view_default),
                modifier = Modifier.padding(horizontal = PAGE_MARGIN, vertical = 24.dp),
                color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
        }
        // The list may be shorter by now.
        val entry = startAt.coerceIn(0, (games.itemCount - 1).coerceAtLeast(0))
        when (layout) {
            LemuroidLayout.LIST -> GamesList(games, callbacks, startGame, entry)
            LemuroidLayout.TILES_SMALL -> GamesGrid(games, SMALL_CARD_WIDTH, callbacks, startGame, entry)
            LemuroidLayout.TILES_LARGE -> GamesGrid(games, LARGE_CARD_WIDTH, callbacks, startGame, entry)
        }
    }
}

@Composable
private fun GamesGrid(
    games: LazyPagingItems<Game>,
    cardWidth: Dp,
    callbacks: GameCallbacks,
    startGame: FocusRequester,
    startAt: Int,
) {
    val focus = LocalTVFocus.current
    val state = rememberLazyGridState(initialFirstVisibleItemIndex = startAt)
    PrefetchCovers(games) {
        state.layoutInfo.visibleItemsInfo
            .lastOrNull()
            ?.index ?: 0
    }
    LazyVerticalGrid(
        columns = GridCells.Adaptive(cardWidth),
        state = state,
        modifier = Modifier.fillMaxSize().focusRestorer(startGame),
        contentPadding = PaddingValues(start = PAGE_MARGIN, end = PAGE_MARGIN, top = 12.dp, bottom = 16.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
        horizontalArrangement = Arrangement.spacedBy(TILE_GAP),
    ) {
        items(games.itemCount, key = { index -> games.peek(index)?.id ?: -index }) { index ->
            games[index]?.let { game ->
                GameCard(
                    game,
                    callbacks,
                    if (index == startAt) Modifier.focusRequester(startGame) else Modifier,
                ) { focus.gameIndex = index }
            }
        }
    }
}

/**
 * The list layout: names on the left, the focused game's artwork big on the right, which suits a
 * TV's wide screen.
 */
@Composable
private fun GamesList(
    games: LazyPagingItems<Game>,
    callbacks: GameCallbacks,
    startGame: FocusRequester,
    startAt: Int,
) {
    val context = LocalContext.current
    val focus = LocalTVFocus.current
    val lowEnd = remember { TVHelper.isLowEndTV(context) }
    // Forgotten when the list changes (another search), and checked against the list (a game gone
    // from Favorites), so the big cover never shows a game no longer listed.
    var focusedGame by remember(games) { mutableStateOf<Game?>(null) }
    var focusedIndex by remember(games) { mutableIntStateOf(startAt) }
    val listed = focusedGame?.takeIf { focusedIndex < games.itemCount && games.peek(focusedIndex)?.id == it.id }
    val shown = listed ?: if (startAt < games.itemCount) games.peek(startAt) else null

    val state = rememberLazyListState(initialFirstVisibleItemIndex = startAt)
    // The big cover follows the focus: the next few games' covers are loaded ahead, at its size.
    PrefetchCovers(games, big = true) { focusedIndex }

    // Left and right skip a page. The game they go to takes the focus once it's there.
    val scope = rememberCoroutineScope()
    val forward = if (LocalLayoutDirection.current == LayoutDirection.Rtl) Key.DirectionLeft else Key.DirectionRight
    val pageGame = remember { FocusRequester() }
    var pageTo by remember(games) { mutableStateOf<Int?>(null) }
    var skipping by remember { mutableStateOf<Job?>(null) }

    fun skipPage(by: Int): Boolean {
        // A held button goes on from the game that is still to take the focus.
        val from = pageTo?.takeIf { skipping?.isActive == true } ?: focusedIndex
        val to = (from + by * state.rowsInPage()).coerceIn(0, (games.itemCount - 1).coerceAtLeast(0))
        if (to == from) return false
        skipping?.cancel()
        pageTo = to
        skipping =
            scope.launch {
                val first = (state.firstVisibleItemIndex + to - from).coerceAtLeast(0)
                state.scrollToItem(first, state.firstVisibleItemScrollOffset)
                repeat(FIRST_GAME_FOCUS_TRIES) {
                    withFrameNanos {}
                    if (pageGame.tryFocus()) return@launch
                    delay(FIRST_GAME_FOCUS_DELAY_MS)
                }
            }
        return true
    }
    Row(modifier = Modifier.fillMaxSize()) {
        LazyColumn(
            state = state,
            modifier =
                Modifier
                    .weight(1f)
                    .fillMaxHeight()
                    .onPreviewKeyEvent { event ->
                        val sideways = event.key == Key.DirectionLeft || event.key == Key.DirectionRight
                        if (!sideways || event.type != KeyEventType.KeyDown) return@onPreviewKeyEvent false
                        // At the end another press leaves the list, for the view button; not a held one.
                        skipPage(if (event.key == forward) 1 else -1) || event.nativeKeyEvent.repeatCount > 0
                    }.focusRestorer(startGame),
            contentPadding = PaddingValues(start = PAGE_MARGIN - 8.dp, end = 16.dp, top = 8.dp, bottom = 24.dp),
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
                        focus.gameIndex = index
                    }
                }
                TellFocusedGame(focused, game)
                TVListRow(
                    headline = game.displayName(),
                    supporting = systemName(context, game),
                    onClick = { callbacks.onGame(game) },
                    onLongClick = { callbacks.onOptions(game) },
                    modifier =
                        Modifier
                            .then(if (index == startAt) Modifier.focusRequester(startGame) else Modifier)
                            .then(if (index == pageTo) Modifier.focusRequester(pageGame) else Modifier),
                    interactionSource = interaction,
                )
            }
        }
        Column(
            modifier =
                Modifier
                    .weight(
                        0.8f,
                    ).fillMaxHeight()
                    .padding(end = PAGE_MARGIN, start = 12.dp, top = 8.dp, bottom = 16.dp),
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

/** How many rows a page skips: one less than those that show, so the last one is still there after it. */
private fun LazyListState.rowsInPage(): Int {
    val area = layoutInfo
    val whole = area.visibleItemsInfo.count { it.offset >= 0 && it.offset + it.size <= area.viewportEndOffset }
    return (whole - 1).coerceAtLeast(1)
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
internal fun rememberPagedGames(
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
            requester.tryFocus()
            focus.returnToSystem = null
        }
    }
    return if (returning) Modifier.focusRequester(requester) else Modifier
}

@Composable
internal fun SystemsScreen(
    systems: List<MetaSystemInfo>,
    onSystem: (MetaSystemID) -> Unit,
) {
    val small = rememberTVLayout(TVLayoutKey.SYSTEMS) == LemuroidLayout.TILES_SMALL
    Column(modifier = Modifier.fillMaxSize()) {
        PageTitle(stringResource(R.string.title_systems)) { ViewButton(TVLayoutKey.SYSTEMS) }
        // Back from a console's games: its tile is scrolled into view first, so it can take the focus.
        val focus = LocalTVFocus.current
        val gridState = rememberLazyGridState()
        // Where the focus enters: that tile, otherwise the first one.
        val entry = remember { FocusRequester() }
        val entryName = focus.returnToSystem ?: systems.firstOrNull()?.metaSystem?.name
        LaunchedEffect(systems.isNotEmpty()) {
            val name = focus.returnToSystem ?: return@LaunchedEffect
            if (systems.isEmpty()) return@LaunchedEffect
            val index = systems.indexOfFirst { it.metaSystem.name == name }
            if (index >= 0) gridState.scrollToItem(index) else focus.returnToSystem = null
        }
        LazyVerticalGrid(
            columns = GridCells.Fixed(if (small) 6 else 5),
            state = gridState,
            modifier = Modifier.fillMaxSize().focusRestorer(entry),
            contentPadding = PaddingValues(start = PAGE_MARGIN, end = PAGE_MARGIN, top = 12.dp, bottom = 16.dp),
            verticalArrangement = Arrangement.spacedBy(TILE_GAP),
            horizontalArrangement = Arrangement.spacedBy(TILE_GAP),
        ) {
            items(systems, key = { it.metaSystem.name }) { system ->
                val modifier = if (system.metaSystem.name == entryName) Modifier.focusRequester(entry) else Modifier
                SystemCard(system, small, modifier.then(returnFocusModifier(system))) { onSystem(system.metaSystem) }
            }
        }
    }
}

@Composable
internal fun SearchScreen(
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
    val keyboard = LocalSoftwareKeyboardController.current
    val focusManager = LocalFocusManager.current
    val content = MaterialTheme.colorScheme.onBackground
    GamesPage(stringResource(R.string.title_search), TVLayoutKey.SEARCH, games, callbacks) {
        M3OutlinedTextField(
            value = query,
            onValueChange = { query = it },
            singleLine = true,
            placeholder = { M3Text(stringResource(R.string.tv_search_hint)) },
            leadingIcon = { androidx.compose.material3.Icon(Icons.Filled.Search, contentDescription = null) },
            shape = COVER_SHAPE,
            colors =
                OutlinedTextFieldDefaults.colors(
                    focusedContainerColor = content.copy(alpha = 0.1f),
                    unfocusedContainerColor = content.copy(alpha = 0.06f),
                    unfocusedBorderColor = Color.Transparent,
                ),
            // The keyboard covers the page: only with OK, not each time the focus passes by.
            keyboardOptions = KeyboardOptions(showKeyboardOnFocus = false),
            modifier =
                Modifier.width(480.dp).onPreviewKeyEvent { event ->
                    val down = event.type == KeyEventType.KeyDown
                    when (event.key) {
                        // On key up: the page may still be handling the key that opened it.
                        Key.DirectionCenter -> if (!down) keyboard?.show()

                        // Left to the field, some gamepads' arrows never leave it.
                        Key.DirectionDown -> if (down) focusManager.moveFocus(FocusDirection.Down)

                        Key.DirectionUp -> if (down) focusManager.moveFocus(FocusDirection.Up)

                        else -> return@onPreviewKeyEvent false
                    }
                    true
                },
        )
    }
}

/** Between tiles: the same as in the desktop's full-screen UI. */
private val TILE_GAP = 12.dp

/** The big tile's width for its height. */
private const val HERO_SHAPE = 2.1f
private val FAVORITE_COLOR = Color(0xFFFFC400)
internal const val PAGE_SIZE = 30
private const val SEARCH_DEBOUNCE_MS = 300L
internal const val START_FOCUS_DELAY_MS = 100L
private const val PREFETCH_AHEAD = 12
private const val LOW_END_PREFETCH_AHEAD = 6
private const val BIG_COVER_PREFETCH_AHEAD = 3
private const val COVER_CROSSFADE_MS = 150
private const val FIRST_GAME_FOCUS_TRIES = 10
private const val FIRST_GAME_FOCUS_DELAY_MS = 100L
