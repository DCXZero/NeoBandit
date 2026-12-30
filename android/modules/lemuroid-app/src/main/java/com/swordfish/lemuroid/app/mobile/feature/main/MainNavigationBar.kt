package com.swordfish.lemuroid.app.mobile.feature.main

import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.tween
import androidx.compose.animation.expandVertically
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.shrinkVertically
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.NavigationBarItemDefaults
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.lerp
import androidx.compose.ui.layout.onSizeChanged
import androidx.compose.ui.res.stringResource
import androidx.navigation.NavGraph.Companion.findStartDestination
import androidx.navigation.NavHostController

/** [onHeight]: in pixels; 0 without it. */
@Composable
fun MainNavigationBar(
    currentRoute: MainRoute?,
    navController: NavHostController,
    onHeight: (Int) -> Unit = {},
) {
    // Nothing around it: Scaffold keeps the pages clear of the system's buttons only while its bottom bar is empty.
    AnimatedVisibility(
        visible = currentRoute?.showBottomNavigation != false,
        modifier = Modifier.onSizeChanged { onHeight(it.height) },
        // NeoBandit: in step with the screen crossfade.
        enter = expandVertically(tween(SCREEN_FADE_MS)) + fadeIn(tween(SCREEN_FADE_MS)),
        exit = shrinkVertically(tween(SCREEN_FADE_MS)) + fadeOut(tween(SCREEN_FADE_MS)),
    ) {
        DisposableEffect(Unit) {
            onDispose { onHeight(0) }
        }
        LemuroidNavigationBar(currentRoute, navController)
    }
}

@Composable
private fun LemuroidNavigationBar(
    currentRoute: MainRoute?,
    navController: NavHostController,
) {
    NavigationBar(modifier = Modifier.fillMaxWidth()) {
        MainNavigationRoutes.values().forEach { destination ->
            val isSelected = currentRoute?.root == destination.route
            val iconDrawable = if (isSelected) destination.selectedIcon else destination.unselectedIcon

            NavigationBarItem(
                icon = {
                    Icon(
                        imageVector = iconDrawable,
                        contentDescription = stringResource(destination.titleId),
                    )
                },
                label = { Text(stringResource(destination.titleId)) },
                selected = isSelected,
                // NeoBandit: the selected button's highlight halfway between Material's default
                // (secondary) and the accent colour, so it carries a bit more of the wallpaper colour.
                colors =
                    NavigationBarItemDefaults.colors(
                        indicatorColor =
                            lerp(
                                MaterialTheme.colorScheme.secondaryContainer,
                                MaterialTheme.colorScheme.primaryContainer,
                                0.5f,
                            ),
                    ),
                onClick = {
                    navController.navigate(destination.route.route) {
                        // Pop up to the start destination of the graph to
                        // avoid building up a large stack of destinations
                        // on the back stack as users select items
                        popUpTo(navController.graph.findStartDestination().id) {
                            saveState = false
                        }
                        // Avoid multiple copies of the same destination when
                        // reselecting the same item
                        launchSingleTop = true
                        // Restore state when reselecting a previously selected item
                        restoreState = false
                    }
                },
            )
        }
    }
}
