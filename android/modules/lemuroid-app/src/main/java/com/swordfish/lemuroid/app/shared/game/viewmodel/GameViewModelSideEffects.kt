package com.swordfish.lemuroid.app.shared.game.viewmodel

import androidx.annotation.DrawableRes
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.shared.game.GameMessage
import com.swordfish.touchinput.radial.sensors.TiltConfiguration
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

class GameViewModelSideEffects(
    private val scope: CoroutineScope,
) {
    sealed interface UiEffect {
        data class ShowMenu(
            val currentTiltConfiguration: TiltConfiguration,
            val tiltConfigurations: List<TiltConfiguration>,
        ) : UiEffect

        data class ShowMessage(
            val message: GameMessage,
        ) : UiEffect

        data object SuccessfulFinish : UiEffect

        data class FailureFinish(
            val message: String,
        ) : UiEffect

        data object LoadQuickSave : UiEffect

        data object SaveQuickSave : UiEffect

        data object ToggleFastForward : UiEffect
    }

    private val uiEffects = MutableSharedFlow<UiEffect>()

    fun getUiEffects(): Flow<UiEffect> = uiEffects

    fun showMessage(
        text: String,
        @DrawableRes icon: Int = R.drawable.ic_warning,
    ) {
        scope.launch {
            withContext(Dispatchers.Main) {
                uiEffects.emit(UiEffect.ShowMessage(GameMessage(text, icon)))
            }
        }
    }

    fun showMenu(
        tilt: GameViewModelTilt,
        inputs: GameViewModelInput,
    ) {
        scope.launch {
            val currentTiltConfiguration = tilt.currentConfiguration
            val tiltConfigurations = inputs.getAllTiltConfigurations()

            withContext(Dispatchers.Main) {
                uiEffects.emit(UiEffect.ShowMenu(currentTiltConfiguration, tiltConfigurations))
            }
        }
    }

    fun loadQuickSave() {
        scope.launch {
            withContext(Dispatchers.Main) {
                uiEffects.emit(UiEffect.LoadQuickSave)
            }
        }
    }

    fun requestSuccessfulFinish() {
        scope.launch {
            withContext(Dispatchers.Main) {
                uiEffects.emit(UiEffect.SuccessfulFinish)
            }
        }
    }

    fun requestFailureFinish(message: String) {
        scope.launch {
            withContext(Dispatchers.Main) {
                uiEffects.emit(UiEffect.FailureFinish(message))
            }
        }
    }

    fun saveQuickSave() {
        scope.launch {
            withContext(Dispatchers.Main) {
                uiEffects.emit(UiEffect.SaveQuickSave)
            }
        }
    }

    fun toggleFastForward() {
        scope.launch {
            withContext(Dispatchers.Main) {
                uiEffects.emit(UiEffect.ToggleFastForward)
            }
        }
    }
}
