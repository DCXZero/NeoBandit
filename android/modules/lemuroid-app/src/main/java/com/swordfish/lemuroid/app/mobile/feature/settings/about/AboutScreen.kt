package com.swordfish.lemuroid.app.mobile.feature.settings.about

import android.content.Context
import android.content.Intent
import android.net.Uri
import androidx.annotation.DrawableRes
import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.requiredSize
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Rect
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.BlendMode
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.Paint
import androidx.compose.ui.graphics.drawscope.drawIntoCanvas
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.imageResource
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.IntSize
import androidx.compose.ui.unit.LayoutDirection
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.round
import androidx.compose.ui.unit.toIntSize
import com.swordfish.lemuroid.BuildConfig
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.main.MainRoute
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LocalDarkTheme
import com.swordfish.lemuroid.app.shared.notices.AppNotices
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidCardSettingsGroup
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsMenuLink
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsPage
import com.swordfish.lemuroid.app.utils.android.settings.LocalTVSettingsPage

/** NeoBandit: what the app is. The Windows and Linux app has the same. [opener]: for the row that opens a page. */
@Composable
fun AboutScreen(
    modifier: Modifier = Modifier,
    onOpen: (MainRoute) -> Unit = {},
    opener: @Composable (MainRoute) -> Modifier = { Modifier },
) {
    val context = LocalContext.current
    val onTV = LocalTVSettingsPage.current
    val wide = onTV || LocalConfiguration.current.run { screenWidthDp > screenHeightDp }
    if (!wide) {
        // Behind the whole page, the bars too.
        Image(
            bitmap = art(R.drawable.about_page_dark, R.drawable.about_page_light),
            contentDescription = null,
            contentScale = ContentScale.Crop,
            modifier = Modifier.fillMaxSize(),
        )
    }
    LemuroidSettingsPage(modifier = modifier.fillMaxSize(), hasHeader = true) {
        AboutHeader(if (wide) Modifier.headerArt() else Modifier)
        LemuroidCardSettingsGroup(modifier = if (wide) Modifier else Modifier.solidCard()) {
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(R.string.about_website)) },
                subtitle = { Text(text = WEBSITE_URL.removePrefix("https://")) },
                onClick = { context.openUrl(WEBSITE_URL) },
            )
            Box(modifier = opener(MainRoute.SETTINGS_CREDITS)) {
                LemuroidSettingsMenuLink(
                    title = { Text(text = stringResource(R.string.about_credits)) },
                    subtitle = { Text(text = stringResource(R.string.about_credits_description)) },
                    onClick = { onOpen(MainRoute.SETTINGS_CREDITS) },
                )
            }
        }
        Text(
            text = stringResource(R.string.about_disclaimer),
            style = MaterialTheme.typography.bodySmall,
            textAlign = if (onTV) TextAlign.Start else TextAlign.Center,
            color = MaterialTheme.colorScheme.onSurfaceVariant,
            modifier = Modifier.fillMaxWidth().padding(horizontal = if (onTV) 16.dp else 24.dp),
        )
    }
}

