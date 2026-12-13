package com.swordfish.lemuroid.app.mobile.feature.game

import android.content.res.Configuration
import android.graphics.RectF
import android.os.SystemClock
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.WindowInsetsSides
import androidx.compose.foundation.layout.displayCutout
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.only
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.statusBars
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.layout.wrapContentHeight
import androidx.compose.foundation.layout.wrapContentSize
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Height
import androidx.compose.material.icons.filled.OpenInFull
import androidx.compose.material.icons.filled.RotateLeft
import androidx.compose.material3.Card
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Slider
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.derivedStateOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.rotate
import androidx.compose.ui.geometry.Rect
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.layout.boundsInRoot
import androidx.compose.ui.layout.layoutId
import androidx.compose.ui.layout.onGloballyPositioned
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.AnnotatedString
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.text.withStyle
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.compose.ui.window.Dialog
import androidx.constraintlayout.compose.ConstraintLayout
import androidx.lifecycle.compose.LocalLifecycleOwner
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.shared.game.BaseGameScreenViewModel
import com.swordfish.lemuroid.app.shared.game.PerformanceStats
import com.swordfish.lemuroid.app.shared.game.viewmodel.GameViewModelTouchControls.Companion.MENU_LOADING_ANIMATION_MILLIS
import com.swordfish.lemuroid.app.shared.settings.HapticFeedbackMode
import com.swordfish.lemuroid.lib.controller.ControllerConfig
import com.swordfish.touchinput.controller.R
import com.swordfish.touchinput.radial.LemuroidPadTheme
import com.swordfish.touchinput.radial.LocalButtonRemaps
import com.swordfish.touchinput.radial.LocalFastForwardActive
import com.swordfish.touchinput.radial.LocalFastForwardButtonEnabled
import com.swordfish.touchinput.radial.LocalKeypadButtonEnabled
import com.swordfish.touchinput.radial.LocalKeypadShown
import com.swordfish.touchinput.radial.LocalLemuroidPadTheme
import com.swordfish.touchinput.radial.LocalTurboButtonEnabled
import com.swordfish.touchinput.radial.LocalTurboKeys
import com.swordfish.touchinput.radial.layouts.DialSizeGroup
import com.swordfish.touchinput.radial.layouts.LocalDialSizeGroup
import com.swordfish.touchinput.radial.sensors.TiltConfiguration
import com.swordfish.touchinput.radial.settings.TouchControllerSettingsManager
import com.swordfish.touchinput.radial.ui.GlassSurface
import com.swordfish.touchinput.radial.ui.LemuroidButtonPressFeedback
import gg.padkit.PadKit
import gg.padkit.config.HapticFeedbackType
import gg.padkit.inputstate.InputState
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext
import kotlin.math.roundToInt

