package com.swordfish.lemuroid.app.tv.game

import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.viewinterop.AndroidView
import androidx.lifecycle.compose.LocalLifecycleOwner
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.shared.game.BaseGameScreenViewModel

@Composable
fun TVGameScreen(viewModel: BaseGameScreenViewModel) {
    val localContext = LocalContext.current
    val lifecycle = LocalLifecycleOwner.current

    AndroidView(
        modifier = Modifier.fillMaxSize(),
        factory = {
            viewModel.createRetroView(localContext, lifecycle)
        },
    )

    // NeoBandit: Settings > Show framerate, as on phones.
    val framerateCounterMode = remember { viewModel.framerateCounterMode() }.collectAsState()
    val framerateRight = viewModel.framerateCounterRight.collectAsState()
    if (framerateCounterMode.value != SettingsManager.FRAMERATE_OFF) {
        com.swordfish.lemuroid.app.mobile.feature.game.FramerateCounter(
            viewModel,
            detailed = framerateCounterMode.value == SettingsManager.FRAMERATE_DETAILED,
            right = framerateRight.value,
        )
    }

    com.swordfish.lemuroid.app.mobile.feature.game
        .FastForwardOverlay(viewModel.fastForwardSpeed.collectAsState().value, right = !framerateRight.value)

    com.swordfish.lemuroid.app.mobile.feature.game
        .GameMessageOverlay(viewModel, centered = false)

    val isLoading =
        viewModel.loadingState
            .collectAsState(true)
            .value

    if (isLoading) {
        Box(
            modifier = Modifier.fillMaxSize(),
            contentAlignment = Alignment.Center,
        ) {
            CircularProgressIndicator()
        }
    }
}
