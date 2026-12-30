package com.swordfish.lemuroid.app.mobile.feature.settings.about

import android.content.Context
import android.content.Intent
import android.net.Uri
import androidx.annotation.DrawableRes
import androidx.compose.foundation.Image
import androidx.compose.foundation.LocalIndication
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsFocusedAsState
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicText
import androidx.compose.foundation.text.TextAutoSize
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.FavoriteBorder
import androidx.compose.material.icons.filled.Gavel
import androidx.compose.material.icons.filled.Language
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.compositeOver
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.min
import androidx.compose.ui.unit.sp
import com.swordfish.lemuroid.BuildConfig
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.main.MainRoute
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LocalDarkTheme
import com.swordfish.lemuroid.app.shared.notices.AppNotices
import com.swordfish.lemuroid.app.utils.android.settings.LocalTVSettingsPage

/**
 * NeoBandit: what the app is, over the whole page, as in the desktop app: it only scrolls where it doesn't fit.
 * [opener]: for the button that opens a page.
 */
@Composable
fun AboutScreen(
    modifier: Modifier = Modifier,
    onOpen: (MainRoute) -> Unit = {},
    opener: @Composable (MainRoute) -> Modifier = { Modifier },
) {
    val wide = LocalTVSettingsPage.current || LocalConfiguration.current.run { screenWidthDp > screenHeightDp }
    Box(modifier = Modifier.fillMaxSize()) {
        // Behind the bars too.
        Image(
            painter =
                if (wide) {
                    art(R.drawable.about_window_dark, R.drawable.about_window_light)
                } else {
                    art(R.drawable.about_page_dark, R.drawable.about_page_light)
                },
            contentDescription = null,
            contentScale = ContentScale.Crop,
            modifier = Modifier.fillMaxSize(),
        )
        BoxWithConstraints(modifier = modifier.fillMaxSize()) {
            val room = maxHeight
            val width = maxWidth
            Column(
                modifier =
                    Modifier
                        .fillMaxWidth()
                        .verticalScroll(rememberScrollState())
                        .heightIn(min = room)
                        .padding(horizontal = if (wide) 24.dp else 16.dp),
                verticalArrangement = Arrangement.SpaceBetween,
                horizontalAlignment = Alignment.CenterHorizontally,
            ) {
                Spacer(modifier = Modifier.height(SPACE))
                if (wide) {
                    Row(
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(36.dp),
                    ) {
                        Raccoon(min(min(width * 0.36f, room * 0.55f), MOST_ICON))
                        Column(modifier = Modifier.weight(1f, fill = false)) { Texts(TextAlign.Start) }
                    }
                } else {
                    Column(horizontalAlignment = Alignment.CenterHorizontally) {
                        Raccoon(min(min(width * 0.6f, room * 0.3f), MOST_ICON))
                        Spacer(modifier = Modifier.height(20.dp))
                        Texts(TextAlign.Center)
                    }
                }
                Column(
                    modifier = Modifier.padding(top = SPACE, bottom = SPACE),
                    horizontalAlignment = Alignment.CenterHorizontally,
                ) {
                    Buttons(onOpen, opener)
                    Text(
                        text = stringResource(R.string.about_disclaimer),
                        style = MaterialTheme.typography.bodySmall,
                        textAlign = TextAlign.Center,
                        color = MaterialTheme.colorScheme.onSurfaceVariant,
                        modifier = Modifier.fillMaxWidth().padding(top = 12.dp),
                    )
                }
            }
        }
    }
}

@Composable
private fun art(
    @DrawableRes dark: Int,
    @DrawableRes light: Int,
) = painterResource(if (LocalDarkTheme.current) dark else light)

@Composable
private fun Raccoon(size: Dp) {
    Image(
        painter = painterResource(R.drawable.about_raccoon),
        contentDescription = null,
        modifier = Modifier.size(size),
    )
}

@Composable
private fun Texts(align: TextAlign) {
    val colors = MaterialTheme.colorScheme
    val style = MaterialTheme.typography.bodyMedium
    Text(text = APP_NAME, style = MaterialTheme.typography.headlineLarge, fontWeight = FontWeight.SemiBold)
    Spacer(modifier = Modifier.height(4.dp))
    listOf(
        stringResource(R.string.about_version, BuildConfig.VERSION_NAME),
        stringResource(R.string.about_developer, DEVELOPER),
    ).forEach { Text(text = it, style = style, textAlign = align, color = colors.onSurfaceVariant) }
    Spacer(modifier = Modifier.height(12.dp))
    Text(text = stringResource(R.string.about_description), style = style, textAlign = align)
    Spacer(modifier = Modifier.height(10.dp))
    Text(
        text = stringResource(R.string.about_features),
        style = style,
        textAlign = align,
        color = colors.onSurfaceVariant,
    )
}

