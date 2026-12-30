package com.swordfish.lemuroid.app.shared.game

import android.app.Activity
import android.content.Intent
import android.content.SharedPreferences
import android.os.Bundle
import android.view.KeyEvent
import android.view.MotionEvent
import androidx.activity.OnBackPressedCallback
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.compose.runtime.Composable
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.lifecycleScope
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.game.GameActivity
import com.swordfish.lemuroid.app.mobile.feature.game.GameService
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.AppTheme
import com.swordfish.lemuroid.app.shared.GameMenuContract
import com.swordfish.lemuroid.app.shared.ImmersiveActivity
import com.swordfish.lemuroid.app.shared.cheats.CheatSession
import com.swordfish.lemuroid.app.shared.cheats.FbneoCheatSession
import com.swordfish.lemuroid.app.shared.cheats.FbneoCheats
import com.swordfish.lemuroid.app.shared.coreoptions.CoreOption
import com.swordfish.lemuroid.app.shared.coreoptions.LemuroidCoreOption
import com.swordfish.lemuroid.app.shared.game.viewmodel.GameViewModelSideEffects
import com.swordfish.lemuroid.app.shared.input.InputDeviceManager
import com.swordfish.lemuroid.app.shared.rumble.RumbleManager
import com.swordfish.lemuroid.app.shared.settings.ControllerConfigsManager
import com.swordfish.lemuroid.app.tv.game.TVGameActivity
import com.swordfish.lemuroid.app.tv.shared.TVHelper
import com.swordfish.lemuroid.common.animationDuration
import com.swordfish.lemuroid.common.coroutines.launchOnState
import com.swordfish.lemuroid.common.displayToast
import com.swordfish.lemuroid.common.dump
import com.swordfish.lemuroid.common.kotlin.serializable
import com.swordfish.lemuroid.lib.core.CoreVariablesManager
import com.swordfish.lemuroid.lib.game.GameLoader
import com.swordfish.lemuroid.lib.library.ExposedSetting
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.SystemCoreConfig
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.saves.SavesManager
import com.swordfish.lemuroid.lib.saves.StatesManager
import com.swordfish.lemuroid.lib.saves.StatesPreviewManager
import com.swordfish.touchinput.radial.sensors.TiltConfiguration
import dagger.Lazy
import kotlinx.coroutines.DelicateCoroutinesApi
import kotlinx.coroutines.GlobalScope
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import timber.log.Timber
import javax.inject.Inject
import kotlin.math.abs

@OptIn(DelicateCoroutinesApi::class)
abstract class BaseGameActivity : ImmersiveActivity() {
    protected lateinit var game: Game
    private lateinit var system: GameSystem
    protected lateinit var systemCoreConfig: SystemCoreConfig

    @Inject
    lateinit var settingsManager: SettingsManager

    @Inject
    lateinit var statesManager: StatesManager

    @Inject
    lateinit var savesManager: SavesManager

    @Inject
    lateinit var statesPreviewManager: StatesPreviewManager

    @Inject
    lateinit var coreVariablesManager: CoreVariablesManager

    @Inject
    lateinit var inputDeviceManager: InputDeviceManager

    @Inject
    lateinit var gameLoader: GameLoader

    @Inject
    lateinit var controllerConfigsManager: ControllerConfigsManager

    @Inject
    lateinit var rumbleManager: RumbleManager

    @Inject
    lateinit var sharedPreferences: Lazy<SharedPreferences>

    protected lateinit var baseGameScreenViewModel: BaseGameScreenViewModel

    private val startGameTime = System.currentTimeMillis()
    private var finishTriggered = false