@Composable
fun MobileGameScreen(viewModel: BaseGameScreenViewModel) {
    // Lemuroid-S: below the status bar in portrait. In landscape it's hidden; swiping it in briefly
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

        val controllerConfigState = viewModel.getTouchControllerConfig().collectAsState(null)
        val touchControlsVisibleState = viewModel.isTouchControllerVisible().collectAsState(false)
        val touchControllerSettingsState =
            viewModel
                .getTouchControlsSettings(LocalDensity.current, WindowInsets.displayCutout)
                .collectAsState(null)

        val fastForwardButtonVisible = remember { viewModel.isFastForwardButtonVisible() }.collectAsState(false)
        val fastForwardActive = viewModel.fastForwardActive.collectAsState()
        val turboButtonVisible = remember { viewModel.isTurboButtonVisible() }.collectAsState(false)
        val turboKeys = viewModel.turboKeys.collectAsState(emptySet())
        val buttonRemaps = viewModel.retroGameView.buttonRemapsFlow.collectAsState()
        val gameAspectRatio = remember { viewModel.retroGameView.displayAspectRatioFlow }.collectAsState(0f)

        val touchControllerSettings = touchControllerSettingsState.value
        val currentControllerConfig = controllerConfigState.value

        val tiltConfiguration = viewModel.getTiltConfiguration().collectAsState(TiltConfiguration.Disabled)
        val tiltSimulatedStates = viewModel.getSimulatedTiltEvents().collectAsState(InputState())
        val tiltSimulatedControls = remember { derivedStateOf { tiltConfiguration.value.controlIds() } }

        val touchGamePads = currentControllerConfig?.getTouchControllerConfig()
        val leftGamePad = touchGamePads?.leftComposable
        val rightGamePad = touchGamePads?.rightComposable

        val hapticFeedbackMode =
            viewModel
                .getTouchHapticFeedbackMode()
                .collectAsState(HapticFeedbackMode.NONE)

        val padHapticFeedback =
            when (hapticFeedbackMode.value) {
                HapticFeedbackMode.NONE -> HapticFeedbackType.NONE
                HapticFeedbackMode.PRESS -> HapticFeedbackType.PRESS
                HapticFeedbackMode.PRESS_RELEASE -> HapticFeedbackType.PRESS_RELEASE
            }

        val viewportPosition = remember { mutableStateOf<Rect?>(null) }
        val keypadShown = viewModel.keypad.shown.collectAsState()
        val keypadKeys = viewModel.keypad.keys

        PadKit(
            modifier = Modifier.fillMaxSize(),
            onInputEvents = { viewModel.handleVirtualInputEvent(it) },
            hapticFeedbackType = padHapticFeedback,
            simulatedState = tiltSimulatedStates,
            simulatedControlIds = tiltSimulatedControls,
        ) {
            val localContext = LocalContext.current
            val lifecycle = LocalLifecycleOwner.current

            val fullScreenPosition = remember { mutableStateOf<Rect?>(null) }

            AndroidView(
                modifier =
                    Modifier
                        .fillMaxSize()
                        .onGloballyPositioned { fullScreenPosition.value = it.boundsInRoot() },
                factory = {
                    viewModel.createRetroView(localContext, lifecycle)
                },
            )

            val fullPos = fullScreenPosition.value
            val viewPos = viewportPosition.value

            LaunchedEffect(fullPos, viewPos) {
                val gameView = viewModel.retroGameView.retroGameViewFlow()
                if (fullPos == null || viewPos == null) return@LaunchedEffect
                val viewport =
                    RectF(
                        (viewPos.left - fullPos.left) / fullPos.width,
                        (viewPos.top - fullPos.top) / fullPos.height,
                        (viewPos.right - fullPos.left) / fullPos.width,
                        (viewPos.bottom - fullPos.top) / fullPos.height,
                    )
                gameView.viewport = viewport
            }

            ConstraintLayout(
                modifier = Modifier.fillMaxSize(),
                constraintSet =
                    GameScreenLayout.buildConstraintSet(
                        isLandscape,
                        currentControllerConfig?.allowTouchOverlay ?: true,
                        // Without the controls shown there's nothing to reach under.
                        pictureOverlap = if (touchControlsVisibleState.value) LANDSCAPE_PICTURE_OVERLAP else 0.dp,
                    ),
            ) {
                Box(
                    modifier =
                        Modifier
                            .layoutId(GameScreenLayout.CONSTRAINTS_GAME_VIEW)
                            .windowInsetsPadding(WindowInsets.displayCutout.only(WindowInsetsSides.Top))
                            .onGloballyPositioned { viewportPosition.value = it.boundsInRoot() },
                )

                val isVisible =
                    touchControllerSettings != null &&
                        currentControllerConfig != null &&
                        touchControlsVisibleState.value

                if (isVisible) {
                    // Lemuroid-S: both sides' main dials get the same size (see DialSizeGroup). Not made
                    // again when a slider moves: a new one starts empty, and until both sides reported
                    // again they had different sizes, leaving empty space above the controls.
                    val dialSizeGroup = remember(currentControllerConfig, isLandscape) { DialSizeGroup() }
                    CompositionLocalProvider(
                        LocalDialSizeGroup provides dialSizeGroup,
                        LocalLemuroidPadTheme provides LemuroidPadTheme(),
                        LocalFastForwardButtonEnabled provides fastForwardButtonVisible.value,
                        LocalFastForwardActive provides fastForwardActive.value,
                        LocalTurboButtonEnabled provides turboButtonVisible.value,
                        LocalTurboKeys provides turboKeys.value,
                        LocalKeypadButtonEnabled provides (keypadKeys != null),
                        LocalKeypadShown provides keypadShown.value,
                        LocalButtonRemaps provides buttonRemaps.value[0].orEmpty(),
                    ) {
                        if (!isLandscape) {
                            PadContainer(
                                modifier = Modifier.layoutId(GameScreenLayout.CONSTRAINTS_BOTTOM_CONTAINER),
                            )
                        } else if (!currentControllerConfig.allowTouchOverlay) {
                            PadContainer(
                                modifier = Modifier.layoutId(GameScreenLayout.CONSTRAINTS_LEFT_CONTAINER),
                            )
                            PadContainer(
                                modifier = Modifier.layoutId(GameScreenLayout.CONSTRAINTS_RIGHT_CONTAINER),
                            )
                        }

                        // Lemuroid-S: in landscape the controls go over the game. On wide (phone) screens
                        // each side is kept to the room beside the game picture (its real shape, live:
                        // a widescreen option widens it) plus about a quarter of a button, so wide
                        // layouts get smaller instead of covering it. They never go under their smallest
                        // sizes (DialSizeGroup.floorWidthPx): past that they cover the game. Squarish
                        // screens (tablets) have no room beside a 4:3 picture: there the controls keep
                        // their normal size; phones always follow the picture. See modules/lemuroid-touchinput/SIZING.md.
                        val density = LocalDensity.current
                        val aspectRatio = gameAspectRatio.value.takeIf { it > 0f } ?: DEFAULT_ASPECT_RATIO
                        val sideRoom = (maxWidth - maxHeight * aspectRatio) / 2f
                        val isWideScreen =
                            maxHeight < MAX_PHONE_LANDSCAPE_HEIGHT ||
                                (maxWidth - maxHeight * DEFAULT_ASPECT_RATIO) / 2f >= MIN_LANDSCAPE_SIDE_ROOM
                        val floorWidth = dialSizeGroup.floorWidthPx?.let { with(density) { it.toDp() } } ?: 0.dp
                        val floorHeight = dialSizeGroup.floorHeightPx?.let { with(density) { it.toDp() } } ?: 0.dp
                        val sideMaxFraction = currentControllerConfig.landscapeSideMaxFraction
                        val padWidthLimit =
                            if (isLandscape && currentControllerConfig.allowTouchOverlay && isWideScreen) {
                                Modifier.widthIn(max = maxOf(sideRoom + LANDSCAPE_PAD_OVERLAP, floorWidth))
                            } else if (isLandscape && sideMaxFraction != null) {
                                Modifier.widthIn(
                                    max = maxOf(maxWidth * sideMaxFraction, MIN_LANDSCAPE_SIDE_WIDTH, floorWidth),
                                )
                            } else if (!isLandscape) {
                                // Lemuroid-S: on short phones the game keeps at least about half the
                                // screen; the controls get smaller instead, down to their smallest sizes.
                                Modifier.heightIn(max = maxOf(maxHeight * PORTRAIT_MAX_CONTROLS_HEIGHT, floorHeight))
                            } else {
                                Modifier
                            }
                        leftGamePad?.invoke(
                            this,
                            Modifier.layoutId(GameScreenLayout.CONSTRAINTS_LEFT_PAD).then(padWidthLimit),
                            touchControllerSettings,
                        )
                        rightGamePad?.invoke(
                            this,
                            Modifier.layoutId(GameScreenLayout.CONSTRAINTS_RIGHT_PAD).then(padWidthLimit),
                            touchControllerSettings,
                        )

                        GameScreenRunningCentralMenu(
                            modifier = Modifier.layoutId(GameScreenLayout.CONSTRAINTS_GAME_CONTAINER),
                            controllerConfig = currentControllerConfig,
                            touchControllerSettings = touchControllerSettings,
                            viewModel = viewModel,
                        )
                    }
                }
            }
        }

        // Over the touch controls, so its keys take their touches first. Shown with them only, like its button.
        if (keypadKeys != null && keypadShown.value && touchControlsVisibleState.value) {
            KeypadOverlay(keypadKeys, viewportPosition.value, viewModel.keypad::onKey)
        }

        val framerateCounterMode = remember { viewModel.framerateCounterMode() }.collectAsState()
        if (framerateCounterMode.value != SettingsManager.FRAMERATE_OFF) {
            FramerateCounter(viewModel, detailed = framerateCounterMode.value == SettingsManager.FRAMERATE_DETAILED)
        }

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
}

