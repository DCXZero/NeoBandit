package com.swordfish.lemuroid.app.shared.game.viewmodel

import android.content.Context
import android.graphics.PointF
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import androidx.lifecycle.DefaultLifecycleObserver
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleOwner
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.shared.game.AutomaticControllerDetector
import com.swordfish.lemuroid.app.shared.input.AnalogTriggerKeys
import com.swordfish.lemuroid.app.shared.input.InputDeviceManager
import com.swordfish.lemuroid.app.shared.input.InputKey
import com.swordfish.lemuroid.app.shared.input.RetroPadKeys
import com.swordfish.lemuroid.app.shared.input.inputclass.getInputClass
import com.swordfish.lemuroid.app.shared.settings.ControllerConfigsManager
import com.swordfish.lemuroid.app.shared.settings.GameShortcutType
import com.swordfish.lemuroid.common.coroutines.launchOnState
import com.swordfish.lemuroid.common.coroutines.safeCollect
import com.swordfish.lemuroid.common.kotlin.NTuple2
import com.swordfish.lemuroid.common.kotlin.NTuple4
import com.swordfish.lemuroid.common.kotlin.filterNotNullValues
import com.swordfish.lemuroid.common.kotlin.toIndexedMap
import com.swordfish.lemuroid.common.kotlin.zipOnKeys
import com.swordfish.lemuroid.lib.controller.ControllerConfig
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.SystemCoreConfig
import com.swordfish.libretrodroid.Controller
import com.swordfish.libretrodroid.GLRetroView
import com.swordfish.libretrodroid.GLRetroView.Companion.MOTION_SOURCE_ANALOG_LEFT
import com.swordfish.libretrodroid.GLRetroView.Companion.MOTION_SOURCE_ANALOG_RIGHT
import com.swordfish.libretrodroid.GLRetroView.Companion.MOTION_SOURCE_DPAD
import com.swordfish.libretrodroid.Variable
import com.swordfish.touchinput.nativelib.NativeTouch
import com.swordfish.touchinput.radial.sensors.TiltConfiguration
import com.swordfish.touchinput.radial.settings.TouchControllerID
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.flow.filter
import kotlinx.coroutines.flow.filterNotNull
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.flow.mapNotNull
import kotlinx.coroutines.flow.onCompletion
import kotlinx.coroutines.flow.onStart
import kotlinx.coroutines.flow.scan
import kotlinx.coroutines.flow.withIndex
import kotlinx.coroutines.launch
import timber.log.Timber
import kotlin.math.abs
import com.swordfish.touchinput.controller.R as TouchR

