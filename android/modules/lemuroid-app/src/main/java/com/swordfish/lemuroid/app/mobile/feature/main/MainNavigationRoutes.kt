package com.swordfish.lemuroid.app.mobile.feature.main

import androidx.annotation.StringRes
import androidx.compose.animation.AnimatedContentScope
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Home
import androidx.compose.material.icons.filled.Search
import androidx.compose.material.icons.filled.Star
import androidx.compose.material.icons.filled.StarBorder
import androidx.compose.material.icons.filled.VideogameAsset
import androidx.compose.material.icons.outlined.Home
import androidx.compose.material.icons.outlined.Search
import androidx.compose.material.icons.outlined.VideogameAsset
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.navigation.NamedNavArgument
import androidx.navigation.NavBackStackEntry
import androidx.navigation.NavController
import androidx.navigation.NavGraphBuilder
import androidx.navigation.NavType
import androidx.navigation.compose.composable
import androidx.navigation.navArgument
import com.swordfish.lemuroid.R

fun NavGraphBuilder.composable(
    route: MainRoute,
    content: @Composable AnimatedContentScope.(NavBackStackEntry) -> Unit,
) {
    this.composable(route = route.route, arguments = route.arguments) { entry ->
        ScreenTransitionContent { content(entry) }
    }
}

fun NavController.navigateToRoute(route: MainRoute) {
    this.navigate(route.route)
}

enum class MainRoute(
    val route: String,
    @StringRes val titleId: Int,
    val parent: MainRoute? = null,
    val arguments: List<NamedNavArgument> = emptyList(),
    val showBottomNavigation: Boolean = true,
) {
    HOME(
        route = "home",
        titleId = R.string.title_home,
    ),
    FAVORITES(
        route = "favorites",
        titleId = R.string.favorites,
    ),
    SEARCH(
        route = "search",
        titleId = R.string.title_search,
    ),
    SYSTEMS(
        route = "systems/home",
        titleId = R.string.title_systems,
    ),
    SYSTEM_GAMES(
        route = "systems/{metaSystemId}",
        titleId = R.string.title_games,
        parent = SYSTEMS,
        listOf(navArgument("metaSystemId") { type = NavType.StringType }),
    ),
    SETTINGS(
        route = "settings/home",
        titleId = R.string.title_settings,
        showBottomNavigation = false,
    ),
    SETTINGS_GENERAL(
        route = "settings/general",
        titleId = R.string.settings_category_general,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_LIBRARY(
        route = "settings/library",
        titleId = R.string.settings_category_library,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_VIDEO(
        route = "settings/video",
        titleId = R.string.settings_category_video_and_sound,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_GAMES(
        route = "settings/games",
        titleId = R.string.title_games,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_CONTROLS(
        route = "settings/controls",
        titleId = R.string.settings_category_controls,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_ADVANCED(
        route = "settings/advanced",
        titleId = R.string.settings_category_advanced,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_CORES(
        route = "settings/cores",
        titleId = R.string.settings_title_core_settings,
        parent = SETTINGS_GAMES,
        showBottomNavigation = false,
    ),
    SETTINGS_TOUCH_BUTTONS(
        route = "settings/touchbuttons",
        titleId = R.string.touch_buttons_title,
        parent = SETTINGS_CONTROLS,
        showBottomNavigation = false,
    ),
    SETTINGS_HELP(
        route = "settings/help",
        titleId = R.string.settings_category_help,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_LOG(
        route = "settings/log",
        titleId = R.string.about_log,
        parent = SETTINGS_HELP,
        showBottomNavigation = false,
    ),
    SETTINGS_SYSTEMS(
        route = "settings/systems",
        titleId = R.string.about_systems,
        parent = SETTINGS_HELP,
        showBottomNavigation = false,
    ),
    SETTINGS_ABOUT(
        route = "settings/about",
        titleId = R.string.settings_title_about,
        parent = SETTINGS_HELP,
        showBottomNavigation = false,
    ),
    SETTINGS_CREDITS(
        route = "settings/credits",
        titleId = R.string.about_credits,
        parent = SETTINGS_ABOUT,
        showBottomNavigation = false,
    ),
    SETTINGS_LICENSES(
        route = "settings/licenses",
        titleId = R.string.about_license,
        parent = SETTINGS_HELP,
        showBottomNavigation = false,
    ),
    SETTINGS_ARTWORK(
        route = "settings/artwork",
        titleId = R.string.settings_title_artwork_per_system,
        parent = SETTINGS_LIBRARY,
        showBottomNavigation = false,
    ),
    SETTINGS_VIDEO_FILTER(
        route = "settings/videofilter",
        titleId = R.string.display_filter,
        parent = SETTINGS_VIDEO,
        showBottomNavigation = false,
    ),
    SETTINGS_BIOS(
        route = "settings/bios",
        titleId = R.string.settings_title_display_bios_info,
        parent = SETTINGS_LIBRARY,
        showBottomNavigation = false,
    ),
    SETTINGS_INPUT_DEVICES(
        route = "settings/inputdevices",
        titleId = R.string.settings_title_gamepad_settings,
        parent = SETTINGS_CONTROLS,
        showBottomNavigation = false,
    ),
    SETTINGS_THEME(
        route = "settings/theme",
        titleId = R.string.settings_title_theme,
        parent = SETTINGS_GENERAL,
        showBottomNavigation = false,
    ),
    SETTINGS_DOWNLOADS(
        route = "settings/downloads",
        titleId = R.string.downloads_title,
        parent = SETTINGS_LIBRARY,
        showBottomNavigation = false,
    ),
    SETTINGS_SAVE_SYNC(
        route = "settings/savesync",
        titleId = R.string.settings_title_save_sync,
        parent = SETTINGS_GAMES,
        showBottomNavigation = false,
    ),
    ;

    val root = root()

    private fun root(): MainRoute = parent?.root() ?: this

    companion object {
        fun findByRoute(route: String): MainRoute = values().first { it.route == route }
    }
}

enum class MainNavigationRoutes(
    val route: MainRoute,
    @StringRes val titleId: Int,
    val selectedIcon: ImageVector,
    val unselectedIcon: ImageVector,
) {
    HOME(MainRoute.HOME, R.string.title_home, Icons.Filled.Home, Icons.Outlined.Home),
    FAVORITES(MainRoute.FAVORITES, R.string.favorites, Icons.Filled.Star, Icons.Filled.StarBorder),
    SYSTEMS(MainRoute.SYSTEMS, R.string.title_systems, Icons.Filled.VideogameAsset, Icons.Outlined.VideogameAsset),
    SEARCH(MainRoute.SEARCH, R.string.title_search, Icons.Filled.Search, Icons.Outlined.Search),
}
