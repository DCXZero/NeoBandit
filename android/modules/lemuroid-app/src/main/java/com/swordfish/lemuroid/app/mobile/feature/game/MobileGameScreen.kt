package com.swordfish.lemuroid.app.mobile.feature.game

import android.content.res.Configuration
import android.graphics.RectF
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.displayCutout
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.statusBars
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.layout.wrapContentHeight
import androidx.compose.foundation.layout.wrapContentSize
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Height
import androidx.compose.material.icons.filled.Opacity
import androidx.compose.material.icons.filled.OpenInFull
import androidx.compose.material.icons.filled.RotateLeft
import androidx.compose.material3.Card
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Slider
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.rotate
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.layout.layout
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.compose.ui.window.Dialog
import androidx.lifecycle.compose.LocalLifecycleOwner
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.shared.game.BaseGameScreenViewModel
import com.swordfish.lemuroid.app.shared.game.viewmodel.GameViewModelTouchControls.Companion.MENU_LOADING_ANIMATION_MILLIS
import com.swordfish.lemuroid.app.shared.input.RetroPadKeys
import com.swordfish.lemuroid.app.shared.settings.HapticFeedbackMode
import com.swordfish.lemuroid.lib.controller.ControllerConfig
import com.swordfish.touchinput.controller.R
import com.swordfish.touchinput.radial.LemuroidPadTheme
import com.swordfish.touchinput.radial.LocalLemuroidPadTheme
import com.swordfish.touchinput.radial.TouchButtons
import com.swordfish.touchinput.radial.TouchControlsConfig
import com.swordfish.touchinput.radial.TouchControlsView
import com.swordfish.touchinput.radial.settings.TouchControllerID
import com.swordfish.touchinput.radial.settings.TouchControllerSettingsManager
import com.swordfish.touchinput.radial.ui.LemuroidButtonPressFeedback
import kotlin.math.roundToInt