class GameViewModelInput(
    private val appContext: Context,
    private val system: GameSystem,
    private val systemCoreConfig: SystemCoreConfig,
    private val inputDeviceManager: InputDeviceManager,
    private val controllerConfigsManager: ControllerConfigsManager,
    private val retroGameView: GameViewModelRetroGameView,
    private val tilt: GameViewModelTilt,
    private val turbo: GameViewModelTurbo,
    private val sideEffects: GameViewModelSideEffects,
    private val scope: CoroutineScope,
) : DefaultLifecycleObserver {
    private val controllerConfigsState = MutableStateFlow<Map<Int, ControllerConfig>>(mapOf())
    private val keyEventsFlow: MutableSharedFlow<KeyEvent?> = MutableSharedFlow()
    private val motionEventsFlow: MutableSharedFlow<MotionEvent> = MutableSharedFlow()

    fun getAllTiltConfigurations(): List<TiltConfiguration> =
        controllerConfigsState.value[0]
            ?.tiltConfigurations
            ?: emptyList()

    fun getControllerConfigState(): Flow<Map<Int, ControllerConfig>> = controllerConfigsState

    private fun sendStickMotions(
        event: MotionEvent,
        port: Int,
    ) {
        if (port < 0) return
        when (event.source) {
            InputDevice.SOURCE_JOYSTICK -> {
                val config = controllerConfigsState.value[port]
                if (config?.mergeDPADAndLeftStickEvents == true) {
                    sendMergedMotionEvents(event, port, sendLeftStick = !config.mergeIntoDPADOnly)
                } else {
                    sendSeparateMotionEvents(event, port)
                }
            }
        }
    }

    private fun sendMergedMotionEvents(
        event: MotionEvent,
        port: Int,
        sendLeftStick: Boolean,
    ) {
        val events =
            listOf(
                retrieveCoordinates(event, MotionEvent.AXIS_HAT_X, MotionEvent.AXIS_HAT_Y),
                retrieveCoordinates(event, MotionEvent.AXIS_X, MotionEvent.AXIS_Y),
            )

        val xVal = events.maxByOrNull { abs(it.x) }?.x ?: 0f
        val yVal = events.maxByOrNull { abs(it.y) }?.y ?: 0f

        retroGameView.retroGameView?.sendMotionEvent(MOTION_SOURCE_DPAD, xVal, yVal, port)
        if (sendLeftStick) {
            retroGameView.retroGameView?.sendMotionEvent(MOTION_SOURCE_ANALOG_LEFT, xVal, yVal, port)
        }

        sendStickMotion(
            event,
            MOTION_SOURCE_ANALOG_RIGHT,
            MotionEvent.AXIS_Z,
            MotionEvent.AXIS_RZ,
            port,
        )
    }

    private fun sendStickMotion(
        event: MotionEvent,
        source: Int,
        xAxis: Int,
        yAxis: Int,
        port: Int,
    ) {
        val coords = retrieveCoordinates(event, xAxis, yAxis)
        retroGameView.retroGameView?.sendMotionEvent(source, coords.x, coords.y, port)
    }

    private fun sendDPADMotion(
        event: MotionEvent,
        source: Int,
        xAxis: Int,
        yAxis: Int,
        port: Int,
    ) {
        retroGameView.retroGameView?.sendMotionEvent(
            source,
            event.getAxisValue(xAxis),
            event.getAxisValue(yAxis),
            port,
        )
    }

    private fun sendSeparateMotionEvents(
        event: MotionEvent,
        port: Int,
    ) {
        sendDPADMotion(
            event,
            MOTION_SOURCE_DPAD,
            MotionEvent.AXIS_HAT_X,
            MotionEvent.AXIS_HAT_Y,
            port,
        )
        sendStickMotion(
            event,
            MOTION_SOURCE_ANALOG_LEFT,
            MotionEvent.AXIS_X,
            MotionEvent.AXIS_Y,
            port,
        )
        sendStickMotion(
            event,
            MOTION_SOURCE_ANALOG_RIGHT,
            MotionEvent.AXIS_Z,
            MotionEvent.AXIS_RZ,
            port,
        )
    }

    private fun retrieveCoordinates(
        event: MotionEvent,
        xAxis: Int,
        yAxis: Int,
    ): PointF = PointF(event.getAxisValue(xAxis), event.getAxisValue(yAxis))

    fun sendKeyEvent(
        keyCode: Int,
        event: KeyEvent,
    ): Boolean {
        if (InputKey(keyCode) in event.device.getInputClass().getInputKeys()) {
            scope.launch {
                keyEventsFlow.emit(event)
            }
            return true
        }
        return false
    }

    fun sendMotionEvent(event: MotionEvent): Boolean {
        if (!event.isFromSource(InputDevice.SOURCE_JOYSTICK) && !event.isFromSource(InputDevice.SOURCE_GAMEPAD)) {
            return false
        }
        // A copy: Android recycles the event once this returns, before the flow reads it.
        val copy = MotionEvent.obtain(event)
        scope.launch {
            motionEventsFlow.emit(copy)
        }
        return true
    }

    fun getEnabledInputDevices(): Flow<List<InputDevice>> = inputDeviceManager.getEnabledInputsObservable()

    private fun updateControllers(controllers: Map<Int, ControllerConfig>) {
        retroGameView.retroGameView
            ?.getControllers()
            ?.toIndexedMap()
            ?.zipOnKeys(controllers, this::findControllerId)
            ?.filterNotNullValues()
            ?.forEach { (port, controllerId) ->
                Timber.i("Controls setting $port to $controllerId")
                retroGameView.retroGameView?.setControllerType(port, controllerId)
            }
        // NeoBandit: PicoDrive (32X) picks its pad with a core option, not a controller type: without
        // it the 6-button touch layout's X, Y, Z and Mode did nothing.
        if (systemCoreConfig.coreID == CoreID.PICODRIVE) {
            val variables =
                listOf(0 to "picodrive_input1", 1 to "picodrive_input2").mapNotNull { (port, key) ->
                    val config = controllers[port] ?: return@mapNotNull null
                    Variable(key, if (config.name == "default_6") "6 button pad" else "3 button pad")
                }
            if (variables.isNotEmpty()) retroGameView.retroGameView?.updateVariables(*variables.toTypedArray())
        }
    }

    private fun findControllerId(
        supported: Array<Controller>,
        controllerConfig: ControllerConfig,
    ): Int? =
        supported
            .firstOrNull { controller ->
                sequenceOf(
                    controller.id == controllerConfig.libretroId,
                    controller.description == controllerConfig.libretroDescriptor,
                ).any { it }
            }?.id

    /**
     * NeoBandit: counts pauses. Buttons released while the game is paused (e.g. the menu shortcut's,
     * released in the menu) never come back here, so the held buttons are forgotten after one.
     */
    private val pauses =
        java.util.concurrent.atomic
            .AtomicInteger()

    /** Buttons sent to the core as pressed (port to key), released when the game pauses. */
    private val heldInCore = java.util.Collections.synchronizedSet(mutableSetOf<Pair<Int, Int>>())

    override fun onPause(owner: LifecycleOwner) {
        super.onPause(owner)
        pauses.incrementAndGet()
        // Their release happens in the menu or another app and never reaches the game: let go now,
        // or the button stays held when the game resumes.
        val held = synchronized(heldInCore) { heldInCore.toList().also { heldInCore.clear() } }
        held.forEach { (port, key) -> retroGameView.retroGameView?.sendKeyEvent(KeyEvent.ACTION_UP, key, port) }
    }

    override fun onCreate(owner: LifecycleOwner) {
        super.onCreate(owner)

        owner.launchOnState(Lifecycle.State.CREATED) {
            initializeControllerConfigsFlow()
        }

        // While the game is on the screen: what's connected or not when it comes back isn't news.
        owner.launchOnState(Lifecycle.State.STARTED) {
            initializeGamePadNoticesFlow()
        }

        owner.launchOnState(Lifecycle.State.CREATED) {
            initializeGamePadKeysFlow()
        }

        owner.launchOnState(Lifecycle.State.CREATED) {
            initializeVirtualGamePadMotionsFlow()
        }

        owner.launchOnState(Lifecycle.State.CREATED) {
            initializeGamePadMotionsFlow()
        }

        owner.launchOnState(Lifecycle.State.RESUMED) {
            initializeControllersConfigFlow()
        }
    }

    private suspend fun initializeControllerConfigsFlow() {
        retroGameView.waitGLEvent<GLRetroView.GLRetroEvents.FrameRendered>()
        controllerConfigsState.safeCollect {
            updateControllers(it)
        }
    }

    private var menuShortcutTold = false

    /** Says which controllers come and go, as on desktop, and how to open the menu with them. */
    private suspend fun initializeGamePadNoticesFlow() {
        var before: List<InputDevice>? = null
        inputDeviceManager
            .getEnabledInputsObservable()
            .map { devices -> devices.filter { !inputDeviceManager.isRemote(it) } }
            .safeCollect { now ->
                val known = before
                before = now
                if (known == null) {
                    // The ones that were there as the game started.
                    if (!menuShortcutTold) now.firstNotNullOfOrNull { menuShortcutOf(it) }?.let { tellGamePad(it) }
                    menuShortcutTold = true
                    return@safeCollect
                }
                known.filter { it.isNotIn(now) }.forEach {
                    tellGamePad(appContext.getString(R.string.notice_disconnected, it.name))
                }
                val ports = inputDeviceManager.portsOf(now)
                now.filter { it.isNotIn(known) }.forEach { device ->
                    tellGamePad(
                        listOfNotNull(
                            appContext.getString(R.string.notice_connected, device.name),
                            ports(device)?.let { appContext.getString(R.string.notice_player, (it + 1).toString()) },
                            menuShortcutOf(device),
                        ).joinToString("\n"),
                    )
                }
            }
    }

    private fun InputDevice.isNotIn(devices: List<InputDevice>) = devices.none { it.descriptor == descriptor }

    private fun tellGamePad(text: String) = sideEffects.showMessage(text, R.drawable.ic_gamepad)

    /** The touch controls have a halo for it, but they're hidden with a controller. */
    private fun tellTurbo(
        port: Int,
        keyCode: Int,
        on: Boolean,
    ) {
        val sent = sentBy(port, keyCode, retroGameView.buttonRemapsFlow.value) ?: return
        val name = signOf(port, sent, controllerConfigsState.value)
        sideEffects.showMessage(
            appContext.getString(if (on) R.string.notice_turbo_on else R.string.notice_turbo_off, name),
            TouchR.drawable.button_turbo,
        )
    }

    /** The console's button that [keyCode] presses, after the game's [remaps]; null: none. */
    private fun sentBy(
        port: Int,
        keyCode: Int,
        remaps: Map<Int, Map<Int, Int?>>,
    ): Int? = remaps[port].orEmpty().let { if (keyCode in it) it[keyCode] else keyCode }

    /** What's on the console's button [sent]. */
    private fun signOf(
        port: Int,
        sent: Int,
        controllers: Map<Int, ControllerConfig>,
    ): String {
        val controller = (controllers[port] ?: controllers[0])?.touchControllerID?.name
        val button = RetroPadKeys.retroId(sent)
        val sign = if (controller != null && button != null) NativeTouch.signOf(controller, button) else ""
        return sign.ifEmpty { InputKey(sent).displayName() }
    }

    /** The buttons with turbo on, as the console calls them, a line for each player; empty: none. */
    val turboSign: Flow<String> =
        combine(turbo.buttons, controllerConfigsState, retroGameView.buttonRemapsFlow) { players, controllers, remaps ->
            val lines =
                players
                    .mapValues { (port, buttons) ->
                        val signs =
                            TURBO_ORDER
                                .filter { RetroPadKeys.retroId(it) in buttons }
                                .mapNotNull { sentBy(port, it, remaps) }
                                .distinct()
                                .sortedBy { TURBO_ORDER.indexOf(it) }
                                .map { signOf(port, it, controllers) }
                        // An arcade machine's letters are in other places.
                        val arcade = controllers[0]?.touchControllerID in ARCADE_CONTROLLERS
                        (if (arcade) signs.sorted() else signs).joinToString("  ")
                    }.filterValues { it.isNotEmpty() }
            // Alone, there's nobody to tell from.
            if (lines.keys.all { it == 0 }) {
                lines[0].orEmpty()
            } else {
                lines.map { (port, signs) -> "P${port + 1}:  $signs" }.joinToString("\n")
            }
        }

    private suspend fun menuShortcutOf(device: InputDevice): String? =
        inputDeviceManager
            .getGameShortcutsObservable()
            .first()
            .entries
            .firstOrNull { it.key.descriptor == device.descriptor }
            ?.value
            ?.firstOrNull { it.type == GameShortcutType.MENU }
            ?.let { appContext.getString(R.string.notice_menu_shortcut, it.name) }

    private suspend fun initializeGamePadKeysFlow() {
        val pressedKeys = mutableMapOf<InputDevice, MutableSet<Int>>()

        val filteredKeyEvents =
            keyEventsFlow
                .filterNotNull()
                .filter { it.repeatCount == 0 }
                .map { Triple(it.device, it.action, it.keyCode) }
                // Numbered, so an event combine sends again (when a setting below changes) is ignored.
                .withIndex()

        val combinedObservable =
            combine(
                inputDeviceManager.getGameShortcutsObservable(),
                inputDeviceManager.getGamePadsPortMapperObservable(),
                inputDeviceManager.getInputBindingsObservable(),
                filteredKeyEvents,
                ::NTuple4,
            )

        var lastEventIndex = -1
        var seenPauses = pauses.get()
        combinedObservable
            .onStart { pressedKeys.clear() }
            .onCompletion { pressedKeys.clear() }
            .safeCollect { (shortcuts, ports, bindings, indexedEvent) ->
                if (indexedEvent.index == lastEventIndex) return@safeCollect
                lastEventIndex = indexedEvent.index
                if (pauses.get() != seenPauses) {
                    seenPauses = pauses.get()
                    pressedKeys.clear()
                }
                val (device, action, keyCode) = indexedEvent.value
                val port = ports(device)
                val bindKeyCode = bindings(device)[InputKey(keyCode)]?.keyCode ?: keyCode

                if (port == null) return@safeCollect

                // NeoBandit: only a newly pressed button can trigger a shortcut (shortcuts can be
                // a single button), so releasing one button of a combo never re-triggers it.
                val devicePressedKeys = pressedKeys.getOrPut(device) { mutableSetOf() }
                var newlyPressed = false
                if (action == KeyEvent.ACTION_DOWN) {
                    newlyPressed = devicePressedKeys.add(keyCode)
                } else if (action == KeyEvent.ACTION_UP) {
                    devicePressedKeys.remove(keyCode)
                }

                // Turbo works for every player: it's held like a modifier, not triggered once.
                val turboShortcut = shortcuts[device]?.firstOrNull { it.type == GameShortcutType.TURBO }
                val isTurboKey =
                    turboShortcut != null && turboShortcut.keys.isNotEmpty() && keyCode in turboShortcut.keys
                if (isTurboKey) {
                    turbo.setTurboHeld(port, devicePressedKeys.containsAll(turboShortcut!!.keys))
                    // A single turbo key is the app's own; keys of a combo still reach the game.
                    if (turboShortcut.keys.size == 1) return@safeCollect
                }

                if (port == 0) {
                    if (bindKeyCode == KeyEvent.KEYCODE_BUTTON_MODE && action == KeyEvent.ACTION_DOWN) {
                        sideEffects.showMenu(tilt, this)
                        return@safeCollect
                    }

                    shortcuts[device]?.forEach { shortcut ->
                        if (shortcut.type == GameShortcutType.TURBO) return@forEach
                        if (newlyPressed && shortcut.keys.isNotEmpty() &&
                            devicePressedKeys.containsAll(shortcut.keys)
                        ) {
                            when (shortcut.type) {
                                GameShortcutType.MENU -> sideEffects.showMenu(tilt, this)
                                GameShortcutType.QUICK_LOAD -> sideEffects.loadQuickSave()
                                GameShortcutType.QUICK_SAVE -> sideEffects.saveQuickSave()
                                GameShortcutType.TOGGLE_FAST_FORWARD -> sideEffects.toggleFastForward()
                                GameShortcutType.TURBO -> Unit
                            }
                            return@safeCollect
                        }
                    }
                }

                // Keys of a turbo combo (e.g. L2+R2) go straight to the game: pressing the combo must not
                // also turn turbo on for its own buttons.
                val isButtonEvent = action == KeyEvent.ACTION_DOWN || action == KeyEvent.ACTION_UP
                val hadTurbo = turbo.isOn(port, bindKeyCode)
                if (isButtonEvent && !isTurboKey && turbo.onButton(port, bindKeyCode, action == KeyEvent.ACTION_DOWN)) {
                    if (turbo.isOn(port, bindKeyCode) != hadTurbo) tellTurbo(port, bindKeyCode, !hadTurbo)
                    return@safeCollect
                }
                if (action == KeyEvent.ACTION_DOWN) heldInCore.add(port to bindKeyCode)
                if (action == KeyEvent.ACTION_UP) heldInCore.remove(port to bindKeyCode)
                retroGameView.retroGameView?.sendKeyEvent(action, bindKeyCode, port)
            }
    }

    /**
     * NeoBandit: analog triggers become L2/R2 key events and join the buttons' path, so they follow
     * the controller's mapping (they used to reach the game as L2/R2 directly, whatever the mapping).
     */
    private suspend fun initializeVirtualGamePadMotionsFlow() {
        val triggers = AnalogTriggerKeys()
        var seenPauses = pauses.get()
        motionEventsFlow.safeCollect { event ->
            if (pauses.get() != seenPauses) {
                seenPauses = pauses.get()
                triggers.reset()
            }
            triggers.keyEvents(event).forEach { keyEventsFlow.emit(it) }
        }
    }

    private suspend fun initializeGamePadMotionsFlow() {
        val events =
            combine(
                inputDeviceManager.getGamePadsPortMapperObservable(),
                motionEventsFlow,
                ::NTuple2,
            )

        events
            .safeCollect { (ports, event) ->
                ports(event.device)?.let {
                    sendStickMotions(event, it)
                }
            }
    }

    private suspend fun initializeControllersConfigFlow() {
        try {
            retroGameView.waitRetroGameViewInitialized()
            // NeoBandit: the "Automatic" controller type picks 4/3 or 6 buttons for the game; arcade
            // cores tell the game's buttons once it's loaded.
            var sixButtons: Boolean? = null
            val arcade = systemCoreConfig.coreID == CoreID.FBNEO || systemCoreConfig.coreID == CoreID.MAME2003PLUS
            if (controllerConfigsManager.usesAutomatic(system.id, systemCoreConfig)) {
                sixButtons = retroGameView.segaSixButtons
                if (arcade) {
                    retroGameView.waitGLEvent<GLRetroView.GLRetroEvents.FrameRendered>()
                    val buttons = retroGameView.retroGameView?.getJoypadButtons() ?: IntArray(0)
                    sixButtons = AutomaticControllerDetector.arcadeSixButtons(buttons)
                }
            }
            val controllers =
                controllerConfigsManager.getControllerConfigs(
                    system.id,
                    systemCoreConfig,
                    sixButtons,
                    retroGameView.wonderSwanVertical,
                )
            controllerConfigsState.value = controllers
        } catch (e: Exception) {
            Timber.e(e)
        }
    }
}

private val ARCADE_CONTROLLERS = setOf(TouchControllerID.ARCADE_4, TouchControllerID.ARCADE_6)

/** What can have turbo, in the order it's told. */
private val TURBO_ORDER =
    listOf(
        KeyEvent.KEYCODE_BUTTON_A,
        KeyEvent.KEYCODE_BUTTON_B,
        KeyEvent.KEYCODE_BUTTON_X,
        KeyEvent.KEYCODE_BUTTON_Y,
        KeyEvent.KEYCODE_BUTTON_L1,
        KeyEvent.KEYCODE_BUTTON_R1,
        KeyEvent.KEYCODE_BUTTON_L2,
        KeyEvent.KEYCODE_BUTTON_R2,
    )