@Composable
private fun PadContainer(modifier: Modifier = Modifier) {
    val theme = LocalLemuroidPadTheme.current
    GlassSurface(
        modifier = modifier,
        cornerRadius = theme.level0CornerRadius,
        fillColor = theme.level0Fill,
        shadowColor = theme.level0Shadow,
        shadowWidth = theme.level0ShadowWidth,
    )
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
        // Lemuroid-S: each slider says what it changes.
        Column(modifier = Modifier.weight(1f)) {
            Text(text = label, style = MaterialTheme.typography.labelLarge)
            slider()
        }
    }
}

/**
 * Lemuroid-S: small overlay with the new pictures put on screen per second (lower in 30 fps mode and
 * fast-forward) and the game's speed in percent (frames the core runs per second against its normal
 * framerate). Detailed adds CPU, GPU, RAM, temperatures and throttling from [PerformanceStats]; values
 * the device doesn't let apps read show a greyed NA. Updated once a second. Settings > Display > Show FPS.
 */
@Composable
internal fun FramerateCounter(
    viewModel: BaseGameScreenViewModel,
    detailed: Boolean = false,
) {
    var fps by remember { mutableStateOf<Pair<Int, Int>?>(null) }
    var stats by remember { mutableStateOf<PerformanceStats.Sample?>(null) }
    val context = LocalContext.current
    val format = stringResource(com.swordfish.lemuroid.R.string.framerate_overlay)

    LaunchedEffect(detailed) {
        val performanceStats = if (detailed) withContext(Dispatchers.IO) { PerformanceStats(context) } else null
        var previous = viewModel.getFrameCounters()
        var previousTime = SystemClock.elapsedRealtime()
        performanceStats?.let { withContext(Dispatchers.IO) { it.sample() } }
        while (true) {
            delay(1000)
            val current = viewModel.getFrameCounters()
            val now = SystemClock.elapsedRealtime()
            val seconds = (now - previousTime).coerceAtLeast(1) / 1000f
            if (current != null && previous != null) {
                val gameFps = (current[0] - previous[0]) / seconds
                val normalFps = current.getOrNull(2)?.let { it / 1000f } ?: 0f
                val speedPercent = if (normalFps > 0f) (gameFps / normalFps * 100).roundToInt() else 0
                val screenFps = (current[1] - previous[1]) / seconds
                fps = screenFps.roundToInt() to speedPercent
            }
            stats = performanceStats?.let { withContext(Dispatchers.IO) { it.sample() } }
            previous = current
            previousTime = now
        }
    }

    val (screenFps, speedPercent) = fps ?: return
    val text =
        if (!detailed) {
            AnnotatedString(String.format(format, screenFps, speedPercent))
        } else {
            detailedOverlayText(screenFps, speedPercent, stats)
        }
    Box(modifier = Modifier.fillMaxSize().windowInsetsPadding(WindowInsets.displayCutout).padding(8.dp)) {
        Text(
            text = text,
            color = androidx.compose.ui.graphics.Color.White,
            style = MaterialTheme.typography.labelSmall,
            modifier =
                Modifier
                    .background(
                        androidx.compose.ui.graphics.Color.Black
                            .copy(alpha = 0.6f),
                    ).padding(horizontal = 6.dp, vertical = 2.dp),
        )
    }
}