@Composable
fun MobileGameScreen(
    viewModel: BaseGameScreenViewModel,
    /** The controls take the window's touches (see GameActivity); null when they're gone. */
    onTouchControls: (TouchControlsView?) -> Unit,
) {
    // NeoBandit: below the status bar in portrait. In landscape it's hidden; swiping it in briefly
    // must not move the game, so no space is kept for it there.
    val portrait = LocalConfiguration.current.orientation != Configuration.ORIENTATION_LANDSCAPE
    val statusBarSpace = if (portrait) Modifier.windowInsetsPadding(WindowInsets.statusBars) else Modifier
    BoxWithConstraints(modifier = Modifier.fillMaxSize().then(statusBarSpace)) {
        val isLandscape = constraints.maxWidth > constraints.maxHeight

        LaunchedEffect(isLandscape) {
            val orientation =
                if (isLandscape) {
                    TouchControllerSettingsManager.Orientation.LANDSCAPE
                } else {
                    TouchControllerSettingsManager.Orientation.PORTRAIT
                }
            viewModel.onScreenOrientationChanged(orientation)
        }

        // Flows are made once (remember): a new flow on each recomposition starts over, e.g. tilt
        // recalibrating.
        val controllerConfigState = remember { viewModel.getTouchControllerConfig() }.collectAsState(null)
        val touchControlsVisibleState = remember { viewModel.isTouchControllerVisible() }.collectAsState(false)
        val density = LocalDensity.current
        val cutout = WindowInsets.displayCutout
        val touchControllerSettingsState =
            remember(density, cutout) { viewModel.getTouchControlsSettings(density, cutout) }
                .collectAsState(null)

        val fastForwardButtonVisible = remember { viewModel.isFastForwardButtonVisible() }.collectAsState(false)
        val fastForwardSpeed = viewModel.fastForwardSpeed.collectAsState()
        val turboButtonVisible = remember { viewModel.isTurboButtonVisible() }.collectAsState(false)
        val turboButtons = viewModel.turboButtons.collectAsState()
        val buttonRemaps = viewModel.retroGameView.buttonRemapsFlow.collectAsState()
        val gameAspectRatio = remember { viewModel.retroGameView.displayAspectRatioFlow }.collectAsState(0f)

        val touchControllerSettings = touchControllerSettingsState.value
        val currentControllerConfig = controllerConfigState.value
        val hapticFeedbackMode =
            remember { viewModel.getTouchHapticFeedbackMode() }.collectAsState(HapticFeedbackMode.NONE)
        val keypadShown = viewModel.keypad.shown.collectAsState()
        val keypadKeys = viewModel.keypad.keys

        val localContext = LocalContext.current
        val lifecycle = LocalLifecycleOwner.current

        // Where the game picture goes, in pixels: the controls work it out with their own places.
        val viewportState = remember { mutableStateOf<RectF?>(null) }
        val screenWidth = constraints.maxWidth
        val screenHeight = constraints.maxHeight

        AndroidView(
            modifier = Modifier.fillMaxSize(),
            factory = { viewModel.createRetroView(localContext, lifecycle) },
        )

        val viewport = viewportState.value
        LaunchedEffect(viewport, screenWidth, screenHeight) {
            val gameView = viewModel.retroGameView.retroGameViewFlow()
            if (viewport == null || screenWidth == 0 || screenHeight == 0) return@LaunchedEffect
            gameView.viewport =
                RectF(
                    viewport.left / screenWidth,
                    viewport.top / screenHeight,
                    viewport.right / screenWidth,
                    viewport.bottom / screenHeight,
                )
        }

        // In portrait the status bar's space above already holds (part of) the camera cutout.
        val statusBarTop = if (portrait) WindowInsets.statusBars.getTop(density) else 0
        val topInset = (cutout.getTop(density) - statusBarTop).coerceAtLeast(0)
        val controlsVisible =
            touchControllerSettings != null && currentControllerConfig != null && touchControlsVisibleState.value
        val remaps = buttonRemaps.value[0].orEmpty()
        val touchConfig =
            TouchControlsConfig(
                controller = currentControllerConfig?.touchControllerID ?: TouchControllerID.GB,
                settings = touchControllerSettings ?: TouchControllerSettingsManager.Settings(),
                landscape = isLandscape,
                visible = controlsVisible,
                overGame = currentControllerConfig?.allowTouchOverlay ?: true,
                sideMaxFraction = currentControllerConfig?.landscapeSideMaxFraction,
                aspectRatio = gameAspectRatio.value,
                topInset = topInset,
                fastForwardButton = fastForwardButtonVisible.value,
                turboButton = turboButtonVisible.value,
                keypadButton = keypadKeys != null,
                keypad = keypadKeys?.takeIf { keypadShown.value }?.map { it.label },
                remaps = remember(remaps) { remaps.toRetroPadTargets() },
            )
        val activeButtons =
            (if (fastForwardSpeed.value > 1) TouchButtons.mask(TouchButtons.FAST_FORWARD) else 0) or
                (if (keypadShown.value) TouchButtons.mask(TouchButtons.KEYPAD) else 0)

        val touchControls = remember { mutableStateOf<TouchControlsView?>(null) }
        AndroidView(
            modifier = Modifier.fillMaxSize(),
            factory = { context ->
                TouchControlsView(context, viewModel.touchListener) { viewportState.value = it }.also {
                    touchControls.value = it
                    onTouchControls(it)
                }
            },
            update = {
                it.config = touchConfig
                it.turboButtons = turboButtons.value
                it.activeButtons = activeButtons
                it.vibration =
                    when (hapticFeedbackMode.value) {
                        HapticFeedbackMode.NONE -> TouchControlsView.Vibration.NONE
                        HapticFeedbackMode.PRESS -> TouchControlsView.Vibration.PRESS
                        HapticFeedbackMode.PRESS_RELEASE -> TouchControlsView.Vibration.PRESS_AND_RELEASE
                    }
            },
            onRelease = {
                onTouchControls(null)
                it.close()
            },
        )
        // Straight to the controls: the sensor changes many times a second.
        LaunchedEffect(touchControls.value) {
            val controls = touchControls.value ?: return@LaunchedEffect
            viewModel.getTiltStates().collect { controls.tilt = it }
        }

        if (controlsVisible && viewport != null && currentControllerConfig != null && touchControllerSettings != null) {
            CompositionLocalProvider(LocalLemuroidPadTheme provides remember { LemuroidPadTheme() }) {
                GameScreenRunningCentralMenu(
                    modifier =
                        Modifier.layout { measurable, constraints ->
                            val placeable = measurable.measure(constraints.copy(minWidth = 0, minHeight = 0))
                            layout(constraints.maxWidth, constraints.maxHeight) {
                                placeable.place(
                                    (viewport.centerX() - placeable.width / 2f).roundToInt(),
                                    (viewport.centerY() - placeable.height / 2f).roundToInt(),
                                )
                            }
                        },
                    controllerConfig = currentControllerConfig,
                    touchControllerSettings = touchControllerSettings,
                    viewModel = viewModel,
                )
            }
        }

        val framerateCounterMode = remember { viewModel.framerateCounterMode() }.collectAsState()
        val framerateRight = viewModel.framerateCounterRight.collectAsState()
        if (framerateCounterMode.value != SettingsManager.FRAMERATE_OFF) {
            FramerateCounter(
                viewModel,
                detailed = framerateCounterMode.value == SettingsManager.FRAMERATE_DETAILED,
                right = framerateRight.value,
            )
        }

        // The touch controls light up instead.
        val touchVisible = touchControlsVisibleState.value
        GameSigns(
            fastForward = if (touchVisible && fastForwardButtonVisible.value) 1 else fastForwardSpeed.value,
            turbo = if (touchVisible) "" else viewModel.turboSign.collectAsState("").value,
            right = !framerateRight.value,
        )

        // Over all the rest. Controls that lie over the game leave only the middle free.
        val overGame = isLandscape && touchConfig.overGame
        GameNotices(
            viewModel,
            area = viewport.takeIf { controlsVisible && !overGame },
            centered = controlsVisible && overGame,
        )
    }
}

