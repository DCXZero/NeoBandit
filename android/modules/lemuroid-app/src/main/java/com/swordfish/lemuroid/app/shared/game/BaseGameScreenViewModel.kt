package com.swordfish.lemuroid.app.shared.game

import android.content.Context
import android.content.SharedPreferences
import android.os.SystemClock
import android.view.KeyEvent
import android.view.MotionEvent
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.ui.unit.Density
import androidx.lifecycle.DefaultLifecycleObserver
import androidx.lifecycle.LifecycleOwner
import androidx.lifecycle.ViewModel
import androidx.lifecycle.ViewModelProvider
import androidx.lifecycle.viewModelScope
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.game.GameService
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.shared.cheats.CheatSession
import com.swordfish.lemuroid.app.shared.game.viewmodel.GameViewModelInput
import com.swordfish.lemuroid.app.shared.game.viewmodel.GameViewModelKeypad
import com.swordfish.lemuroid.app.shared.game.viewmodel.GameViewModelRetroGameView
import com.swordfish.lemuroid.app.shared.game.viewmodel.GameViewModelSaves
import com.swordfish.lemuroid.app.shared.game.viewmodel.GameViewModelSideEffects
import com.swordfish.lemuroid.app.shared.game.viewmodel.GameViewModelTilt
import com.swordfish.lemuroid.app.shared.game.viewmodel.GameViewModelTouchControls
import com.swordfish.lemuroid.app.shared.game.viewmodel.GameViewModelTurbo
import com.swordfish.lemuroid.app.shared.input.InputDeviceManager
import com.swordfish.lemuroid.app.shared.rumble.RumbleManager
import com.swordfish.lemuroid.app.shared.settings.ControllerConfigsManager
import com.swordfish.lemuroid.app.shared.settings.HapticFeedbackMode
import com.swordfish.lemuroid.common.longAnimationDuration
import com.swordfish.lemuroid.lib.controller.ControllerConfig
import com.swordfish.lemuroid.lib.core.CoreVariablesManager
import com.swordfish.lemuroid.lib.game.GameLoader
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.SystemCoreConfig
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.nativelib.NativeCheats
import com.swordfish.lemuroid.lib.saves.SavesManager
import com.swordfish.lemuroid.lib.saves.StatesManager
import com.swordfish.lemuroid.lib.saves.StatesPreviewManager
import com.swordfish.libretrodroid.GLRetroView
import com.swordfish.touchinput.radial.TouchControlsListener
import com.swordfish.touchinput.radial.sensors.TiltConfiguration
import com.swordfish.touchinput.radial.sensors.TiltState
import com.swordfish.touchinput.radial.settings.TouchControllerSettingsManager
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.flow.flow
import kotlinx.coroutines.flow.getAndUpdate
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.runBlocking
import timber.log.Timber

