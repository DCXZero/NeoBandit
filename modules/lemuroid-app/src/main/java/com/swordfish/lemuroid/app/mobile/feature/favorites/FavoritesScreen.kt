package com.swordfish.lemuroid.app.mobile.feature.favorites

import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.paging.LoadState
import androidx.paging.compose.collectAsLazyPagingItems
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LemuroidEmptyView
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LemuroidGamesCollection
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LemuroidViewMode
import com.swordfish.lemuroid.lib.library.db.entity.Game

@Composable
fun FavoritesScreen(
    modifier: Modifier = Modifier,
    viewModel: FavoritesViewModel,
    onGameClick: (Game) -> Unit,
    onGameLongClick: (Game) -> Unit,
    onGameFavoriteToggle: (Game, Boolean) -> Unit,
) {
    val games = viewModel.favorites.collectAsLazyPagingItems()

    if (games.itemCount == 0) {
        // Not while the list is still loading: "no games" would flash first.
        if (games.loadState.refresh is LoadState.NotLoading) LemuroidEmptyView(modifier = modifier)
        return
    }

    LemuroidGamesCollection(
        modifier = modifier,
        mode = LemuroidViewMode.FAVORITES,
        games = games,
        onGameClick = onGameClick,
        onGameLongClick = onGameLongClick,
        onGameFavoriteToggle = onGameFavoriteToggle,
    )
}