@Composable
private fun AboutHeader(modifier: Modifier) {
    // A TV's page isn't high, and only scrolls to what has the focus.
    if (LocalTVSettingsPage.current) {
        Row(
            // Beside the icon, as much as there is over and under it.
            modifier = modifier.fillMaxWidth().padding(start = 54.dp, end = 16.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(54.dp),
        ) {
            AppIcon()
            Column(modifier = Modifier.weight(1f)) { AboutTexts(TextAlign.Start) }
        }
        return
    }
    Column(
        modifier = modifier.fillMaxWidth().padding(start = 24.dp, end = 24.dp, top = 12.dp, bottom = 4.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        AppIcon()
        Spacer(modifier = Modifier.height(16.dp))
        AboutTexts(TextAlign.Center)
    }
}

@Composable
private fun art(
    @DrawableRes dark: Int,
    @DrawableRes light: Int,
) = ImageBitmap.imageResource(if (LocalDarkTheme.current) dark else light)

/** The cards are see-through, and the art would make their texts hard to read. */
@Composable
private fun Modifier.solidCard(): Modifier {
    val color = MaterialTheme.colorScheme.background.copy(alpha = 0.9f)
    return drawBehind {
        val edge = 16.dp.toPx()
        drawRoundRect(color, Offset(edge, 0f), Size(size.width - 2 * edge, size.height), CornerRadius(12.dp.toPx()))
    }
}

/** Art behind the page's top: over the space around it too, and gone before its edges. Weaker behind a TV's texts. */
@Composable
private fun Modifier.headerArt(): Modifier {
    val art = art(R.drawable.about_header_dark, R.drawable.about_header_light)
    val onTV = LocalTVSettingsPage.current
    return drawBehind {
        val around = PAGE_SPACE.toPx()
        val area = Rect(0f, -around, size.width, size.height + around)
        val scale = minOf(area.height / art.height, size.width * MOST_ART_WIDTH / art.width)
        val scaled = Size(art.width * scale, art.height * scale)
        val place = Rect(area.center - Offset(scaled.width / 2, scaled.height / 2), scaled).intersect(area)
        val from = Size(place.width / scale, place.height / scale)
        drawIntoCanvas { it.saveLayer(area, Paint()) }
        drawImage(
            art,
            srcOffset = IntOffset(((art.width - from.width) / 2).toInt(), ((art.height - from.height) / 2).toInt()),
            srcSize = IntSize(from.width.toInt(), from.height.toInt()),
            dstOffset = place.topLeft.round(),
            dstSize = place.size.toIntSize(),
            filterQuality = FilterQuality.Medium,
        )
        val fade =
            Brush.verticalGradient(
                0f to Color.Transparent,
                ART_FADE to Color.Black,
                1 - ART_FADE to Color.Black,
                1f to Color.Transparent,
                startY = place.top,
                endY = place.bottom,
            )
        drawRect(fade, place.topLeft, place.size, blendMode = BlendMode.DstIn)
        if (onTV) {
            val weak = Color.Black.copy(alpha = ART_BEHIND_TEXTS)
            val stops = arrayOf(0.2f to Color.Black, 0.3f to weak, 0.9f to weak, 1f to Color.Black)
            val across = if (layoutDirection == LayoutDirection.Ltr) 0f to size.width else size.width to 0f
            val behindTexts = Brush.horizontalGradient(*stops, startX = across.first, endX = across.second)
            drawRect(behindTexts, place.topLeft, place.size, blendMode = BlendMode.DstIn)
        }
        drawIntoCanvas { it.restore() }
    }
}

/** The adaptive launcher icon's layers: only the middle two thirds of each layer show. */
@Composable
private fun AppIcon() {
    Box(
        modifier = Modifier.size(ICON_SIZE).clip(RoundedCornerShape(ICON_SIZE * 0.28f)),
        contentAlignment = Alignment.Center,
    ) {
        Image(
            painter = painterResource(R.mipmap.lemuroid_launcher_background),
            contentDescription = null,
            contentScale = ContentScale.Crop,
            modifier = Modifier.requiredSize(ICON_SIZE * 1.5f),
        )
        Image(
            painter = painterResource(R.drawable.lemuroid_launcher_foreground),
            contentDescription = null,
            modifier = Modifier.requiredSize(ICON_SIZE * 1.5f),
        )
    }
}

@Composable
private fun AboutTexts(align: TextAlign) {
    val small = MaterialTheme.typography.bodyMedium
    val color = MaterialTheme.colorScheme.onSurfaceVariant
    Text(text = APP_NAME, style = MaterialTheme.typography.headlineSmall)
    Spacer(modifier = Modifier.height(4.dp))
    val version = stringResource(R.string.about_version, BuildConfig.VERSION_NAME)
    val developer = stringResource(R.string.about_developer, DEVELOPER)
    Text(text = version, style = small, color = color)
    Text(text = developer, style = small, color = color)
    Spacer(modifier = Modifier.height(if (LocalTVSettingsPage.current) 4.dp else 8.dp))
    listOf(R.string.about_description, R.string.about_features).forEach {
        Text(
            text = stringResource(it),
            style = small,
            textAlign = align,
            color = color,
            modifier = Modifier.padding(vertical = 4.dp),
        )
    }
}

internal fun Context.openUrl(url: String) {
    runCatching {
        startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(url)).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
    }.onFailure {
        // No browser (some TVs): show the address instead.
        AppNotices.show(this, url)
    }
}

/** Over and under the page's header. */
private val PAGE_SPACE = 12.dp

/** Of the header's width: more of its sides would be cut off. */
private const val MOST_ART_WIDTH = 1.2f
private const val ART_FADE = 0.15f
private const val ART_BEHIND_TEXTS = 0.35f

private const val APP_NAME = "NeoBandit"
private const val DEVELOPER = "DCXZero"
private const val WEBSITE_URL = "https://dcxzero.github.io/NeoBandit"
private val ICON_SIZE = 88.dp
