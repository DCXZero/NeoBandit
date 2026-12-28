package com.swordfish.lemuroid.app.shared.game.viewmodel

import android.content.Context
import android.content.pm.PackageManager
import android.content.res.Configuration
import android.os.SystemClock
import androidx.core.content.ContextCompat
import androidx.lifecycle.DefaultLifecycleObserver
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleOwner
import com.swordfish.lemuroid.BuildConfig
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.shared.cheats.FbneoCheats
import com.swordfish.lemuroid.app.shared.coreoptions.CoreOptionsCache
import com.swordfish.lemuroid.app.shared.coreoptions.DSUsername
import com.swordfish.lemuroid.app.shared.game.AutomaticControllerDetector
import com.swordfish.lemuroid.app.shared.game.GraphicsApi
import com.swordfish.lemuroid.app.shared.game.ShaderChooser
import com.swordfish.lemuroid.app.shared.input.ButtonRemaps
import com.swordfish.lemuroid.app.shared.rumble.RumbleManager
import com.swordfish.lemuroid.app.shared.settings.ControllerConfigsManager
import com.swordfish.lemuroid.app.shared.settings.HDModeQuality
import com.swordfish.lemuroid.common.coroutines.MutableStateProperty
import com.swordfish.lemuroid.common.coroutines.launchOnState
import com.swordfish.lemuroid.common.view.disableTouchEvents
import com.swordfish.lemuroid.lib.core.CoreVariable
import com.swordfish.lemuroid.lib.core.CoreVariablesManager
import com.swordfish.lemuroid.lib.game.GameLoader
import com.swordfish.lemuroid.lib.game.GameLoaderError
import com.swordfish.lemuroid.lib.game.GameLoaderException
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.ExposedSetting
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.SystemCoreConfig
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.storage.RomFiles
import com.swordfish.libretrodroid.GLRetroView
import com.swordfish.libretrodroid.GLRetroViewData
import com.swordfish.libretrodroid.ImmersiveMode
import com.swordfish.libretrodroid.LibretroDroid
import com.swordfish.libretrodroid.Variable
import com.swordfish.libretrodroid.ViewportAlignment
import com.swordfish.libretrodroid.VirtualFile
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.FlowPreview
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.catch
import kotlinx.coroutines.flow.debounce
import kotlinx.coroutines.flow.filterIsInstance
import kotlinx.coroutines.flow.filterNotNull
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.flow.flatMapLatest
import kotlinx.coroutines.flow.flowOf
import kotlinx.coroutines.flow.flowOn
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeoutOrNull
import timber.log.Timber
import java.io.File
import kotlin.time.Duration.Companion.seconds

