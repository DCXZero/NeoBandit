package com.swordfish.lemuroid.app.mobile.feature.home

import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.foundation.ExperimentalFoundationApi
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.lifecycle.Lifecycle
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.main.SCREEN_FADE_MS
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LemuroidGameCard
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LemuroidGrid
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LemuroidLayout
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LemuroidTextSize
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LemuroidViewMode
import com.swordfish.lemuroid.app.utils.android.ComposableLifecycle
import com.swordfish.lemuroid.lib.library.db.entity.Game
import kotlinx.coroutines.launch

@Composable
fun HomeScreen(
    modifier: Modifier = Modifier,
    viewModel: HomeViewModel,
    onGameClick: (Game) -> Unit,
    onGameLongClick: (Game) -> Unit,
    onGameFavoriteToggle: (Game, Boolean) -> Unit,
) {
    val context = LocalContext.current
    val applicationContext = context.applicationContext

    ComposableLifecycle { _, event ->
        when (event) {
            Lifecycle.Event.ON_RESUME -> {
                viewModel.updatePermissions(applicationContext)
            }

            else -> { }
        }
    }

    val state = viewModel.getViewStates().collectAsState()

    // NeoBandit: the setup cards (folders, notifications, microphone, Import Saves) are on the
    // first-launch setup layer (FirstLaunchSetup.kt).
    HomeScreen(
        modifier,
        state.value,
        onGameClick,
        onGameLongClick,
        onGameFavoriteToggle,
    )
}

@Composable
private fun HomeScreen(
    modifier: Modifier = Modifier,
    state: HomeViewModel.UIState,
    onGameClicked: (Game) -> Unit,
    onGameLongClick: (Game) -> Unit,
    onGameFavoriteToggle: (Game, Boolean) -> Unit,
) {
    val rows =
        listOf(state.recentGames, state.frequentGames, state.favoritesGames, state.discoveryGames)
            .count { it.isNotEmpty() }

    BoxWithConstraints(modifier = modifier) {
        val small = LemuroidViewMode.HOME.rememberLayout().value == LemuroidLayout.TILES_SMALL
        val textSize = if (small) LemuroidTextSize.TILE_SMALL else LemuroidTextSize.TILE
        val cardWidth = homeCardWidth(maxHeight, rows, textSize) * (if (small) SMALL_CARD_SCALE else 1f)
        Column(
            modifier =
                Modifier
                    .verticalScroll(rememberScrollState())
                    .padding(vertical = HOME_VERTICAL_PADDING),
        ) {
            HomeRow(
                stringResource(id = R.string.recent),
                state.recentGames,
                cardWidth,
                textSize,
                onGameClicked,
                onGameLongClick,
                onGameFavoriteToggle,
            )
            HomeRow(
                stringResource(id = R.string.home_frequently_played),
                state.frequentGames,
                cardWidth,
                textSize,
                onGameClicked,
                onGameLongClick,
                onGameFavoriteToggle,
            )
            HomeRow(
                stringResource(id = R.string.favorites),
                state.favoritesGames,
                cardWidth,
                textSize,
                onGameClicked,
                onGameLongClick,
                onGameFavoriteToggle,
            )
            HomeRow(
                stringResource(id = R.string.discover),
                state.discoveryGames,
                cardWidth,
                textSize,
                onGameClicked,
                onGameLongClick,
                onGameFavoriteToggle,
            )
        }
    }
}

/**
 * NeoBandit: the cards shrink so every row fits on screen without scrolling (between
 * [MIN_CARD_WIDTH] and Lemuroid's [MAX_CARD_WIDTH]). Text heights follow the font size setting.
 */
@Composable
private fun homeCardWidth(
    availableHeight: Dp,
    rows: Int,
    textSize: LemuroidTextSize,
): Dp {
    if (rows == 0) return MAX_CARD_WIDTH
    val fontScale = LocalDensity.current.fontScale
    // Row title, the space around the cards and the card's two lines of text.
    val rowExtra =
        ROW_PADDING * 2 + CARD_TEXT_PADDING * 2 +
            (ROW_TITLE_SP + textSize.titleLineHeight + textSize.subtitleLineHeight).dp * fontScale
    val perRow = (availableHeight - HOME_VERTICAL_PADDING * 2) / rows
    return (perRow - rowExtra).coerceIn(MIN_CARD_WIDTH, MAX_CARD_WIDTH)
}

private val HOME_VERTICAL_PADDING = 4.dp
private val ROW_PADDING = 4.dp
private val CARD_TEXT_PADDING = 6.dp
private const val ROW_TITLE_SP = 16f

/** Small tiles: cards this much of the large ones, so more fit across the screen. */
private const val SMALL_CARD_SCALE = 0.75f
private val MIN_CARD_WIDTH = 80.dp
private val MAX_CARD_WIDTH = 144.dp

@OptIn(ExperimentalFoundationApi::class)
@Composable
private fun HomeRow(
    title: String,
    games: List<Game>,
    cardWidth: Dp,
    textSize: LemuroidTextSize,
    onGameClicked: (Game) -> Unit,
    onGameLongClick: (Game) -> Unit,
    onGameFavoriteToggle: (Game, Boolean) -> Unit,
) {
    // NeoBandit: a row that fills in (e.g. on first launch) fades in instead of popping up.
    AnimatedVisibility(
        visible = games.isNotEmpty(),
        enter = fadeIn(tween(SCREEN_FADE_MS)),
        exit = fadeOut(tween(SCREEN_FADE_MS)),
    ) {
        Column(modifier = Modifier.fillMaxWidth()) {
            Text(
                text = title,
                style = MaterialTheme.typography.labelMedium,
                modifier = Modifier.padding(start = 12.dp, end = 12.dp),
            )
            LazyRow(
                modifier =
                    Modifier
                        .fillMaxWidth(),
                horizontalArrangement = LemuroidGrid.arrangement(textSize == LemuroidTextSize.TILE_SMALL),
                contentPadding = PaddingValues(horizontal = 12.dp, vertical = ROW_PADDING),
            ) {
                items(games.size, key = { games[it].id }) { index ->
                    val game = games[index]
                    LemuroidGameCard(
                        modifier =
                            Modifier
                                .width(cardWidth)
                                .animateItem(),
                        game = game,
                        textSize = textSize,
                        onClick = { onGameClicked(game) },
                        onLongClick = { onGameLongClick(game) },
                        onFavoriteToggle = { isFavorite -> onGameFavoriteToggle(game, isFavorite) },
                    )
                }
            }
        }
    }
}