class BaseGameScreenViewModel(
    private val appContext: Context,
    private val game: Game,
    private val settingsManager: SettingsManager,
    inputDeviceManager: InputDeviceManager,
    controllerConfigsManager: ControllerConfigsManager,
    private val system: GameSystem,
    private val systemCoreConfig: SystemCoreConfig,
    sharedPreferences: SharedPreferences,
    savesManager: SavesManager,
    statesManager: StatesManager,
    statesPreviewManager: StatesPreviewManager,
    coreVariablesManager: CoreVariablesManager,
    rumbleManager: RumbleManager,
) : ViewModel(),
    DefaultLifecycleObserver {
    class Factory(
        private val appContext: Context,
        private val game: Game,
        private val settingsManager: SettingsManager,
        private val inputDeviceManager: InputDeviceManager,
        private val controllerConfigsManager: ControllerConfigsManager,
        private val system: GameSystem,
        private val systemCoreConfig: SystemCoreConfig,
        private val sharedPreferences: SharedPreferences,
        private val savesManager: SavesManager,
        private val statesManager: StatesManager,
        private val statesPreviewManager: StatesPreviewManager,
        private val coreVariablesManager: CoreVariablesManager,
        private val rumbleManager: RumbleManager,
    ) : ViewModelProvider.Factory {
        override fun <T : ViewModel> create(modelClass: Class<T>): T =
            BaseGameScreenViewModel(
                appContext,
                game,
                settingsManager,
                inputDeviceManager,
                controllerConfigsManager,
                system,
                systemCoreConfig,
                sharedPreferences,
                savesManager,
                statesManager,
                statesPreviewManager,
                coreVariablesManager,
                rumbleManager,
            ) as T
    }

    private val sideEffects = GameViewModelSideEffects(viewModelScope)

    /** What shows over the game now. */
    val message: StateFlow<GameMessage?> get() = shownMessage
    private val shownMessage = MutableStateFlow<GameMessage?>(null)

    /** When the message came on the screen: 0 before that. */
    private var messageShownAt = 0L

    /** One that nobody could read yet stays, above the new one. */
    fun showMessage(message: GameMessage) {
        val before = shownMessage.value?.takeIf { isUnread() }
        val lines =
            before
                ?.text
                .orEmpty()
                .lines()
                .filter { it.isNotEmpty() && it !in message.text.lines() }
        val icon = if (before?.isProblem == true && lines.isNotEmpty()) before.icon else message.icon
        messageShownAt = 0
        shownMessage.value =
            message.copy(text = (lines.takeLast(MAX_UNREAD_LINES) + message.text).joinToString("\n"), icon = icon)
    }

    fun onMessageShown() {
        messageShownAt = SystemClock.elapsedRealtime()
    }

    /** It's gone from the screen. */
    fun takeMessage(): GameMessage? = shownMessage.getAndUpdate { null }

    /** The message that would go with the game before it's read, if there's one. */
    fun takeUnreadMessage(): GameMessage? = if (isUnread()) takeMessage() else null

    private fun isUnread() = messageShownAt == 0L || SystemClock.elapsedRealtime() - messageShownAt < READ_MS

    val retroGameView =
        GameViewModelRetroGameView(
            appContext,
            system,
            systemCoreConfig,
            settingsManager,
            coreVariablesManager,
            controllerConfigsManager,
            sideEffects,
            rumbleManager,
            viewModelScope,
        )
    private val tilt = GameViewModelTilt(appContext, settingsManager)
    private val turbo = GameViewModelTurbo(appContext, game.id, retroGameView, viewModelScope)
    private val inputs =
        GameViewModelInput(
            appContext,
            system,
            systemCoreConfig,
            inputDeviceManager,
            controllerConfigsManager,
            retroGameView,
            tilt,
            turbo,
            sideEffects,
            viewModelScope,
        )
    val keypad = GameViewModelKeypad(retroGameView, systemCoreConfig.coreID)
    private val touchControls =
        GameViewModelTouchControls(
            settingsManager,
            TouchControllerSettingsManager(sharedPreferences),
            retroGameView,
            inputs,
            tilt,
            turbo,
            keypad,
            sideEffects,
            viewModelScope,
        )
    private val saves =
        GameViewModelSaves(
            appContext,
            system,
            game,
            systemCoreConfig,
            retroGameView,
            settingsManager,
            savesManager,
            statesManager,
            statesPreviewManager,
            sideEffects,
        )

    val loadingState = MutableStateFlow(false)

    private inline fun withLoading(block: () -> Unit) {
        loadingState.value = true
        try {
            block()
        } finally {
            loadingState.value = false
        }
    }

    fun getGameState(): Flow<GameViewModelRetroGameView.GameState> = retroGameView.getGameState()

    fun getSideEffects(): Flow<GameViewModelSideEffects.UiEffect> = sideEffects.getUiEffects()

    /** NeoBandit: the game is still starting (core, game or save loading). */
    fun isStarting(): Boolean = !retroGameView.isReady()

    /** NeoBandit: opens the in-game menu (Back, and the Menu key on TV), once the game has started. */
    fun showMenu() {
        if (loadingState.value || isStarting()) return
        sideEffects.showMenu(tilt, inputs)
    }

    fun getTiltStates(): Flow<TiltState> = tilt.getTiltStates()

    fun getTouchControlsSettings(
        density: Density,
        insets: WindowInsets,
    ): Flow<TouchControllerSettingsManager.Settings?> = touchControls.getTouchControlsSettings(density, insets)

    fun getTouchHapticFeedbackMode(): Flow<HapticFeedbackMode> = touchControls.getTouchHapticFeedbackMode()

    fun createRetroView(
        context: Context,
        lifecycle: LifecycleOwner,
    ): GLRetroView {
        val (gameData, result) = retroGameView.createRetroView(context, lifecycle)
        if (gameData.quickSaveData != null) saves.markAutoSaveRestorePending()
        // With a backup loaded, its message says enough.
        if (gameData.autoSaveUnreadable) saves.onAutoSaveUnreadable(notify = !gameData.autoSaveFromBackup)
        if (gameData.autoSaveFromBackup) saves.onAutoSaveFromBackup()
        if (gameData.autoSaveCrashed) saves.onAutoSaveCrashed()
        gameData.unusablePatch?.let {
            sideEffects.showMessage(appContext.getString(R.string.game_toast_patch_unusable, it))
        }
        viewModelScope.launch { saves.watchStart() }
        viewModelScope.launch {
            gameData.quickSaveData?.let {
                // With a backup loaded, its message says it.
                saves.restoreAutoSaveAsync(it, notify = !gameData.autoSaveFromBackup)
            }
        }
        return result
    }

    suspend fun loadGame(
        applicationContext: Context,
        game: Game,
        systemCoreConfig: SystemCoreConfig,
        gameLoader: GameLoader,
        requestLoadSave: Boolean,
    ) {
        Timber.i("Calling load game: $game")
        retroGameView.initialize(applicationContext, game, systemCoreConfig, gameLoader, requestLoadSave)
    }

    fun showEditControls(show: Boolean) {
        touchControls.showEditControls(show)
    }

    fun isEditControlShown(): Flow<Boolean> = touchControls.isEditControlsShown()

    fun updateTouchControllerSettings(touchControllerSettings: TouchControllerSettingsManager.Settings) {
        touchControls.updateTouchControllerSettings(touchControllerSettings)
    }

    fun resetTouchControls() {
        touchControls.resetTouchControls()
    }

    fun onScreenOrientationChanged(orientation: TouchControllerSettingsManager.Orientation) {
        touchControls.updateScreenOrientation(orientation)
        retroGameView.onScreenOrientationChanged(orientation == TouchControllerSettingsManager.Orientation.LANDSCAPE)
    }

    fun isTouchControllerVisible(): Flow<Boolean> = touchControls.isTouchControllerVisible()

    fun getTouchControllerConfig(): Flow<ControllerConfig> = touchControls.getTouchControllerConfig()

    fun changeTiltConfiguration(tiltConfig: TiltConfiguration) {
        tilt.changeTiltConfiguration(tiltConfig)
    }

    /** NeoBandit: the tilt's resting position is measured again. */
    fun centerTilt() = tilt.center()

    fun isMenuPressed(): Flow<Boolean> = touchControls.isMenuPressed()

    /**
     * NeoBandit: sends the game's cheats, and which are on, to the core. [onlyIfAnyEnabled]: after a
     * restart or a state load, only when some cheat is on (otherwise there's nothing to restore).
     */
    fun applyCheats(onlyIfAnyEnabled: Boolean = false) {
        if (onlyIfAnyEnabled && !CheatSession.anyEnabled()) return
        // Only the cheats that are on (some cores apply every cheat they get). An empty list still
        // resets the core, so cheats turned off or deleted from the menu stop.
        val enabled = CheatSession.snapshot().filter { (_, on) -> on }.map { (cheat, _) -> cheat.code }
        viewModelScope.launch(Dispatchers.Default) {
            val cheats = NativeCheats.codesForCore(systemCoreConfig.coreID.name, enabled)
            runCatching { retroGameView.retroGameViewFlow().setCheats(cheats) }
                .onFailure { Timber.e(it, "Could not apply cheats") }
        }
    }

    /** NeoBandit: a picture of the game, for the gallery. */
    fun saveScreenshot() {
        val view = retroGameView.retroGameView ?: return
        viewModelScope.launch {
            val saved =
                runCatching { Screenshots.save(appContext, view, game) }
                    .onFailure { Timber.e(it, "Could not save a screenshot") }
                    .isSuccess
            showMessage(
                if (saved) {
                    GameMessage(appContext.getString(R.string.notice_screenshot_saved), R.drawable.ic_menu_camera)
                } else {
                    GameMessage(appContext.getString(R.string.notice_screenshot_not_saved))
                },
            )
        }
    }

    suspend fun saveSlot(index: Int) {
        if (loadingState.value) return
        withLoading {
            saves.saveSlot(index)
        }
    }

    suspend fun loadSlot(index: Int) {
        if (loadingState.value) return
        withLoading {
            saves.loadSlot(index)
        }
        applyCheats(onlyIfAnyEnabled = true)
    }

    fun saveQuickSave() {
        Timber.d("Saving quick save")
        if (loadingState.value) return
        withLoading {
            saves.saveQuickSave()
        }
    }

    fun loadQuickSave() {
        Timber.d("Loading quick save")
        if (loadingState.value) return
        withLoading {
            saves.loadQuickSave()
        }
        applyCheats(onlyIfAnyEnabled = true)
    }

    // NeoBandit: per system, and refreshed when it's switched in the in-game menu (like the turbo button).
    private val fastForwardButtonVisibleState = MutableStateFlow(false)

    fun isFastForwardButtonVisible(): StateFlow<Boolean> {
        refreshFastForwardButton()
        return fastForwardButtonVisibleState
    }

    fun refreshFastForwardButton() {
        viewModelScope.launch {
            fastForwardButtonVisibleState.value =
                system.fastForwardSupport && settingsManager.showFastForwardButton(system.id.dbname)
        }
    }

    // NeoBandit: per system, and refreshed when it's switched in the in-game menu.
    private val turboButtonVisibleState = MutableStateFlow(false)

    init {
        // Also on TV, where no touch controls ask for it: it restores the game's turbo buttons.
        refreshTurboButton()
    }

    fun isTurboButtonVisible(): StateFlow<Boolean> {
        refreshTurboButton()
        return turboButtonVisibleState
    }

    fun refreshTurboButton() {
        viewModelScope.launch {
            val shown = settingsManager.showTurboButton(system.id.dbname)
            turboButtonVisibleState.value = shown
            // NeoBandit: the game's turbo buttons apply only while the turbo button is shown. Hidden for
            // this system, they're forgotten; hidden for all systems, they're kept for when it's back.
            if (shown) {
                turbo.restoreSaved()
            } else {
                turbo.clear(forget = settingsManager.turboButtonHiddenForSystem(system.id.dbname))
            }
        }
    }

    /** The first player's buttons with turbo on (a bit each), for the halo on the touch controls. */
    val turboButtons: StateFlow<Int> = turbo.firstPlayerTurboButtons

    /** See [GameViewModelInput.turboSign]. */
    val turboSign: Flow<String> = inputs.turboSign

    // NeoBandit: Off, FPS or Detailed (SettingsManager.FRAMERATE_*).
    private val framerateCounterState = MutableStateFlow(SettingsManager.FRAMERATE_OFF)

    fun framerateCounterMode(): StateFlow<Int> {
        refreshFramerateCounter()
        return framerateCounterState
    }

    private val framerateCounterRightState = MutableStateFlow(SettingsManager.DEFAULT_FRAMERATE_RIGHT)

    /** The FPS overlay's corner: top right, or top left. */
    val framerateCounterRight: StateFlow<Boolean> = framerateCounterRightState

    fun refreshFramerateCounter() {
        viewModelScope.launch {
            framerateCounterState.value = settingsManager.framerateMode()
            framerateCounterRightState.value = settingsManager.framerateRight()
        }
    }

    /** Total (frames run by the core, new pictures shown) since the game started. */
    fun getFrameCounters(): LongArray? = retroGameView.retroGameView?.getFrameCounters()

    private val fastForwardSpeedState = MutableStateFlow(1)

    /** The speed of fast-forward while it's on, 1 while it's off. */
    val fastForwardSpeed: StateFlow<Int> = fastForwardSpeedState

    /** Applies the display filter / HD mode settings again, e.g. after changing them in the game menu. */
    fun refreshShader() {
        viewModelScope.launch {
            val shader =
                ShaderChooser.getShaderForSystem(
                    appContext,
                    settingsManager.hdMode(system.id.dbname),
                    settingsManager.hdModeQuality(),
                    settingsManager.screenFilter(system.id.dbname),
                    system,
                )
            retroGameView.retroGameView?.shader = shader
        }
    }

    fun isFastForwardEnabled(): Boolean = (retroGameView.retroGameView?.frameSpeed ?: 1) > 1

    fun toggleFastForward() {
        setFastForward(!isFastForwardEnabled())
    }

    /**
     * Turns fast-forward on or off, using the speed and audio behavior from the Fast Forward settings.
     * Calling it while fast-forward is already on re-applies the current settings.
     */
    fun setFastForward(enabled: Boolean) {
        viewModelScope.launch {
            val speed = if (enabled) settingsManager.fastForwardSpeed() else 1
            // NeoBandit: the Volume setting, lowered further while fast-forwarding if chosen.
            val gameVolume = settingsManager.gameVolume()
            val volume =
                when {
                    !enabled -> {
                        gameVolume
                    }

                    else -> {
                        when (settingsManager.fastForwardAudioMode()) {
                            SettingsManager.FAST_FORWARD_AUDIO_MUTE -> 0.0f
                            SettingsManager.FAST_FORWARD_AUDIO_LOWER -> settingsManager.fastForwardVolume() * gameVolume
                            else -> gameVolume
                        }
                    }
                }
            Timber.d("Setting fast-forward: enabled=$enabled speed=$speed volume=$volume")
            retroGameView.retroGameView?.apply {
                frameSpeed = speed
                audioVolume = volume
            }
            fastForwardSpeedState.value = speed
        }
    }

    suspend fun reset() =
        withLoading {
            try {
                delay(appContext.longAnimationDuration().toLong())
                retroGameView.retroGameViewFlow().reset()
                sideEffects.showMessage(appContext.getString(R.string.notice_restarted), R.drawable.ic_menu_restart)
            } catch (e: Throwable) {
                Timber.e(e, "Error in reset")
            }
        }.also { applyCheats(onlyIfAnyEnabled = true) }

    /**
     * NeoBandit: leaves a game that hasn't finished starting. Nothing is saved: the game never ran,
     * and its save (still loading) mustn't be overwritten.
     */
    fun finishWhileStarting() {
        saves.onClosedNormally()
        sideEffects.requestSuccessfulFinish()
    }

    fun requestFinish() {
        if (loadingState.value) return
        viewModelScope.launch {
            withLoading {
                // NeoBandit: only the game's state is taken here (the game must still be running).
                // Compressing it and writing it to the NeoBandit folder can take seconds for large
                // states (PSP, 3DS...), so it runs in the game process after the screen has closed;
                // the process stays alive until it's done (see GameService).
                // With no game running (it failed to start) there's nothing to save: just close.
                // When it can't be taken (the core is stuck), the game closes all the same.
                val snapshot =
                    runCatching { saves.captureSaveSnapshot(true) }
                        .onFailure { Timber.e(it, "Could not take the game's save") }
                        .getOrNull()
                if (snapshot != null) GameService.schedule { saves.writeSaveSnapshot(snapshot) }
                saves.onClosedNormally()
                sideEffects.requestSuccessfulFinish()
            }
        }
    }

    fun requestBackgroundSave() {
        // NeoBandit: not while the game is still starting (its save may not be loaded yet).
        if (loadingState.value || isStarting()) return
        // The game is paused (onStop): its state is taken now, on this thread, while the core is
        // surely still loaded; only the slow write is left to GameService (the core may be gone by then).
        val snapshot =
            runCatching { runBlocking { saves.captureSaveSnapshot(false) } }
                .onFailure { Timber.e(it, "Background save failed") }
                .getOrNull() ?: return
        GameService.schedule { saves.writeSaveSnapshot(snapshot) }
    }

    /** Where the touch controls' input goes. */
    val touchListener: TouchControlsListener = touchControls

    // Timed auto-save: counts only time spent playing (the timer pauses while the game is paused,
    // e.g. when the menu is open or the app is in the background).
    private var periodicAutoSaveJob: Job? = null
    private var periodicAutoSaveRemainingMs: Long? = null

    override fun onCleared() {
        turbo.close()
        keypad.close()
        tilt.close()
        super.onCleared()
    }

    override fun onResume(owner: LifecycleOwner) {
        super.onResume(owner)
        startPeriodicAutoSave()
    }

    override fun onPause(owner: LifecycleOwner) {
        super.onPause(owner)
        // Button releases made while the game is in the background (or the menu is open) never
        // arrive: let go of every turbo button now, so none keeps firing afterwards.
        turbo.releaseAll()
        periodicAutoSaveJob?.cancel()
        periodicAutoSaveJob = null
    }

    private fun startPeriodicAutoSave() {
        periodicAutoSaveJob?.cancel()
        periodicAutoSaveJob =
            viewModelScope.launch {
                val intervalMinutes = settingsManager.periodicAutoSaveMinutes()
                if (intervalMinutes <= 0) {
                    periodicAutoSaveRemainingMs = null
                    return@launch
                }
                val intervalMs = intervalMinutes * 60_000L

                while (isActive) {
                    val waitMs = (periodicAutoSaveRemainingMs ?: intervalMs).coerceAtMost(intervalMs)
                    val startedAt = SystemClock.elapsedRealtime()
                    try {
                        delay(waitMs)
                    } finally {
                        val elapsed = SystemClock.elapsedRealtime() - startedAt
                        periodicAutoSaveRemainingMs = (waitMs - elapsed).coerceAtLeast(0)
                    }
                    periodicAutoSaveRemainingMs = null
                    performPeriodicAutoSave()
                }
            }
    }

    private suspend fun performPeriodicAutoSave() {
        val isGameReady = retroGameView.getGameState().first() == GameViewModelRetroGameView.GameState.Ready
        if (!isGameReady || loadingState.value) return

        runCatching {
            // In-game save (SRAM) plus a state in the Autosave slot, whether or not
            // "Autosave on exit" is on (the slot is shared; the newest autosave wins).
            val snapshot = saves.captureSaveSnapshot(true, includeAutoSave = true) ?: return@runCatching
            // Written in GameService's queue like the other saves, so an older snapshot can't be
            // written after a newer one.
            GameService.schedule { saves.writeSaveSnapshot(snapshot) }
        }.onFailure {
            Timber.e(it, "Timed auto-save failed")
        }
    }

    override fun onCreate(owner: LifecycleOwner) {
        super.onCreate(owner)

        owner.lifecycle.addObserver(tilt)
        owner.lifecycle.addObserver(inputs)
        owner.lifecycle.addObserver(retroGameView)
        owner.lifecycle.addObserver(touchControls)

        // NeoBandit: the core's audio starts at full volume; apply the Volume setting once it runs.
        viewModelScope.launch {
            retroGameView.waitGLEvent<GLRetroView.GLRetroEvents.FrameRendered>()
            setFastForward(isFastForwardEnabled())
        }
    }

    fun sendKeyEvent(
        keyCode: Int,
        event: KeyEvent,
    ): Boolean = inputs.sendKeyEvent(keyCode, event)

    fun sendMotionEvent(event: MotionEvent): Boolean = inputs.sendMotionEvent(event)
}

private const val READ_MS = 1000L
private const val MAX_UNREAD_LINES = 3