/** Lemuroid-S: the detailed overlay's lines; a value that can't be read is a greyed NA. */
@Composable
private fun detailedOverlayText(
    screenFps: Int,
    speedPercent: Int,
    stats: PerformanceStats.Sample?,
): AnnotatedString {
    val na = stringResource(com.swordfish.lemuroid.R.string.performance_na)
    val speed = stringResource(com.swordfish.lemuroid.R.string.performance_speed)
    val app = stringResource(com.swordfish.lemuroid.R.string.performance_app)
    val device = stringResource(com.swordfish.lemuroid.R.string.performance_device)
    val throttling = stringResource(com.swordfish.lemuroid.R.string.performance_throttling)
    val yes = stringResource(com.swordfish.lemuroid.R.string.performance_yes)
    val no = stringResource(com.swordfish.lemuroid.R.string.performance_no)
    val greyed =
        SpanStyle(
            color =
                androidx.compose.ui.graphics.Color.White
                    .copy(alpha = 0.45f),
        )

    fun percent(value: Float?) = value?.let { "${it.roundToInt()}%" }

    fun temperature(value: Float?) = value?.let { "${it.roundToInt()}°C" }

    return buildAnnotatedString {
        fun value(text: String?) {
            if (text != null) append(text) else withStyle(greyed) { append(na) }
        }
        append("FPS $screenFps · $speed $speedPercent%\n")
        append("CPU ")
        value(percent(stats?.appCpu))
        append(" · ")
        value(temperature(stats?.cpuTemp))
        append("\nGPU ")
        // "~": estimated from the GPU's clock speed (the device has no load file apps can read).
        value(percent(stats?.gpuUsage)?.let { if (stats?.gpuUsageEstimated == true) "~$it" else it })
        append(" · ")
        value(temperature(stats?.gpuTemp))
        append("\nRAM $app ")
        value(percent(stats?.appRam))
        append(" · $device ")
        value(percent(stats?.deviceRam))
        append("\n$throttling ")
        value(stats?.throttling?.let { if (it) yes else no })
    }
}