@OptIn(FlowPreview::class, ExperimentalCoroutinesApi::class)
class GameViewModelRetroGameView(
    private val appContext: Context,
    private val system: GameSystem,
    private val systemCoreConfig: SystemCoreConfig,
    private val settingsManager: SettingsManager,
    private val coreVariablesManager: CoreVariablesManager,
    private val controllerConfigsManager: ControllerConfigsManager,
    private val sideEffects: GameViewModelSideEffects,
    private val rumbleManager: RumbleManager,
    private val scope: CoroutineScope,
) : DefaultLifecycleObserver {
    /** NeoBandit: the running game's file name, for per-game core option names. */
    private var loadedGameFileName: String? = null

    /**
     * NeoBandit: with the "Automatic" controller type, what the game wants (see
     * AutomaticControllerDetector): Sega systems, the 6-button controller; WonderSwan, portrait.
     */
    var segaSixButtons: Boolean? = null
        private set
    var wonderSwanVertical: Boolean? = null
        private set

    /** NeoBandit: whether controller 1 is still on the Automatic type (checked on each resume). */
    private var automaticControllerActive = true

    /** NeoBandit: the screen's orientation, as last told by the game screen. */
    private var landscape: Boolean? = null

    /** NeoBandit: the DS's or 3DS's screens layout setting as chosen ("auto": follows the orientation). */
    private var screensLayoutChoice = ExposedSetting.SCREENS_LAYOUT_AUTO

    // TVs are always wide (some report no orientation): "Automatic" puts the screens side by side.
    private val isTV by lazy {
        com.swordfish.lemuroid.app.tv.shared.TVHelper
            .isTV(appContext)
    }

    private fun isLandscape(): Boolean =
        isTV ||
            landscape
                ?: (appContext.resources.configuration.orientation == Configuration.ORIENTATION_LANDSCAPE)

    /** NeoBandit: the game is drawn with Vulkan (see [GraphicsApi]). */
    private var usesVulkan = false

    /** NeoBandit: with an error that Vulkan may have caused. */
    private var failed = false

    /** NeoBandit: Azahar draws with what its option says, which is OpenGL in the app's defaults. */
    private fun withGraphicsApi(variables: List<CoreVariable>): List<CoreVariable> {
        if (!usesVulkan || systemCoreConfig.coreID != CoreID.CITRA) return variables
        return variables.filter { it.key != CITRA_GRAPHICS } + CoreVariable(CITRA_GRAPHICS, "Vulkan")
    }

    private fun screensLayoutKey(): String? =
        when (systemCoreConfig.coreID) {
            CoreID.MELONDS -> DS_LAYOUT1
            CoreID.CITRA -> CITRA_LAYOUT
            else -> null
        }

    /**
     * NeoBandit: settings whose chosen value isn't what the core was given (the screens layout's
     * "auto"), so the game menu shows the choice.
     */
    fun chosenSettingValues(): Map<String, String> =
        screensLayoutKey()?.let { mapOf(it to screensLayoutChoice) }.orEmpty()

    /**
     * NeoBandit: the DS's and 3DS's screens layout. On "Automatic" the screens are top-bottom in
     * portrait and left-right in landscape. melonDS DS shows its first layout; its "next layout"
     * button switches to the second one.
     */
    private fun withScreenLayout(
        variables: List<CoreVariable>,
        landscape: Boolean,
    ): List<CoreVariable> {
        // NeoBandit: WonderSwan with the "Automatic" controller type turns the picture for vertical games.
        // Only while the controller type is still Automatic: a type chosen by hand (in game, too)
        // leaves the core's own Rotate display setting in charge.
        val vertical = wonderSwanVertical?.takeIf { automaticControllerActive }
        if (vertical != null) {
            return variables.filter { it.key != "wswan_rotate_display" } +
                CoreVariable("wswan_rotate_display", if (vertical) "portrait" else "landscape")
        }
        val key = screensLayoutKey() ?: return variables
        variables.firstOrNull { it.key == key }?.let { screensLayoutChoice = it.value }
        val auto = screensLayoutChoice == ExposedSetting.SCREENS_LAYOUT_AUTO
        if (systemCoreConfig.coreID == CoreID.CITRA) {
            if (!auto) return variables
            return variables.filter { it.key != CITRA_LAYOUT } +
                CoreVariable(CITRA_LAYOUT, if (landscape) "side_by_side" else "default")
        }
        val first =
            when {
                !auto -> screensLayoutChoice
                landscape -> "left-right"
                else -> "top-bottom"
            }
        val second = DS_SECOND_LAYOUT[first] ?: "top-bottom"
        return variables.filter { it.key != DS_LAYOUT1 && it.key != DS_LAYOUT2 } +
            listOf(CoreVariable(DS_LAYOUT1, first), CoreVariable(DS_LAYOUT2, second))
    }

    /** NeoBandit: reads the game's files (still open, before it starts) for the "Automatic" controller type. */
    private suspend fun detectAutomaticController(gameData: GameLoader.GameData) {
        val controllers = systemCoreConfig.controllerConfigs[0] ?: return
        if (!controllerConfigsManager.usesAutomatic(system.id, systemCoreConfig)) return
        withContext(Dispatchers.IO) {
            if (controllers.any { it.name == "default_6" && it.libretroDescriptor == "MD Joypad 6 Button" }) {
                segaSixButtons = AutomaticControllerDetector.segaSixButtons(gameData.gameFiles, gameData.game.title)
            }
            if (controllers.any { it.name == "portrait" }) {
                wonderSwanVertical = AutomaticControllerDetector.wonderSwanVertical(gameData.gameFiles) ?: false
            }
        }
    }

    /** NeoBandit: called when the screen turns; switches the DS's screens layout. */
    fun onScreenOrientationChanged(isLandscape: Boolean) {
        if (isTV || landscape == isLandscape) return
        landscape = isLandscape
        if (screensLayoutKey() == null || screensLayoutChoice != ExposedSetting.SCREENS_LAYOUT_AUTO) return
        updateCoreVariables(withScreenLayout(emptyList(), isLandscape))
    }

    sealed interface GameState {
        data object Uninitialized : GameState

        data class Loading(
            val message: String,
        ) : GameState

        data class Loaded(
            val gameData: GameLoader.GameData,
            val retroViewData: GLRetroViewData,
        ) : GameState

        data object Ready : GameState
    }

    private val gameState: MutableStateFlow<GameState> = MutableStateFlow(GameState.Uninitialized)

    private var buttonRemaps: Map<Int, Map<Int, Int?>> = emptyMap()

    /** NeoBandit: the game's button remaps, for the touch controls' labels. */
    val buttonRemapsFlow = MutableStateFlow<Map<Int, Map<Int, Int?>>>(emptyMap())

    private val retroGameViewFlow = MutableStateFlow<GLRetroView?>(null)
    var retroGameView: GLRetroView? by MutableStateProperty(retroGameViewFlow)

    /** NeoBandit: the game picture's shape (width / height), 0 until it's known. */
    val displayAspectRatioFlow: Flow<Float> =
        retroGameViewFlow.flatMapLatest { it?.displayAspectRatio ?: flowOf(0f) }

    fun getGameState(): Flow<GameState> = gameState.debounce(200)

    /** NeoBandit: the game has started (not still loading the core, the game or its save). */
    fun isReady(): Boolean = gameState.value == GameState.Ready

    suspend fun initialize(
        applicationContext: Context,
        game: Game,
        systemCoreConfig: SystemCoreConfig,
        gameLoader: GameLoader,
        requestLoadSave: Boolean,
    ) {
        val currentState = gameState.value
        if (currentState != GameState.Uninitialized) return

        val autoSaveEnabled = settingsManager.autoSave()
        val filter = settingsManager.screenFilter(system.id.dbname)
        val hdMode = settingsManager.hdMode(system.id.dbname)
        val hdModeQuality = settingsManager.hdModeQuality()
        val alignment = settingsManager.viewportAlignment()
        val lowLatencyAudio = settingsManager.lowLatencyAudio()
        val enableRumble = settingsManager.enableRumble()
        val enableImmersiveMode = settingsManager.enableImmersiveMode()
        val halfFrameRate = settingsManager.halfFrameRate()

        val hasMicrophonePermission =
            ContextCompat.checkSelfPermission(
                applicationContext,
                android.Manifest.permission.RECORD_AUDIO,
            ) == PackageManager.PERMISSION_GRANTED

        val enableMicrophone = systemCoreConfig.supportsMicrophone && hasMicrophonePermission

        // NeoBandit: the game's button remaps (RetroArch .rmp files), if it has any.
        buttonRemaps =
            withContext(Dispatchers.IO) { ButtonRemaps.load(applicationContext, game, systemCoreConfig.coreID) }
        buttonRemapsFlow.value = buttonRemaps

        // NeoBandit: FBNeo reads the game's cheat file only as the game loads. Usually it's already
        // there (library scan, Download resources); if not, it's fetched alongside the loading, which
        // waits for it at most FBNEO_CHEATS_WAIT_MILLIS. One that comes later is there next time.
        val cheatsDeadline = SystemClock.elapsedRealtime() + FBNEO_CHEATS_WAIT_MILLIS
        val cheatsDownload =
            if (FbneoCheats.supports(systemCoreConfig.coreID)) {
                scope.launch(Dispatchers.IO) {
                    runCatching { FbneoCheats.downloadIfMissing(applicationContext, game) }
                        .onFailure { Timber.w(it, "FBNeo cheats not saved") }
                }
            } else {
                null
            }

        val loadingStatesFlow =
            gameLoader.load(
                applicationContext,
                game,
                requestLoadSave && autoSaveEnabled,
                systemCoreConfig,
            )

        loadingStatesFlow
            .flowOn(Dispatchers.IO)
            .catch {
                val message =
                    if (it is GameLoaderException) {
                        getErrorMessage(it.error)
                    } else {
                        ""
                    }
                sideEffects.requestFailureFinish(message)
            }.debounce(200)
            .collect { loadingState ->
                gameState.value =
                    if (loadingState is GameLoader.LoadingState.Ready) {
                        cheatsDownload?.let { download ->
                            val wait = cheatsDeadline - SystemClock.elapsedRealtime()
                            if (wait > 0) withTimeoutOrNull(wait) { download.join() }
                        }
                        Timber.i("Setting state to loaded")
                        // NeoBandit: saves the core wrote in app storage during the game are backed
                        // up to the NeoBandit folder when the game process closes, after the pending saves.
                        com.swordfish.lemuroid.app.mobile.feature.game.GameService.setExitTask {
                            if (usesVulkan && !failed) GraphicsApi.worked(appContext, systemCoreConfig.coreID)
                            gameLoader.coreSavesBackup.update(systemCoreConfig.coreID, restore = false)
                        }
                        detectAutomaticController(loadingState.gameData)
                        usesVulkan =
                            withContext(Dispatchers.IO) {
                                GraphicsApi.usesVulkan(
                                    appContext,
                                    settingsManager.graphicsApi(),
                                    systemCoreConfig.coreID,
                                )
                            }
                        val retroViewData =
                            buildRetroViewData(
                                applicationContext,
                                systemCoreConfig,
                                loadingState.gameData,
                                hdMode,
                                hdModeQuality,
                                filter,
                                alignment,
                                lowLatencyAudio,
                                enableRumble,
                                enableMicrophone,
                                enableImmersiveMode,
                                halfFrameRate,
                            )
                        GameState.Loaded(
                            gameData = loadingState.gameData,
                            retroViewData = retroViewData,
                        )
                    } else {
                        GameState.Loading(getLoadingMessage(loadingState))
                    }
            }
    }

    fun createRetroView(
        context: Context,
        lifecycle: LifecycleOwner,
    ): Pair<GameLoader.GameData, GLRetroView> {
        val currentState = gameState.value
        if (currentState !is GameState.Loaded) throw IllegalStateException("Game is not loaded.")

        // NeoBandit: the DS username, told to the core when it asks (before the game starts).
        LibretroDroid.setUsername(if (systemCoreConfig.coreID == CoreID.MELONDS) DSUsername.get(appContext) else "")

        val result =
            GLRetroView(context, currentState.retroViewData)
                .apply {
                    isFocusable = false
                    isFocusableInTouchMode = false
                }

        if (!system.hasTouchScreen) {
            result.disableTouchEvents()
        }
        result.buttonRemaps = buttonRemaps

        lifecycle.lifecycle.addObserver(result)
        // NeoBandit: the core is unloaded (its files written) before the game process ends, even if
        // the screen hasn't been destroyed yet. Unloading twice is harmless.
        com.swordfish.lemuroid.app.mobile.feature.game.GameService
            .setReleaseCore { LibretroDroid.destroy() }

        loadedGameFileName = currentState.gameData.game.fileName
        // NeoBandit: always, so Settings > Core settings learns the core's settings (not only in debug).
        runCatching { saveRetroVariables(result) }

        retroGameViewFlow.value = result
        gameState.value = GameState.Ready

        return currentState.gameData to result
    }

    suspend fun retroGameViewFlow() =
        retroGameViewFlow
            .filterNotNull()
            .first()

    suspend fun waitRetroGameViewInitialized() {
        retroGameViewFlow()
    }

    suspend inline fun <reified T> waitGLEvent() {
        val retroView = retroGameViewFlow()
        retroView
            .getGLRetroEvents()
            .filterIsInstance<T>()
            .first()
    }

    private fun buildRetroViewData(
        appContext: Context,
        systemCoreConfig: SystemCoreConfig,
        gameData: GameLoader.GameData,
        hdMode: Boolean,
        hdModeQuality: HDModeQuality,
        screenFilter: String,
        alignment: String,
        lowLatencyAudio: Boolean,
        requestRumble: Boolean,
        requestMicrophone: Boolean,
        enableImmersiveMode: Boolean,
        halfFrameRate: Boolean,
    ): GLRetroViewData =
        GLRetroViewData(appContext).apply {
            coreFilePath = gameData.coreLibrary

            when (val gameFiles = gameData.gameFiles) {
                is RomFiles.Virtual -> {
                    gameVirtualFiles = gameFiles.files.map { VirtualFile(it.filePath, it.fd) }
                    gameArchiveEntry = gameFiles.archiveEntry
                }
            }
            gameSupportsVirtualFileSystem = systemCoreConfig.supportsLibretroVFS
            // A patched copy isn't in the folder.
            val isPatched = (gameData.gameFiles as? RomFiles.Virtual)?.patched == true
            gameContentUri = gameData.game.fileUri.takeIf { it.startsWith("content://") && !isPatched }
            gameLinkDirectory = File(appContext.cacheDir, "game-links").absolutePath

            systemDirectory = gameData.systemDirectory.absolutePath
            savesDirectory = gameData.savesDirectory
            variables =
                withGraphicsApi(withScreenLayout(gameData.coreVariables.toList(), isLandscape()))
                    .map { Variable(it.key, it.value) }
                    .toTypedArray()
            saveRAMState = gameData.saveRAMData
            shader =
                ShaderChooser.getShaderForSystem(
                    appContext,
                    hdMode,
                    hdModeQuality,
                    screenFilter,
                    GameSystem.findById(gameData.game.systemId),
                )
            viewportAlignment =
                when (alignment) {
                    "top" -> ViewportAlignment.TOP
                    "bottom" -> ViewportAlignment.BOTTOM
                    else -> ViewportAlignment.CENTER
                }
            preferLowLatencyAudio = lowLatencyAudio
            rumbleEventsEnabled = requestRumble
            skipDuplicateFrames = systemCoreConfig.skipDuplicateFrames
            enableMicrophone = requestMicrophone
            immersiveMode = buildImmersiveModeConfiguration(enableImmersiveMode)
            this.halfFrameRate = halfFrameRate
            vulkan = usesVulkan
        }

    private fun buildImmersiveModeConfiguration(enableImmersiveMode: Boolean): ImmersiveMode? =
        if (enableImmersiveMode) {
            ImmersiveMode(blendFactor = 0.05f)
        } else {
            null
        }

    private fun getLoadingMessage(loadingState: GameLoader.LoadingState): String =
        when (loadingState) {
            is GameLoader.LoadingState.LoadingCore -> {
                appContext.getString(com.swordfish.lemuroid.ext.R.string.game_loading_download_core)
            }

            is GameLoader.LoadingState.LoadingGame -> {
                appContext.getString(R.string.game_loading_preparing_game)
            }

            else -> {
                ""
            }
        }

    private fun saveRetroVariables(retroGameView: GLRetroView) {
        scope.launch {
            // Some cores do not immediately call SET_VARIABLES so we might need to wait a little bit
            delay(1.seconds)
            val variables = retroGameView.getVariables()
            if (BuildConfig.DEBUG) {
                variables.forEach { Timber.i("Libretro variable: $it") }
            }
            CoreOptionsCache.save(appContext, systemCoreConfig, variables)
        }
    }

    override fun onCreate(owner: LifecycleOwner) {
        super.onCreate(owner)

        owner.launchOnState(Lifecycle.State.STARTED) {
            initializeRetroGameViewErrorsFlow()
        }

        owner.launchOnState(Lifecycle.State.RESUMED) {
            initializeCoreVariablesFlow()
        }

        owner.launchOnState(Lifecycle.State.RESUMED) {
            waitGLEvent<GLRetroView.GLRetroEvents.FrameRendered>()
            // The core may not have drawn anything yet.
            delay(5.seconds)
            if (usesVulkan && !failed) {
                withContext(Dispatchers.IO) { GraphicsApi.worked(appContext, systemCoreConfig.coreID) }
            }
        }

        owner.launchOnState(Lifecycle.State.RESUMED) {
            initializeRumbleFlow()
        }
    }

    private suspend fun initializeCoreVariablesFlow() {
        try {
            waitRetroGameViewInitialized()
            val options = coreVariablesManager.getOptionsForCore(systemCoreConfig, loadedGameFileName)
            automaticControllerActive = controllerConfigsManager.usesAutomatic(system.id, systemCoreConfig)
            updateCoreVariables(withGraphicsApi(withScreenLayout(options, landscape ?: isLandscape())))
        } catch (e: Exception) {
            Timber.e(e)
        }
    }

    private suspend fun initializeRumbleFlow() {
        val retroGameView = retroGameViewFlow()
        val rumbleEvents = retroGameView.getRumbleEvents()
        rumbleManager.collectAndProcessRumbleEvents(systemCoreConfig, rumbleEvents)
    }

    private suspend fun initializeRetroGameViewErrorsFlow() {
        retroGameViewFlow()
            .getGLRetroErrors()
            .catch { Timber.e(it, "Exception in GLRetroErrors. Ironic.") }
            .collect { handleRetroViewError(it) }
    }

    private fun updateCoreVariables(options: List<CoreVariable>) {
        val updatedVariables =
            options
                .map { Variable(it.key, it.value) }
                .toTypedArray()

        updatedVariables.forEach {
            Timber.i("Updating core variable: ${it.key} ${it.value}")
        }

        retroGameView?.updateVariables(*updatedVariables)
    }

    private fun handleRetroViewError(errorCode: Int) {
        Timber.e("Error in GLRetroView $errorCode")
        // The others are about the game's files, whatever it's drawn with.
        if (usesVulkan && errorCode == GLRetroView.ERROR_GENERIC) {
            failed = true
            GraphicsApi.failed(appContext, systemCoreConfig.coreID)
        }
        val gameLoaderError =
            when (errorCode) {
                GLRetroView.ERROR_GL_NOT_COMPATIBLE -> GameLoaderError.GLIncompatible
                GLRetroView.ERROR_LOAD_GAME -> GameLoaderError.LoadGame
                GLRetroView.ERROR_LOAD_LIBRARY -> GameLoaderError.LoadCore
                GLRetroView.ERROR_SERIALIZATION -> GameLoaderError.Saves
                else -> GameLoaderError.Generic
            }

        sideEffects.requestFailureFinish(getErrorMessage(gameLoaderError))
    }

    private fun getErrorMessage(gameError: GameLoaderError): String {
        val message =
            when (gameError) {
                is GameLoaderError.GLIncompatible -> {
                    appContext.getString(R.string.game_loader_error_gl_incompatible)
                }

                is GameLoaderError.Generic -> {
                    appContext.getString(R.string.game_loader_error_generic)
                }

                is GameLoaderError.LoadCore -> {
                    appContext.getString(com.swordfish.lemuroid.ext.R.string.game_loader_error_load_core)
                }

                is GameLoaderError.LoadGame -> {
                    appContext.getString(R.string.game_loader_error_load_game)
                }

                is GameLoaderError.Saves -> {
                    appContext.getString(R.string.game_loader_error_save)
                }

                is GameLoaderError.UnsupportedArchitecture -> {
                    appContext.getString(R.string.game_loader_error_unsupported_architecture)
                }

                is GameLoaderError.MissingBiosFiles -> {
                    appContext.getString(R.string.game_loader_error_missing_bios, gameError.missingFiles)
                }
            }

        return message
    }
}

/** NeoBandit: Azahar's screens layout core option. */
private const val CITRA_LAYOUT = "citra_layout_option"

/** NeoBandit: Azahar's graphics API core option. */
private const val CITRA_GRAPHICS = "citra_graphics_api"

/** NeoBandit: melonDS DS's first and second screens layouts. */
private const val DS_LAYOUT1 = "melonds_screen_layout1"
private const val DS_LAYOUT2 = "melonds_screen_layout2"

/** NeoBandit: the DS's second layout (its "next layout" button) for each first one. */
private val DS_SECOND_LAYOUT =
    mapOf(
        "top-bottom" to "left-right",
        "left-right" to "top-bottom",
        "largescreen-top" to "largescreen-bottom",
        "top" to "bottom",
    )

/** NeoBandit: the longest an FBNeo game's loading waits for its cheat file to download. */
private const val FBNEO_CHEATS_WAIT_MILLIS = 2000L