private class AboutButton(
    val icon: ImageVector,
    val text: String,
    val modifier: Modifier,
    val onClick: () -> Unit,
)

@Composable
private fun Buttons(
    onOpen: (MainRoute) -> Unit,
    opener: @Composable (MainRoute) -> Modifier,
) {
    val context = LocalContext.current
    val buttons =
        listOf(
            AboutButton(Icons.Filled.Language, stringResource(R.string.about_website), Modifier) {
                context.openUrl(WEBSITE_URL)
            },
            AboutButton(
                Icons.Filled.FavoriteBorder,
                stringResource(R.string.about_credits),
                opener(MainRoute.SETTINGS_CREDITS),
            ) { onOpen(MainRoute.SETTINGS_CREDITS) },
            AboutButton(
                Icons.Filled.Gavel,
                stringResource(R.string.about_license),
                opener(MainRoute.SETTINGS_LICENSES),
            ) { onOpen(MainRoute.SETTINGS_LICENSES) },
        )
    BoxWithConstraints(modifier = Modifier.widthIn(max = MOST_BUTTONS)) {
        val each = (maxWidth - BUTTON_SPACE * (buttons.size - 1)) / buttons.size
        // In some languages the texts only fit under the icons.
        val measurer = rememberTextMeasurer()
        val style = MaterialTheme.typography.labelLarge
        val longest = buttons.maxOf { measurer.measure(it.text, style, maxLines = 1).size.width }
        val beside = with(LocalDensity.current) { longest.toDp() } + ICON + BUTTON_SPACE * 2 + 1.dp <= each
        Row(horizontalArrangement = Arrangement.spacedBy(BUTTON_SPACE)) {
            buttons.forEach { ButtonBox(it, beside, Modifier.weight(1f)) }
        }
    }
}

@Composable
private fun ButtonBox(
    button: AboutButton,
    beside: Boolean,
    modifier: Modifier,
) {
    val colors = MaterialTheme.colorScheme
    val onTV = LocalTVSettingsPage.current
    val interaction = remember { MutableInteractionSource() }
    val focused by interaction.collectIsFocusedAsState()
    val chosen = onTV && focused
    val content = if (chosen) colors.onPrimary else colors.onSurface
    // The art's lines would make the texts hard to read.
    val solid = colors.onSurface.copy(alpha = 0.08f).compositeOver(colors.background.copy(alpha = 0.85f))
    val inside =
        modifier
            .then(button.modifier)
            .clip(BUTTON_SHAPE)
            .background(if (chosen) colors.primary else solid)
            .border(1.dp, colors.onSurface.copy(alpha = if (chosen) 0f else 0.12f), BUTTON_SHAPE)
            .clickable(interaction, if (onTV) null else LocalIndication.current, onClick = button.onClick)
            .padding(horizontal = 6.dp, vertical = if (beside) 12.dp else 8.dp)
    val icon = @Composable { Icon(button.icon, contentDescription = null, Modifier.size(ICON), tint = content) }
    val style = MaterialTheme.typography.labelLarge.copy(color = content, textAlign = TextAlign.Center)
    if (beside) {
        Row(
            modifier = inside,
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(8.dp, Alignment.CenterHorizontally),
        ) {
            icon()
            Text(text = button.text, style = style, maxLines = 1)
        }
    } else {
        Column(modifier = inside, horizontalAlignment = Alignment.CenterHorizontally) {
            icon()
            Spacer(modifier = Modifier.height(4.dp))
            BasicText(
                text = button.text,
                style = style,
                maxLines = 1,
                autoSize = TextAutoSize.StepBased(minFontSize = 8.sp, maxFontSize = style.fontSize),
            )
        }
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

private const val APP_NAME = "NeoBandit"
private const val DEVELOPER = "DCXZero"
private const val WEBSITE_URL = "https://dcxzero.github.io/NeoBandit/"
private val MOST_ICON = 260.dp
private val MOST_BUTTONS = 720.dp
private val BUTTON_SPACE = 10.dp
private val BUTTON_SHAPE = RoundedCornerShape(8.dp)
private val ICON = 20.dp
private val SPACE = 16.dp
