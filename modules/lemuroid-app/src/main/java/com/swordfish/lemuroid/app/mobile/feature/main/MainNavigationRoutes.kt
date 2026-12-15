package com.swordfish.lemuroid.app.mobile.feature.main

import androidx.annotation.StringRes
import androidx.compose.animation.AnimatedContentScope
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Favorite
import androidx.compose.material.icons.filled.FavoriteBorder
import androidx.compose.material.icons.filled.Home
import androidx.compose.material.icons.filled.Search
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
    SETTINGS_ADVANCED(
        route = "settings/advanced",
        titleId = R.string.settings_title_advanced_settings,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_CORES(
        route = "settings/cores",
        titleId = R.string.settings_title_core_settings,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_FAST_FORWARD(
        route = "settings/fastforward",
        titleId = R.string.settings_category_fast_forward,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_TOUCH_BUTTONS(
        route = "settings/touchbuttons",
        titleId = R.string.touch_buttons_title,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_ABOUT(
        route = "settings/about",
        titleId = R.string.settings_title_about,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_ARTWORK(
        route = "settings/artwork",
        titleId = R.string.settings_title_artwork_per_system,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_VIDEO_FILTER(
        route = "settings/videofilter",
        titleId = R.string.display_filter,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_BIOS(
        route = "settings/bios",
        titleId = R.string.settings_title_display_bios_info,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_INPUT_DEVICES(
        route = "settings/inputdevices",
        titleId = R.string.settings_title_gamepad_settings,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_THEME(
        route = "settings/theme",
        titleId = R.string.settings_title_theme,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_DOWNLOADS(
        route = "settings/downloads",
        titleId = R.string.downloads_title,
        parent = SETTINGS,
        showBottomNavigation = false,
    ),
    SETTINGS_SAVE_SYNC(
        route = "settings/savesync",
        titleId = R.string.settings_title_save_sync,
        parent = SETTINGS,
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
    FAVORITES(MainRoute.FAVORITES, R.string.favorites, Icons.Filled.Favorite, Icons.Filled.FavoriteBorder),
    SYSTEMS(MainRoute.SYSTEMS, R.string.title_systems, Icons.Filled.VideogameAsset, Icons.Outlined.VideogameAsset),
    SEARCH(MainRoute.SEARCH, R.string.title_search, Icons.Filled.Search, Icons.Outlined.Search),
}

/**
 * Lemuroid-S: back one page, never leaving an empty screen. A page opened on its own (e.g. straight
 * from the TV home) has nothing under it: it goes to its parent page instead.
 */
fun NavController.goBack(current: MainRoute) {
    if (previousBackStackEntry != null) {
        popBackStack()
        return
    }
    val parent = current.parent ?: return
    val currentId = currentDestination?.id ?: return
    navigate(parent.route) { popUpTo(currentId) { inclusive = true } }
}
