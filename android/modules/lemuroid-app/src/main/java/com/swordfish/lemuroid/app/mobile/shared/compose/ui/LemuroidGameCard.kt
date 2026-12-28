package com.swordfish.lemuroid.app.mobile.shared.compose.ui

import androidx.compose.foundation.ExperimentalFoundationApi
import androidx.compose.foundation.combinedClickable
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.material3.ElevatedCard
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.lib.library.db.entity.Game

@Composable
@OptIn(ExperimentalFoundationApi::class)
fun LemuroidGameCard(
    modifier: Modifier = Modifier,
    game: Game,
    textSize: LemuroidTextSize = LemuroidTextSize.TILE,
    onClick: () -> Unit = { },
    onLongClick: () -> Unit = { },
    onFavoriteToggle: (Boolean) -> Unit,
) {
    ElevatedCard(
        modifier = modifier,
    ) {
        Column(
            modifier =
                Modifier
                    .fillMaxWidth()
                    .combinedClickable(
                        onClick = onClick,
                        onLongClick = onLongClick,
                    ),
        ) {
            Box {
                LemuroidGameImage(game = game)
                val small = textSize == LemuroidTextSize.TILE_SMALL
                FavoriteToggle(
                    isToggled = game.isFavorite,
                    onFavoriteToggle = onFavoriteToggle,
                    touchSize = if (small) 32.dp else 38.dp,
                    starSize = if (small) 18.dp else 22.dp,
                    modifier = Modifier.align(Alignment.TopEnd),
                )
            }
            LemuroidGameTexts(game = game, textSize = textSize)
        }
    }
}
