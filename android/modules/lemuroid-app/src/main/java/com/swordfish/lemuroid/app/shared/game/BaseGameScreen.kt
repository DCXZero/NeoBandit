package com.swordfish.lemuroid.app.shared.game

import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.game.GameMessageOverlay
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.rememberIsTV
import com.swordfish.lemuroid.app.shared.game.viewmodel.GameViewModelRetroGameView
import com.swordfish.lemuroid.app.shared.loading.LoadingLayer
import com.swordfish.lemuroid.app.shared.loading.LoadingPanel
import kotlinx.coroutines.delay

@Composable
fun BaseGameScreen(
    viewModel: BaseGameScreenViewModel,
    gameScreen: @Composable (BaseGameScreenViewModel) -> Unit,
) {
    val gameState =
        viewModel
            .getGameState()
            .collectAsState(GameViewModelRetroGameView.GameState.Uninitialized)
            .value

    val isGameReady =
        gameState is GameViewModelRetroGameView.GameState.Loaded ||
            gameState is GameViewModelRetroGameView.GameState.Ready

    if (isGameReady) {
        // NeoBandit: saving, loading or restarting freezes the game for a moment; say so.
        val busy = viewModel.loadingState.collectAsState().value
        var showBusy by remember { mutableStateOf(false) }
        LaunchedEffect(busy) {
            if (busy) delay(BUSY_OVERLAY_DELAY_MS) // no flash for quick saves
            showBusy = busy
        }
        Box(modifier = Modifier.fillMaxSize()) {
            gameScreen(viewModel)
            AnimatedVisibility(visible = showBusy, enter = fadeIn(), exit = fadeOut()) {
                LoadingLayer(stringResource(R.string.game_busy))
            }
            // Over all the rest. Between the touch controls, when they are there.
            val touchControls = remember { viewModel.isTouchControllerVisible() }.collectAsState(false)
            GameMessageOverlay(viewModel, centered = touchControls.value && !rememberIsTV())
        }
    } else {
        val message = (gameState as? GameViewModelRetroGameView.GameState.Loading)?.message
        LoadingPanel(message = message ?: stringResource(R.string.game_loading_preparing_game))
    }
}

private const val BUSY_OVERLAY_DELAY_MS = 150L