@Composable
private fun GameScreenRunningCentralMenu(
    modifier: Modifier = Modifier,
    viewModel: BaseGameScreenViewModel,
    touchControllerSettings: TouchControllerSettingsManager.Settings,
    controllerConfig: ControllerConfig,
) {
    val menuPressed = viewModel.isMenuPressed().collectAsState(false)
    Box(
        modifier = modifier.wrapContentSize(),
        contentAlignment = Alignment.Center,
    ) {
        LemuroidButtonPressFeedback(
            pressed = menuPressed.value,
            animationDurationMillis = MENU_LOADING_ANIMATION_MILLIS,
            icon = R.drawable.button_menu,
        )
        MenuEditTouchControls(viewModel, controllerConfig, touchControllerSettings)
    }
}

@Composable
private fun MenuEditTouchControls(
    viewModel: BaseGameScreenViewModel,
    controllerConfig: ControllerConfig,
    touchControllerSettings: TouchControllerSettingsManager.Settings,
) {
    val showEditControls = viewModel.isEditControlShown().collectAsState(false)
    if (!showEditControls.value) return

    Dialog(onDismissRequest = { viewModel.showEditControls(false) }) {
        Card(
            modifier =
                Modifier
                    .fillMaxWidth()
                    .wrapContentHeight(),
        ) {
            Column(
                modifier =
                    Modifier
                        .fillMaxWidth()
                        .wrapContentHeight()
                        .padding(8.dp),
                verticalArrangement = Arrangement.spacedBy(8.dp),
            ) {
                MenuEditTouchControlRow(
                    Icons.Default.OpenInFull,
                    stringResource(com.swordfish.lemuroid.R.string.touch_edit_size),
                    0f,
                ) {
                    Slider(
                        value = touchControllerSettings.scale,
                        onValueChange = {
                            viewModel.updateTouchControllerSettings(
                                touchControllerSettings.copy(scale = it),
                            )
                        },
                    )
                }
                MenuEditTouchControlRow(
                    Icons.Default.Height,
                    stringResource(com.swordfish.lemuroid.R.string.touch_edit_margin_x),
                    90f,
                ) {
                    Slider(
                        value = touchControllerSettings.marginX,
                        onValueChange = {
                            viewModel.updateTouchControllerSettings(
                                touchControllerSettings.copy(marginX = it),
                            )
                        },
                    )
                }
                MenuEditTouchControlRow(
                    Icons.Default.Height,
                    stringResource(com.swordfish.lemuroid.R.string.touch_edit_margin_y),
                    0f,
                ) {
                    Slider(
                        value = touchControllerSettings.marginY,
                        onValueChange = {
                            viewModel.updateTouchControllerSettings(
                                touchControllerSettings.copy(marginY = it),
                            )
                        },
                    )
                }
                MenuEditTouchControlRow(
                    Icons.Default.Opacity,
                    stringResource(com.swordfish.lemuroid.R.string.touch_edit_opacity),
                    0f,
                ) {
                    Slider(
                        value = touchControllerSettings.opacity,
                        valueRange = TouchControllerSettingsManager.MIN_OPACITY..1f,
                        // In steps of 10%. The others are exact: where the controls go.
                        steps = 8,
                        onValueChange = {
                            viewModel.updateTouchControllerSettings(
                                touchControllerSettings.copy(opacity = it),
                            )
                        },
                    )
                }
                if (controllerConfig.allowTouchRotation) {
                    MenuEditTouchControlRow(
                        Icons.Default.RotateLeft,
                        stringResource(com.swordfish.lemuroid.R.string.touch_edit_rotation),
                        0f,
                    ) {
                        Slider(
                            value = touchControllerSettings.rotation,
                            onValueChange = {
                                viewModel.updateTouchControllerSettings(
                                    touchControllerSettings.copy(rotation = it),
                                )
                            },
                        )
                    }
                }
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.Center,
                ) {
                    TextButton(
                        onClick = { viewModel.resetTouchControls() },
                        modifier = Modifier.padding(8.dp),
                    ) {
                        Text(text = stringResource(R.string.touch_customize_button_reset))
                    }
                    TextButton(
                        onClick = { viewModel.showEditControls(false) },
                        modifier = Modifier.padding(8.dp),
                    ) {
                        Text(text = stringResource(R.string.touch_customize_button_done))
                    }
                }
            }
        }
    }
}

@Composable
private fun MenuEditTouchControlRow(
    icon: ImageVector,
    label: String,
    rotation: Float,
    slider: @Composable () -> Unit,
) {
    Row(
        modifier = Modifier.fillMaxWidth(),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(8.dp),
    ) {
        Icon(
            modifier = Modifier.rotate(rotation),
            imageVector = icon,
            contentDescription = null,
        )
        // NeoBandit: each slider says what it changes.
        Column(modifier = Modifier.weight(1f)) {
            Text(text = label, style = MaterialTheme.typography.labelLarge)
            slider()
        }
    }
}

/** For each RetroPad button, the one the game gets instead (-1: nothing), from key codes. */
private fun Map<Int, Int?>.toRetroPadTargets(): List<Int> =
    List(TouchButtons.GAME_BUTTONS) { button ->
        val keyCode = RetroPadKeys.keyCode(button)
        if (keyCode == null || !containsKey(keyCode)) button else this[keyCode]?.let(RetroPadKeys::retroId) ?: -1
    }
