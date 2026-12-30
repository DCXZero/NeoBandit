package com.swordfish.lemuroid.app.mobile.feature.main

import android.content.Context
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.ContentTransform
import androidx.compose.animation.core.tween
import androidx.compose.animation.expandHorizontally
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.shrinkHorizontally
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material.icons.filled.Search
import androidx.compose.material.icons.outlined.CloudSync
import androidx.compose.material.icons.outlined.Settings
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextField
import androidx.compose.material3.TextFieldDefaults
import androidx.compose.material3.TopAppBar
import androidx.compose.material3.TopAppBarDefaults
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalFocusManager
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.navigation.NavController
import androidx.navigation.NavHostController
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LemuroidViewMode
import com.swordfish.lemuroid.app.shared.loading.LoadingBar
import com.swordfish.lemuroid.app.shared.savesync.SaveSyncWork

@Composable
fun MainTopBar(
    currentRoute: MainRoute,
    navController: NavHostController,
    onUpdateQueryString: (String) -> Unit,
    mainUIState: MainViewModel.UiState,
) {
    Column {
        LemuroidTopAppBar(
            route = currentRoute,
            navController = navController,
            mainUIState = mainUIState,
            onUpdateQueryString = onUpdateQueryString,
        )

        // Still there while it goes away.
        var name by remember { mutableStateOf(mainUIState.operationInProgress) }
        if (mainUIState.operationInProgress != null) name = mainUIState.operationInProgress
        AnimatedVisibility(mainUIState.operationInProgress != null) {
            Row(
                modifier = Modifier.fillMaxWidth().padding(horizontal = 16.dp).padding(bottom = 8.dp),
                horizontalArrangement = Arrangement.spacedBy(12.dp, Alignment.CenterHorizontally),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                LoadingBar()
                Text(
                    text = name?.let { stringResource(it) }.orEmpty(),
                    modifier = Modifier.weight(1f, fill = false),
                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis,
                    style = MaterialTheme.typography.labelMedium,
                )
            }
        }
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun LemuroidTopAppBar(
    route: MainRoute,
    navController: NavController,
    mainUIState: MainViewModel.UiState,
    onUpdateQueryString: (String) -> Unit,
) {
    val context = LocalContext.current

    TopAppBar(
        // NeoBandit: the title and buttons crossfade with the screen, as the content does.
        title = {
            Row(verticalAlignment = Alignment.CenterVertically) {
                AppHead(visible = route.isTab && route != MainRoute.SEARCH)
                AnimatedContent(
                    targetState = route,
                    contentKey = { (it == MainRoute.SEARCH) to it.titleId },
                    transitionSpec = { topBarFade() },
                    label = "topBarTitle",
                ) { shownRoute ->
                    if (shownRoute == MainRoute.SEARCH) {
                        LemuroidSearchView(
                            mainUIState = mainUIState,
                            onUpdateQueryString = onUpdateQueryString,
                        )
                    } else {
                        Text(text = stringResource(shownRoute.titleId))
                    }
                }
            }
        },
        colors =
            TopAppBarDefaults.topAppBarColors(
                // NeoBandit: standard look: the bar is part of the page (with its corner light).
                scrolledContainerColor = Color.Transparent,
                containerColor = Color.Transparent,
            ),
        navigationIcon = {
            AnimatedVisibility(
                visible = route.parent != null,
                enter = fadeIn(tween(SCREEN_FADE_MS)),
                exit = fadeOut(tween(SCREEN_FADE_MS)),
            ) {
                // A second tap while the arrow fades out must not close the first page: the screen would be empty.
                IconButton(
                    onClick = { if (navController.previousBackStackEntry != null) navController.popBackStack() },
                ) {
                    Icon(
                        Icons.AutoMirrored.Filled.ArrowBack,
                        stringResource(id = R.string.back),
                    )
                }
            }
        },
        actions = {
            AnimatedContent(
                targetState = route,
                transitionSpec = { topBarFade() },
                label = "topBarActions",
            ) { shownRoute ->
                LemuroidTopBarActions(
                    route = shownRoute,
                    navController = navController,
                    context = context,
                    saveSyncEnabled = mainUIState.saveSyncEnabled,
                    operationsInProgress = mainUIState.operationInProgress != null,
                )
            }
        },
    )
}

/** NeoBandit: the raccoon, on the tabs. Not on the narrowest phones: the titles need the space. */
@Composable
private fun AppHead(visible: Boolean) {
    if (LocalConfiguration.current.screenWidthDp < HEAD_MIN_SCREEN_DP) return
    AnimatedVisibility(
        visible = visible,
        enter = fadeIn(tween(SCREEN_FADE_MS)) + expandHorizontally(tween(SCREEN_FADE_MS)),
        exit = fadeOut(tween(SCREEN_FADE_MS)) + shrinkHorizontally(tween(SCREEN_FADE_MS)),
    ) {
        Image(
            painter = painterResource(R.drawable.app_head),
            contentDescription = null,
            modifier = Modifier.padding(end = 10.dp).size(28.dp),
        )
    }
}

/** The bottom bar's pages. */
private val MainRoute.isTab get() = showBottomNavigation && parent == null

private const val HEAD_MIN_SCREEN_DP = 360

private fun topBarFade(): ContentTransform = fadeIn(tween(SCREEN_FADE_MS)) togetherWith fadeOut(tween(SCREEN_FADE_MS))

@Composable
fun LemuroidTopBarActions(
    route: MainRoute,
    navController: NavController,
    context: Context,
    saveSyncEnabled: Boolean,
    operationsInProgress: Boolean,
) {
    Row {
        // NeoBandit: this screen's layout (large tiles, small tiles, list); shows the one in use.
        LemuroidViewMode.forRoute(route)?.let { mode ->
            val layout = mode.rememberLayout().value
            IconButton(onClick = { mode.next(context) }) {
                Icon(layout.icon, stringResource(layout.labelId))
            }
        }
        if (saveSyncEnabled) {
            IconButton(
                onClick = { SaveSyncWork.enqueueManualWork(context.applicationContext) },
                enabled = !operationsInProgress,
            ) {
                Icon(
                    Icons.Outlined.CloudSync,
                    stringResource(R.string.save_sync),
                )
            }
        }
        if (route.showBottomNavigation) {
            IconButton(
                onClick = { navController.navigate(MainRoute.SETTINGS.route) { launchSingleTop = true } },
            ) {
                Icon(
                    Icons.Outlined.Settings,
                    stringResource(R.string.settings),
                )
            }
        }
    }
}

@Composable
private fun LemuroidSearchView(
    mainUIState: MainViewModel.UiState,
    onUpdateQueryString: (String) -> Unit,
) {
    val focusRequester = remember { FocusRequester() }
    val focusManager = LocalFocusManager.current

    LaunchedEffect(Unit) {
        focusRequester.requestFocus()
    }

    Box(
        modifier =
            Modifier
                .fillMaxWidth()
                .height(56.dp),
    ) {
        Surface(
            modifier =
                Modifier
                    .fillMaxSize()
                    .padding(top = 8.dp, bottom = 8.dp, end = 8.dp),
            shape = RoundedCornerShape(100),
            tonalElevation = 16.dp,
        ) { }

        TextField(
            value = mainUIState.searchQuery,
            modifier =
                Modifier
                    .fillMaxSize()
                    .focusRequester(focusRequester),
            textStyle = MaterialTheme.typography.bodyMedium,
            leadingIcon = { Icon(Icons.Default.Search, contentDescription = null) },
            onValueChange = { onUpdateQueryString(it) },
            singleLine = true,
            keyboardActions =
                KeyboardActions(
                    onDone = { focusManager.clearFocus(true) },
                ),
            colors =
                TextFieldDefaults.colors(
                    focusedContainerColor = Color.Transparent,
                    unfocusedContainerColor = Color.Transparent,
                    focusedIndicatorColor = Color.Transparent,
                    unfocusedIndicatorColor = Color.Transparent,
                ),
        )
    }
}