    /**
     * NeoBandit: on screens faster than 60 Hz (90, 120 Hz...), asks Android for 60 Hz while
     * playing, since games run at 60 fps or less: the screen refreshes less often, which saves
     * battery. In 30 fps mode it asks for 30 Hz where the screen supports it (otherwise 60 Hz).
     * The emulator follows whatever rate the display actually uses.
     */
    private fun applyDisplayRefreshRate(halfFrameRate: Boolean) {
        // On TVs a display mode change switches the HDMI signal (a black screen for a moment).
        if (TVHelper.isTV(applicationContext)) return
        runCatching {
            @Suppress("DEPRECATION")
            val display = windowManager.defaultDisplay
            val current = display.mode
            // Nothing to save on a 60 Hz screen unless 30 fps mode might find a 30 Hz mode. The
            // fastest mode is checked, not the current one: that may be the 30 Hz asked for before.
            val fastest = display.supportedModes.maxOfOrNull { it.refreshRate } ?: current.refreshRate
            if (!halfFrameRate && fastest < HIGH_REFRESH_RATE) {
                window.attributes = window.attributes.apply { preferredDisplayModeId = 0 }
                return
            }
            val sameSize =
                display.supportedModes.filter {
                    it.physicalWidth == current.physicalWidth && it.physicalHeight == current.physicalHeight
                }

            fun modeNear(rate: Float) = sameSize.firstOrNull { abs(it.refreshRate - rate) < REFRESH_RATE_TOLERANCE }
            val mode = (if (halfFrameRate) modeNear(30f) else null) ?: modeNear(60f)
            window.attributes = window.attributes.apply { preferredDisplayModeId = mode?.modeId ?: 0 }
        }.onFailure { Timber.w(it, "Could not set the display refresh rate") }
    }

    /** NeoBandit: applies the in-game screen orientation setting (phones only; TV stays landscape). */
    protected open fun applyOrientationSetting() {}

    // NeoBandit: status bar hidden in landscape, shown above the game in portrait.
    override fun applySystemBars() = GameSystemBars.apply(this)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setUpExceptionsHandler()
        GameService.startService(applicationContext, intent)
        game = intent.getSerializableExtra(EXTRA_GAME) as Game
        systemCoreConfig = intent.getSerializableExtra(EXTRA_SYSTEM_CORE_CONFIG) as SystemCoreConfig
        system = GameSystem.findById(game.systemId)
        // NeoBandit: a game started from the games list begins with every cheat off; a screen that's
        // only recreated (e.g. rotated) keeps them.
        if (savedInstanceState == null) CheatSession.start(game.id)

        val viewModel by viewModels<BaseGameScreenViewModel> {
            BaseGameScreenViewModel.Factory(
                applicationContext,
                game,
                settingsManager,
                inputDeviceManager,
                controllerConfigsManager,
                system,
                systemCoreConfig,
                sharedPreferences.get(),
                savesManager,
                statesManager,
                statesPreviewManager,
                coreVariablesManager,
                rumbleManager,
            )
        }

        baseGameScreenViewModel = viewModel

        lifecycle.addObserver(baseGameScreenViewModel)
        lifecycleScope.launch { applyDisplayRefreshRate(settingsManager.halfFrameRate()) }

        setContent {
            AppTheme(darkTheme = true) {
                BaseGameScreen(viewModel = baseGameScreenViewModel) {
                    GameScreen(viewModel)
                }
            }
        }

        lifecycleScope.launch {
            baseGameScreenViewModel.loadGame(
                applicationContext,
                game,
                systemCoreConfig,
                gameLoader,
                intent.getBooleanExtra(EXTRA_LOAD_SAVE, false),
            )
        }

        onBackPressedDispatcher.addCallback(
            this,
            object : OnBackPressedCallback(true) {
                override fun handleOnBackPressed() {
                    onBackInGame()
                }
            },
        )

