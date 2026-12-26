package com.swordfish.lemuroid.app.mobile.feature.settings.general

import android.content.Intent
import android.net.Uri
import android.os.Build
import android.provider.Settings
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.navigation.NavController
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.main.AppUpdateRequests
import com.swordfish.lemuroid.app.mobile.feature.main.MainRoute
import com.swordfish.lemuroid.app.mobile.feature.main.navigateToRoute
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_PRESETS
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_WALLPAPER
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_WALLPAPER_VIVID
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.THEME_SYSTEM
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.defaultAppColor
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.rememberIsTV
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidCardSettingsGroup
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsList
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsMenuLink
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsPage
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsSwitch
import com.swordfish.lemuroid.app.utils.android.settings.booleanPreferenceState
import com.swordfish.lemuroid.app.utils.android.settings.indexPreferenceState
import com.swordfish.lemuroid.app.utils.android.stringListResource
import com.swordfish.lemuroid.ext.feature.update.AppUpdater

/** NeoBandit: how the app looks, how it starts, its updates, and the advanced settings. */
@Composable
fun GeneralSettingsScreen(
    modifier: Modifier = Modifier,
    navController: NavController,
) {
    val context = LocalContext.current
    val isTV = rememberIsTV()
    val updater = remember { AppUpdater(context.applicationContext) }
    LemuroidSettingsPage(modifier = modifier) {
        LemuroidCardSettingsGroup(
            title = { Text(text = stringResource(id = R.string.settings_category_appearance)) },
        ) {
            ThemeSetting(navController)
            // NeoBandit: Android 13+ lets each app have its own language; this opens that page.
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                LemuroidSettingsMenuLink(
                    title = { Text(text = stringResource(id = R.string.settings_title_language)) },
                    subtitle = { Text(text = stringResource(id = R.string.settings_description_language)) },
                    onClick = {
                        val pkg = Uri.fromParts("package", context.packageName, null)
                        // Some Android 13 builds (TV, Go) lack the per-app language page.
                        runCatching { context.startActivity(Intent(Settings.ACTION_APP_LOCALE_SETTINGS, pkg)) }
                            .recoverCatching {
                                context.startActivity(Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, pkg))
                            }
                    },
                )
            }
            // The TV interface has no portrait mode.
            if (!isTV) {
                LemuroidSettingsSwitch(
                    state = booleanPreferenceState(R.string.pref_key_menus_portrait, true),
                    title = { Text(text = stringResource(id = R.string.settings_title_menus_portrait)) },
                    subtitle = { Text(text = stringResource(id = R.string.settings_description_menus_portrait)) },
                )
            }
        }
        LemuroidCardSettingsGroup(
            title = { Text(text = stringResource(id = R.string.settings_category_start)) },
        ) {
            // The TV interface has an All games page, with the favorites on Home.
            val startValues = if (isTV) R.array.tv_start_screen_values else R.array.pref_key_start_screen_values
            val startNames =
                if (isTV) R.array.tv_start_screen_display_names else R.array.pref_key_start_screen_display_names
            LemuroidSettingsList(
                state = indexPreferenceState(R.string.pref_key_start_screen, "home", stringListResource(startValues)),
                title = { Text(text = stringResource(id = R.string.settings_title_start_screen)) },
                items = stringListResource(startNames),
            )
            LemuroidSettingsSwitch(
                state = booleanPreferenceState(R.string.pref_key_open_last_game, false),
                title = { Text(text = stringResource(id = R.string.settings_title_open_last_game)) },
                subtitle = { Text(text = stringResource(id = R.string.settings_description_open_last_game)) },
            )
        }
        // GitHub version only (Google Play updates the app itself).
        if (updater.isSupported) {
            LemuroidCardSettingsGroup(
                title = { Text(text = stringResource(id = R.string.settings_category_updates)) },
            ) {
                LemuroidSettingsMenuLink(
                    title = { Text(text = stringResource(id = R.string.settings_title_check_updates)) },
                    subtitle = { Text(text = stringResource(id = R.string.settings_description_check_updates)) },
                    onClick = { AppUpdateRequests.manualCheck.tryEmit(Unit) },
                )
                LemuroidSettingsList(
                    state =
                        indexPreferenceState(
                            AppUpdater.PREF_FREQUENCY,
                            AppUpdater.DEFAULT_FREQUENCY,
                            stringListResource(R.array.pref_key_update_frequency_values),
                        ),
                    title = { Text(text = stringResource(id = R.string.settings_title_update_frequency)) },
                    items = stringListResource(R.array.pref_key_update_frequency_display_names),
                )
            }
        }
        LemuroidCardSettingsGroup {
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.settings_title_advanced_settings)) },
                subtitle = {
                    Text(text = stringResource(id = R.string.settings_description_advanced_settings))
                },
                onClick = { navController.navigateToRoute(MainRoute.SETTINGS_ADVANCED) },
            )
        }
    }
}

/** NeoBandit: opens the Theme page; shows the current theme and color. */
@Composable
private fun ThemeSetting(navController: NavController) {
    val context = LocalContext.current
    val themeValues = stringListResource(R.array.pref_key_theme_values)
    val themeNames = stringListResource(R.array.pref_key_theme_display_names)
    val theme = indexPreferenceState(R.string.pref_key_theme, THEME_SYSTEM, themeValues)
    val presetNames = stringListResource(R.array.app_color_preset_names)
    val colorValues =
        listOf(APP_COLOR_WALLPAPER, APP_COLOR_WALLPAPER_VIVID) + APP_COLOR_PRESETS.map { it.first }
    val colorNames =
        listOf(
            stringResource(R.string.app_color_wallpaper),
            stringResource(R.string.app_color_wallpaper_vivid),
        ) + presetNames
    val color = indexPreferenceState(R.string.pref_key_app_color, defaultAppColor(), colorValues)
    LemuroidSettingsMenuLink(
        title = { Text(text = stringResource(id = R.string.settings_title_theme)) },
        subtitle = {
            Text(text = "${themeNames.getOrElse(theme.value) { "" }} · ${colorNames.getOrElse(color.value) { "" }}")
        },
        onClick = { navController.navigateToRoute(MainRoute.SETTINGS_THEME) },
    )
}
