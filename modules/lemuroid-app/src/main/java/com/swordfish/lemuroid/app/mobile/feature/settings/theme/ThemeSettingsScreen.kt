package com.swordfish.lemuroid.app.mobile.feature.settings.theme

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsFocusedAsState
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Check
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.luminance
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_DEFAULT
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_PRESETS
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_WALLPAPER
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_WALLPAPER_VIVID
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LocalDarkTheme
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.THEME_SYSTEM
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.appColorScheme
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.defaultAppColor
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.wallpaperColorsSupported
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidCardSettingsGroup
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsPage
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsSwitch
import com.swordfish.lemuroid.app.utils.android.settings.SettingsRadioRows
import com.swordfish.lemuroid.app.utils.android.settings.booleanPreferenceState
import com.swordfish.lemuroid.app.utils.android.settings.indexPreferenceState
import com.swordfish.lemuroid.app.utils.android.stringListResource

/**
 * NeoBandit: "Theme": light or dark, pure black and the theme color on one page. The app follows
 * each change right away, so every combination can be seen before leaving.
 */
@Composable
fun ThemeSettingsScreen(modifier: Modifier = Modifier) {
    LemuroidSettingsPage(modifier = modifier.fillMaxSize()) {
        LemuroidCardSettingsGroup(title = { Text(text = stringResource(R.string.settings_title_theme)) }) {
            SettingsRadioRows(
                state =
                    indexPreferenceState(
                        R.string.pref_key_theme,
                        THEME_SYSTEM,
                        stringListResource(R.array.pref_key_theme_values),
                    ),
                items = stringListResource(R.array.pref_key_theme_display_names),
            )
            // Pure black only applies to the dark theme: greyed out while the app is light.
            LemuroidSettingsSwitch(
                enabled = LocalDarkTheme.current,
                state = booleanPreferenceState(R.string.pref_key_pure_black, false),
                title = { Text(text = stringResource(id = R.string.settings_title_pure_black)) },
                subtitle = { Text(text = stringResource(id = R.string.settings_description_pure_black)) },
            )
        }
        LemuroidCardSettingsGroup(title = { Text(text = stringResource(R.string.settings_title_app_color)) }) {
            AppColorGrid()
        }
    }
}

/** The theme colors as dots, each named under it; the chosen one is ringed and ticked. */
@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun AppColorGrid() {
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

    FlowRow(
        modifier = Modifier.fillMaxWidth().padding(8.dp),
        horizontalArrangement = Arrangement.Center,
    ) {
        entries.forEachIndexed { index, (_, name) ->
            ColorSwatch(
                color = dots[index],
                name = name,
                selected = state.value == index,
                onClick = { state.value = index },
            )
        }
    }
}

@Composable
private fun ColorSwatch(
    color: Color,
    name: String,
    selected: Boolean,
    onClick: () -> Unit,
) {
    val interactionSource = remember { MutableInteractionSource() }
    val focused by interactionSource.collectIsFocusedAsState()
    Column(
        modifier =
            Modifier
                .width(84.dp)
                .clickable(
                    interactionSource = interactionSource,
                    indication = null,
                    role = Role.RadioButton,
                    onClick = onClick,
                ).border(
                    width = 2.dp,
                    color = if (focused) MaterialTheme.colorScheme.onSurface else Color.Transparent,
                    shape = RoundedCornerShape(12.dp),
                ).padding(vertical = 8.dp, horizontal = 4.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Box(
            modifier =
                Modifier
                    .size(44.dp)
                    .border(
                        width = 3.dp,
                        color = if (selected) MaterialTheme.colorScheme.onSurface else Color.Transparent,
                        shape = CircleShape,
                    ).padding(5.dp)
                    .background(color, CircleShape),
            contentAlignment = Alignment.Center,
        ) {
            if (selected) {
                Icon(
                    imageVector = Icons.Filled.Check,
                    contentDescription = null,
                    tint = if (color.luminance() > 0.5f) Color.Black else Color.White,
                    modifier = Modifier.size(20.dp),
                )
            }
        }
        Text(
            modifier = Modifier.padding(top = 4.dp),
            text = name,
            style = MaterialTheme.typography.labelSmall,
            textAlign = TextAlign.Center,
            maxLines = 2,
        )
    }
}