        initialiseFlows()
    }

    @Composable
    abstract fun GameScreen(viewModel: BaseGameScreenViewModel)

    /**
     * NeoBandit: Back while playing opens the in-game menu (which has Quit) instead of closing the
     * game straight away; while the game is still loading, it leaves.
     */
    private fun onBackInGame() {
        if (baseGameScreenViewModel.isStarting()) {
            baseGameScreenViewModel.finishWhileStarting()
        } else {
            baseGameScreenViewModel.showMenu()
        }
    }

    private fun initialiseFlows() {
        launchOnState(Lifecycle.State.CREATED) {
            initializeViewModelsEffectsFlow()
        }
    }

    private fun setUpExceptionsHandler() {
        Thread.setDefaultUncaughtExceptionHandler { _, exception ->
            runCatching { performUnexpectedErrorFinish(exception) }
            // When the main thread crashed nothing runs on it any more, not even the clean exit
            // above: end the game process (only the game's) so the game lock goes with it.
            kotlin.concurrent.thread(isDaemon = true) {
                Thread.sleep(CRASH_EXIT_DELAY_MS)
                android.os.Process.killProcess(android.os.Process.myPid())
            }
        }
    }

    private fun transformExposedSetting(
        exposedSetting: ExposedSetting,
        coreOptions: List<CoreOption>,
    ): LemuroidCoreOption? =
        coreOptions
            .firstOrNull { exposedSetting.matches(it.variable.key) }
            ?.let { LemuroidCoreOption(exposedSetting, it) }

    private fun displayOptionsDialog(
        currentTiltConfiguration: TiltConfiguration,
        tiltConfigurations: List<TiltConfiguration>,
    ) {
        // Not while the game is still starting (a controller's menu button could open it then).
        if (baseGameScreenViewModel.loadingState.value || baseGameScreenViewModel.isStarting()) {
            return
        }

        val coreOptions = getCoreOptions()

        // NeoBandit: FBNeo's cheats are core options; the menu's Cheats page shows them.
        if (FbneoCheats.supports(systemCoreConfig.coreID)) {
            FbneoCheatSession.load(baseGameScreenViewModel.retroGameView.retroGameView?.getVariables() ?: emptyArray())
        }

        val options =
            systemCoreConfig.exposedSettings
                .mapNotNull { transformExposedSetting(it, coreOptions) }

        val advancedOptions =
            systemCoreConfig.exposedAdvancedSettings
                .mapNotNull { transformExposedSetting(it, coreOptions) }

        val intent =
            Intent(this, getDialogClass()).apply {
                this.putExtra(GameMenuContract.EXTRA_CORE_OPTIONS, options.toTypedArray())
                this.putExtra(GameMenuContract.EXTRA_ADVANCED_CORE_OPTIONS, advancedOptions.toTypedArray())
                this.putExtra(
                    GameMenuContract.EXTRA_CURRENT_DISK,
                    baseGameScreenViewModel.retroGameView.retroGameView?.getCurrentDisk() ?: 0,
                )
                this.putExtra(
                    GameMenuContract.EXTRA_DISKS,
                    baseGameScreenViewModel.retroGameView.retroGameView?.getAvailableDisks() ?: 0,
                )
                this.putExtra(GameMenuContract.EXTRA_GAME, game)
                this.putExtra(GameMenuContract.EXTRA_SYSTEM_CORE_CONFIG, systemCoreConfig)
                this.putExtra(
                    GameMenuContract.EXTRA_AUDIO_ENABLED,
                    baseGameScreenViewModel.retroGameView.retroGameView?.audioEnabled,
                )
                this.putExtra(GameMenuContract.EXTRA_FAST_FORWARD_SUPPORTED, system.fastForwardSupport)
                this.putExtra(
                    GameMenuContract.EXTRA_FAST_FORWARD,
                    baseGameScreenViewModel.isFastForwardEnabled(),
                )
                this.putExtra(GameMenuContract.EXTRA_CURRENT_TILT_CONFIG, currentTiltConfiguration)
                // TODO PADS... Make sure to avoid passing this if a physical pad is connected.
                this.putExtra(GameMenuContract.EXTRA_TILT_ALL_CONFIGS, tiltConfigurations.toTypedArray())
            }
        gameMenuLauncher.launch(intent)
        overridePendingTransition(R.anim.screen_fade_in, R.anim.screen_hold)
    }

    protected abstract fun getDialogClass(): Class<out Activity>

    private fun getCoreOptions(): List<CoreOption> {
        // NeoBandit: show the value chosen, not the one the app gave the core (the screens layout's "auto").
        val chosen = baseGameScreenViewModel.retroGameView.chosenSettingValues()
        return baseGameScreenViewModel.retroGameView.retroGameView
            ?.getVariables()
            ?.map { variable -> chosen[variable.key]?.let { variable.copy(value = it) } ?: variable }
            ?.mapNotNull {
                val coreOptionResult =
                    runCatching {
                        CoreOption.fromLibretroDroidVariable(it)
                    }
                coreOptionResult.getOrNull()
            } ?: listOf()
    }

    private suspend fun initializeViewModelsEffectsFlow() {
        baseGameScreenViewModel
            .getSideEffects()
            .collect {
                when (it) {
                    is GameViewModelSideEffects.UiEffect.ShowMenu -> {
                        displayOptionsDialog(
                            it.currentTiltConfiguration,
                            it.tiltConfigurations,
                        )
                    }

                    is GameViewModelSideEffects.UiEffect.ShowMessage -> {
                        showMessage(it.message)
                    }

                    is GameViewModelSideEffects.UiEffect.SuccessfulFinish -> {
                        performSuccessfulActivityFinish()
                    }

                    is GameViewModelSideEffects.UiEffect.FailureFinish -> {
                        performErrorFinish(it.message)
                    }

                    is GameViewModelSideEffects.UiEffect.SaveQuickSave -> {
                        performSaveQuickSave()
                    }

                    is GameViewModelSideEffects.UiEffect.LoadQuickSave -> {
                        performLoadQuickSave()
                    }

                    is GameViewModelSideEffects.UiEffect.ToggleFastForward -> {
                        performToggleFastForward()
                    }
                }
            }
    }

    private fun performSaveQuickSave() {
        baseGameScreenViewModel.saveQuickSave()
    }

    private fun performLoadQuickSave() {
        baseGameScreenViewModel.loadQuickSave()
    }

    private fun performToggleFastForward() {
        baseGameScreenViewModel.toggleFastForward()
    }

    override fun onGenericMotionEvent(event: MotionEvent): Boolean {
        val handled = baseGameScreenViewModel.sendMotionEvent(event)
        if (handled) {
            return true
        }
        return super.onGenericMotionEvent(event)
    }

    override fun onKeyDown(
        keyCode: Int,
        event: KeyEvent,
    ): Boolean {
        val handled = baseGameScreenViewModel.sendKeyEvent(keyCode, event)
        if (handled) {
            return true
        }
        return super.onKeyDown(keyCode, event)
    }

    override fun onKeyUp(
        keyCode: Int,
        event: KeyEvent,
    ): Boolean {
        val handled = baseGameScreenViewModel.sendKeyEvent(keyCode, event)
        if (handled) {
            return true
        }
        return super.onKeyUp(keyCode, event)
    }

    /** NeoBandit: over the game, or as the system's where the game isn't on the screen. */
    protected fun showMessage(message: GameMessage) {
        if (finishTriggered || isFinishing || !lifecycle.currentState.isAtLeast(Lifecycle.State.STARTED)) {
            displayToast(message.text)
        } else {
            baseGameScreenViewModel.showMessage(message)
        }
    }

    private fun performSuccessfulActivityFinish() {
        // It would go with the game before it's read, e.g. that the storage is full.
        baseGameScreenViewModel.takeUnreadMessage()?.let { displayToast(it.text) }
        val resultIntent =
            Intent().apply {
                putExtra(PLAY_GAME_RESULT_SESSION_DURATION, System.currentTimeMillis() - startGameTime)
                putExtra(PLAY_GAME_RESULT_GAME, intent.getSerializableExtra(EXTRA_GAME))
                putExtra(PLAY_GAME_RESULT_LEANBACK, intent.getBooleanExtra(EXTRA_LEANBACK, false))
            }

        setResult(RESULT_OK, resultIntent)
        finishAndExitProcess()
    }

    private fun performUnexpectedErrorFinish(exception: Throwable) {
        Timber.e(exception, "Handling java exception in BaseGameActivity")
        val resultIntent =
            Intent().apply {
                putExtra(PLAY_GAME_RESULT_ERROR, exception.message)
            }

        setResult(RESULT_UNEXPECTED_ERROR, resultIntent)
        finishAndExitProcess()
    }

    private fun performErrorFinish(message: String) {
        val resultIntent =
            Intent().apply {
                putExtra(PLAY_GAME_RESULT_ERROR, message)
            }

        setResult(RESULT_ERROR, resultIntent)
        finishAndExitProcess()
    }

    private fun finishAndExitProcess() {
        onFinishTriggered()
        GlobalScope.launch {
            delay(animationDuration().toLong())
            GameService.requestTermination()
        }
        finish()
        overridePendingTransition(R.anim.screen_hold, R.anim.screen_fade_out)
    }

    open fun onFinishTriggered() {
        finishTriggered = true
    }

    override fun onStop() {
        if (!finishTriggered && !isFinishing && !isChangingConfigurations) {
            baseGameScreenViewModel.requestBackgroundSave()
        }
        super.onStop()
    }

    override fun onDestroy() {
        if (!isChangingConfigurations) {
            GameService.requestTermination()
        }
        super.onDestroy()
    }

    // NeoBandit: game menu result through the activity result API (was onActivityResult).
    private val gameMenuLauncher =
        registerForActivityResult(ActivityResultContracts.StartActivityForResult()) { result ->
            onGameMenuResult(result.data)
        }

    private fun onGameMenuResult(data: Intent?) {
        run {
            Timber.i("Game menu dialog response: ${data?.extras.dump()}")
            if (data?.getBooleanExtra(GameMenuContract.RESULT_RESET, false) == true) {
                lifecycleScope.launch {
                    baseGameScreenViewModel.reset()
                }
            }
            if (data?.hasExtra(GameMenuContract.RESULT_SAVE) == true) {
                lifecycleScope.launch {
                    baseGameScreenViewModel.saveSlot(data.getIntExtra(GameMenuContract.RESULT_SAVE, 0))
                }
            }
            if (data?.hasExtra(GameMenuContract.RESULT_LOAD) == true) {
                lifecycleScope.launch {
                    baseGameScreenViewModel.loadSlot(data.getIntExtra(GameMenuContract.RESULT_LOAD, 0))
                }
            }
            if (data?.getBooleanExtra(GameMenuContract.RESULT_SCREENSHOT, false) == true) {
                baseGameScreenViewModel.saveScreenshot()
            }
            if (data?.getBooleanExtra(GameMenuContract.RESULT_QUIT, false) == true) {
                baseGameScreenViewModel.requestFinish()
            }
            if (data?.getBooleanExtra(GameMenuContract.RESULT_ORIENTATION_CHANGED, false) == true) {
                applyOrientationSetting()
            }
            if (data?.getBooleanExtra(GameMenuContract.RESULT_TURBO_BUTTON_CHANGED, false) == true) {
                baseGameScreenViewModel.refreshTurboButton()
            }
            if (data?.getBooleanExtra(GameMenuContract.RESULT_FAST_FORWARD_BUTTON_CHANGED, false) == true) {
                baseGameScreenViewModel.refreshFastForwardButton()
            }
            if (data?.getBooleanExtra(GameMenuContract.RESULT_CHEATS_CHANGED, false) == true) {
                if (FbneoCheats.supports(systemCoreConfig.coreID)) {
                    val changes = FbneoCheatSession.takeChanges()
                    if (changes.isNotEmpty()) {
                        baseGameScreenViewModel.retroGameView.retroGameView?.updateVariables(*changes.toTypedArray())
                    }
                } else {
                    baseGameScreenViewModel.applyCheats()
                }
            }
            if (data?.getBooleanExtra(GameMenuContract.RESULT_SHOW_FRAMERATE_CHANGED, false) == true) {
                baseGameScreenViewModel.refreshFramerateCounter()
            }
            if (data?.getBooleanExtra(GameMenuContract.RESULT_HALF_FRAME_RATE_CHANGED, false) == true) {
                lifecycleScope.launch {
                    val halfFrameRate = settingsManager.halfFrameRate()
                    baseGameScreenViewModel.retroGameView.retroGameView?.halfFrameRate = halfFrameRate
                    applyDisplayRefreshRate(halfFrameRate)
                }
            }
            // NeoBandit: always, as core settings can change the video filter too (resolution).
            baseGameScreenViewModel.refreshShader()
            if (data?.hasExtra(GameMenuContract.RESULT_CHANGE_DISK) == true) {
                val index = data.getIntExtra(GameMenuContract.RESULT_CHANGE_DISK, 0)
                baseGameScreenViewModel.retroGameView.retroGameView?.changeDisk(index)
                showMessage(
                    GameMessage(
                        getString(R.string.game_menu_change_disk_disk, (index + 1).toString()),
                        R.drawable.ic_menu_disk,
                    ),
                )
            }
            if (data?.hasExtra(GameMenuContract.RESULT_ENABLE_AUDIO) == true) {
                val on = data.getBooleanExtra(GameMenuContract.RESULT_ENABLE_AUDIO, true)
                val gameView = baseGameScreenViewModel.retroGameView.retroGameView
                if (gameView != null && gameView.audioEnabled != on) {
                    gameView.audioEnabled = on
                    showMessage(
                        if (on) {
                            GameMessage(getString(R.string.notice_sound_on), R.drawable.ic_sound_on)
                        } else {
                            GameMessage(getString(R.string.notice_sound_off), R.drawable.ic_sound_off)
                        },
                    )
                }
            }
            // Always re-apply fast-forward: the speed or audio settings may have changed in the menu.
            val fastForwardEnabled =
                data?.getBooleanExtra(
                    GameMenuContract.RESULT_ENABLE_FAST_FORWARD,
                    baseGameScreenViewModel.isFastForwardEnabled(),
                ) ?: baseGameScreenViewModel.isFastForwardEnabled()
            baseGameScreenViewModel.setFastForward(fastForwardEnabled)
            if (data?.getBooleanExtra(GameMenuContract.RESULT_EDIT_TOUCH_CONTROLS, false) == true) {
                baseGameScreenViewModel.showEditControls(true)
            }
            if (data?.hasExtra(GameMenuContract.RESULT_CHANGE_TILT_CONFIG) == true) {
                val tiltConfig = data.serializable<TiltConfiguration>(GameMenuContract.RESULT_CHANGE_TILT_CONFIG)
                baseGameScreenViewModel.changeTiltConfiguration(tiltConfig!!)
            }
            if (data?.getBooleanExtra(GameMenuContract.RESULT_CENTER_TILT, false) == true) {
                baseGameScreenViewModel.centerTilt()
            }
        }
    }

    companion object {
        private const val CRASH_EXIT_DELAY_MS = 1500L
        private const val REFRESH_RATE_TOLERANCE = 1.5f
        private const val HIGH_REFRESH_RATE = 61f

        private const val EXTRA_GAME = "GAME"
        private const val EXTRA_LOAD_SAVE = "LOAD_SAVE"
        private const val EXTRA_LEANBACK = "LEANBACK"
        private const val EXTRA_SYSTEM_CORE_CONFIG = "EXTRA_SYSTEM_CORE_CONFIG"

        const val PLAY_GAME_RESULT_SESSION_DURATION = "PLAY_GAME_RESULT_SESSION_DURATION"
        const val PLAY_GAME_RESULT_GAME = "PLAY_GAME_RESULT_GAME"
        const val PLAY_GAME_RESULT_LEANBACK = "PLAY_GAME_RESULT_LEANBACK"
        const val PLAY_GAME_RESULT_ERROR = "PLAY_GAME_RESULT_ERROR"

        const val RESULT_ERROR = Activity.RESULT_FIRST_USER + 2
        const val RESULT_UNEXPECTED_ERROR = Activity.RESULT_FIRST_USER + 3

        fun launchGame(
            activity: Activity,
            systemCoreConfig: SystemCoreConfig,
            game: Game,
            loadSave: Boolean,
            useLeanback: Boolean,
        ) {
            val gameActivity =
                if (useLeanback) {
                    TVGameActivity::class.java
                } else {
                    GameActivity::class.java
                }
            val intent =
                Intent(activity, gameActivity).apply {
                    putExtra(EXTRA_GAME, game)
                    putExtra(EXTRA_LOAD_SAVE, loadSave)
                    putExtra(EXTRA_LEANBACK, useLeanback)
                    putExtra(EXTRA_SYSTEM_CORE_CONFIG, systemCoreConfig)
                }
            // Called from a background coroutine: start the game screen on the main thread.
            // The screen may have been recreated (e.g. rotated) meanwhile: use the one alive now.
            activity.runOnUiThread {
                val host = GameLaunchHosts.alive(activity) ?: return@runOnUiThread
                (host as? GameLaunchHost)?.launchGameActivity(intent) ?: return@runOnUiThread
                host.overridePendingTransition(R.anim.screen_fade_in, R.anim.screen_hold)
            }
        }
    }
}