/**
 * Lemuroid-S: how far landscape controls may reach over the game picture (about a quarter of a
 * button), when they don't have to go under their smallest sizes.
 */
private val LANDSCAPE_PAD_OVERLAP = 16.dp

/**
 * Lemuroid-S: how far the DS's and 3DS's landscape picture reaches under each side of the controls
 * (about a third of a dial): their wide pictures get bigger, the controls cover their edges a bit.
 */
private val LANDSCAPE_PICTURE_OVERLAP = 48.dp

/** Lemuroid-S: the game picture's shape until the core tells it (most home consoles). */
private const val DEFAULT_ASPECT_RATIO = 4f / 3f

/** Lemuroid-S: landscape screens shorter than this are phones: their controls follow the picture. */
private val MAX_PHONE_LANDSCAPE_HEIGHT = 480.dp

/** Lemuroid-S: the room beside a 4:3 picture from which landscape controls are limited to the picture. */
private val MIN_LANDSCAPE_SIDE_ROOM = 120.dp

/**
 * Lemuroid-S: the narrowest a landscape side may be made by ControllerConfig.landscapeSideMaxFraction,
 * so its buttons keep usable sizes on small phones (see modules/lemuroid-touchinput/SIZING.md).
 */
private val MIN_LANDSCAPE_SIDE_WIDTH = 170.dp

/** Lemuroid-S: the most of a portrait screen's height the controls may take. */
private const val PORTRAIT_MAX_CONTROLS_HEIGHT = 0.55f
