package com.swordfish.lemuroid.app.mobile.feature.settings.general

import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Apps
import androidx.compose.material.icons.filled.Build
import androidx.compose.material.icons.filled.Cloud
import androidx.compose.material.icons.filled.Info
import androidx.compose.material.icons.filled.SportsEsports
import androidx.compose.material.icons.filled.Tune
import androidx.compose.material.icons.filled.Tv
import androidx.compose.material.icons.filled.VideogameAsset
import androidx.compose.material3.Icon
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.res.stringResource
import androidx.navigation.NavController
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.main.MainRoute
import com.swordfish.lemuroid.app.mobile.feature.main.navigateToRoute
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidCardSettingsGroup
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsMenuLink
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsPage

/** NeoBandit: the settings' categories, the same as in the desktop app, each one a page. */
@Composable
fun SettingsScreen(
    modifier: Modifier = Modifier,
    isSaveSyncSupported: Boolean,
    navController: NavController,
) {
    LemuroidSettingsPage(modifier = modifier) {
        LemuroidCardSettingsGroup {
            Category(
                navController,
                MainRoute.SETTINGS_GENERAL,
                Icons.Filled.Tune,
                R.string.settings_title_theme,
                R.string.settings_title_language,
                R.string.settings_title_start_screen,
            )
            Category(
                navController,
                MainRoute.SETTINGS_LIBRARY,
                Icons.Filled.Apps,
                R.string.downloads_title,
                R.string.settings_category_artwork,
                R.string.settings_title_display_bios_info,
            )
            Category(
                navController,
                MainRoute.SETTINGS_VIDEO,
                Icons.Filled.Tv,
                R.string.display_filter,
                R.string.settings_title_show_framerate,
                R.string.settings_title_volume,
            )
            Category(
                navController,
                MainRoute.SETTINGS_GAMES,
                Icons.Filled.VideogameAsset,
                R.string.game_menu_state_autosave,
                R.string.settings_category_fast_forward,
                R.string.settings_title_core_settings,
            )
            Category(
                navController,
                MainRoute.SETTINGS_CONTROLS,
                Icons.Filled.SportsEsports,
                R.string.settings_title_gamepad_settings,
                R.string.settings_title_enable_rumble,
            )
            if (isSaveSyncSupported) {
                Category(
                    navController,
                    MainRoute.SETTINGS_SAVE_SYNC,
                    Icons.Filled.Cloud,
                    R.string.settings_description_save_sync,
                )
            }
            Category(
                navController,
                MainRoute.SETTINGS_ADVANCED,
                Icons.Filled.Build,
                R.string.main_folder_setting_title,
                R.string.settings_title_reset_settings,
            )
            Category(
                navController,
                MainRoute.SETTINGS_ABOUT,
                Icons.Filled.Info,
                R.string.settings_description_about,
            )
        }
    }
}

/** A category's row: its name, and a few of the settings in it, or what it's for. */
@Composable
private fun Category(
    navController: NavController,
    route: MainRoute,
    icon: ImageVector,
    vararg examples: Int,
) {
    val names = examples.map { stringResource(it) }.joinToString("\u00A0· ")
    LemuroidSettingsMenuLink(
        icon = { Icon(icon, contentDescription = null) },
        title = { Text(text = stringResource(route.titleId)) },
        subtitle = { Text(text = names) },
        onClick = { navController.navigateToRoute(route) },
    )
}
