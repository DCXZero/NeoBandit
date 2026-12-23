package com.swordfish.lemuroid.app.mobile.shared.compose.ui

import android.content.Context
import androidx.annotation.DrawableRes
import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.imageResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.unit.Dp
import com.swordfish.lemuroid.R

/** NeoBandit: the star that makes a game a favorite; empty when it isn't one. */
@Composable
fun FavoriteToggle(
    isToggled: Boolean,
    onFavoriteToggle: (Boolean) -> Unit,
    touchSize: Dp,
    starSize: Dp,
    modifier: Modifier = Modifier,
) {
    Box(
        modifier =
            modifier
                .size(touchSize)
                .clip(CircleShape)
                .toggleable(value = isToggled, role = Role.Checkbox, onValueChange = onFavoriteToggle),
        contentAlignment = Alignment.Center,
    ) {
        val star = if (isToggled) R.drawable.favorite_star else R.drawable.favorite_star_empty
        Image(
            bitmap = FavoriteStars.get(LocalContext.current, star),
            contentDescription = stringResource(R.string.favorites),
            modifier = Modifier.size(starSize),
            alpha = if (isToggled) 1f else EMPTY_STAR_ALPHA,
            filterQuality = FilterQuality.Medium,
        )
    }
}

/** Each star is decoded once, not for every game. */
private object FavoriteStars {
    private val loaded = mutableMapOf<Int, ImageBitmap>()

    fun get(
        context: Context,
        @DrawableRes id: Int,
    ): ImageBitmap = loaded.getOrPut(id) { ImageBitmap.imageResource(context.resources, id) }
}

private const val EMPTY_STAR_ALPHA = 0.7f
