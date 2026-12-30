package com.swordfish.lemuroid.app.mobile.feature.gamemenu

import androidx.compose.animation.AnimatedContentScope
import androidx.compose.runtime.Composable
import androidx.navigation.NavBackStackEntry
import androidx.navigation.NavController
import androidx.navigation.NavGraphBuilder
import androidx.navigation.compose.composable
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.main.ScreenTransitionContent

fun NavGraphBuilder.composable(
    route: GameMenuRoute,
    content: @Composable AnimatedContentScope.(NavBackStackEntry) -> Unit,
) {
    this.composable(route = route.route) { entry ->
        ScreenTransitionContent { content(entry) }
    }
}

fun NavController.navigateToRoute(route: GameMenuRoute) {
    this.navigate(route.route)
}

enum class GameMenuRoute(
    val route: String,
    val titleId: Int,
    val parent: GameMenuRoute?,
) {
    HOME(
        route = "home",
        titleId = R.string.game_menu_title,
        parent = null,
    ),
    SAVE(
        route = "save",
        titleId = R.string.game_menu_save,
        parent = HOME,
    ),
    LOAD(
        route = "load",
        titleId = R.string.game_menu_load,
        parent = HOME,
    ),
    OPTIONS(
        route = "options",
        titleId = R.string.game_menu_settings,
        parent = HOME,
    ),

    /** NeoBandit: the video filter, for this console or all of them. */
    VIDEO_FILTER(
        route = "video_filter",
        titleId = R.string.display_filter,
        parent = HOME,
    ),

    /** NeoBandit: the game's cheats. */
    CHEATS(
        route = "cheats",
        titleId = R.string.game_menu_cheats,
        parent = HOME,
    ),

    /** NeoBandit: the controllers' buttons (TVs). */
    CONTROLLERS(
        route = "controllers",
        titleId = R.string.settings_title_gamepad_settings,
        parent = HOME,
    ),

    /** NeoBandit: the choices of a list setting; its title comes from the setting. */
    CHOICE(
        route = "choice",
        titleId = R.string.game_menu_title,
        parent = HOME,
    ),
    ;

    fun canGoBack(): Boolean = parent != null

    companion object {
        fun findByRoute(route: String): GameMenuRoute = values().first { it.route == route }
    }
}
