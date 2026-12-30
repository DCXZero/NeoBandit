@file:Suppress("UNUSED", "INVISIBLE_MEMBER", "INVISIBLE_REFERENCE")

package com.swordfish.lemuroid.app.mobile.feature.gamemenu

import android.annotation.SuppressLint
import android.content.Intent
import android.content.res.Configuration
import android.os.Bundle
import android.view.KeyEvent
import androidx.activity.compose.setContent
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.focusGroup
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.WindowInsetsSides
import androidx.compose.foundation.layout.displayCutout
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.only
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.statusBars
import androidx.compose.foundation.layout.union
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material.icons.filled.Close
import androidx.compose.material3.Divider
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TopAppBar
import androidx.compose.material3.TopAppBarDefaults
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusProperties
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import androidx.lifecycle.viewmodel.compose.viewModel
import androidx.navigation.compose.NavHost
import androidx.navigation.compose.currentBackStackEntryAsState
import androidx.navigation.compose.rememberNavController
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.gamemenu.coreoptions.GameMenuCoreOptionsScreen
import com.swordfish.lemuroid.app.mobile.feature.gamemenu.coreoptions.GameMenuCoreOptionsViewModel
import com.swordfish.lemuroid.app.mobile.feature.gamemenu.states.GameMenuStatesScreen
import com.swordfish.lemuroid.app.mobile.feature.gamemenu.states.GameMenuStatesViewModel
import com.swordfish.lemuroid.app.mobile.feature.main.SCREEN_FADE_MS
import com.swordfish.lemuroid.app.mobile.feature.main.tintedBackground
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.mobile.feature.settings.inputdevices.InputDevicesSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.inputdevices.InputDevicesSettingsViewModel
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.AppTheme
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.rememberIsTV
import com.swordfish.lemuroid.app.shared.GameMenuContract
import com.swordfish.lemuroid.app.shared.cheats.FbneoCheats
import com.swordfish.lemuroid.app.shared.coreoptions.LemuroidCoreOption
import com.swordfish.lemuroid.app.shared.game.GameSystemBars
import com.swordfish.lemuroid.app.shared.input.InputDeviceManager
import com.swordfish.lemuroid.app.shared.notices.NoticeLayer
import com.swordfish.lemuroid.app.utils.android.drawBehindSystemBars
import com.swordfish.lemuroid.app.utils.android.settings.LocalCompactSettingsRowHeight
import com.swordfish.lemuroid.app.utils.android.settings.LocalSettingsChoicePage
import com.swordfish.lemuroid.app.utils.android.settings.SettingsChoice
import com.swordfish.lemuroid.app.utils.android.settings.SettingsChoicePage
import com.swordfish.lemuroid.common.kotlin.serializable
import com.swordfish.lemuroid.lib.android.RetrogradeComponentActivity
import com.swordfish.lemuroid.lib.library.SystemCoreConfig
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.lemuroid.lib.saves.StatesManager
import com.swordfish.lemuroid.lib.saves.StatesPreviewManager
import com.swordfish.touchinput.radial.sensors.TiltConfiguration
import kotlinx.coroutines.delay
import java.security.InvalidParameterException
import javax.inject.Inject

class GameMenuActivity : RetrogradeComponentActivity() {
    @Inject
    lateinit var inputDeviceManager: InputDeviceManager

    @Inject
    lateinit var statesManager: StatesManager

    @Inject
    lateinit var statesPreviewManager: StatesPreviewManager

    data class GameMenuRequest(
        val coreOptions: List<LemuroidCoreOption>,
        val advancedCoreOptions: List<LemuroidCoreOption>,
        val game: Game,
        val coreConfig: SystemCoreConfig,
        val audioEnabled: Boolean,
        val fastForwardSupported: Boolean,
        val fastForwardEnabled: Boolean,
        val numDisks: Int,
        val currentDisk: Int,
        val currentTiltConfiguration: TiltConfiguration,
        val allTiltConfigurations: List<TiltConfiguration>,
    )

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        drawBehindSystemBars()
        GameSystemBars.showAll(this)
        savedInstanceState?.let { state ->
            @Suppress("DEPRECATION")
            state.getParcelable<Intent>(STATE_PENDING_RESULT)?.let { pendingResult = it }
        }

        val extras = intent.extras

        val gameMenuRequest =
            GameMenuRequest(
                coreOptions =
                    intent
                        .serializable<Array<LemuroidCoreOption>>(GameMenuContract.EXTRA_CORE_OPTIONS)
                        ?.toList()
                        ?: throw InvalidParameterException("Missing EXTRA_CORE_OPTIONS"),
                advancedCoreOptions =
                    intent
                        .serializable<Array<LemuroidCoreOption>>(GameMenuContract.EXTRA_ADVANCED_CORE_OPTIONS)
                        ?.toList()
                        ?: throw InvalidParameterException("Missing EXTRA_ADVANCED_CORE_OPTIONS"),
                game =
                    intent.serializable<Game>(GameMenuContract.EXTRA_GAME)
                        ?: throw InvalidParameterException("Missing EXTRA_GAME"),
                coreConfig =
                    intent.serializable<SystemCoreConfig>(GameMenuContract.EXTRA_SYSTEM_CORE_CONFIG)
                        ?: throw InvalidParameterException("Missing EXTRA_SYSTEM_CORE_CONFIG"),
                audioEnabled =
                    extras?.getBoolean(GameMenuContract.EXTRA_AUDIO_ENABLED, false) ?: false,
                fastForwardSupported =
                    extras?.getBoolean(GameMenuContract.EXTRA_FAST_FORWARD_SUPPORTED, false) ?: false,
                fastForwardEnabled =
                    extras?.getBoolean(GameMenuContract.EXTRA_FAST_FORWARD, false) ?: false,
                numDisks =
                    extras?.getInt(GameMenuContract.EXTRA_DISKS, 0) ?: 0,
                currentDisk =
                    extras?.getInt(GameMenuContract.EXTRA_CURRENT_DISK, 0) ?: 0,
                currentTiltConfiguration =
                    intent.serializable<TiltConfiguration>(GameMenuContract.EXTRA_CURRENT_TILT_CONFIG)
                        ?: TiltConfiguration.Disabled,
                allTiltConfigurations =
                    intent
                        .serializable<Array<TiltConfiguration>>(GameMenuContract.EXTRA_TILT_ALL_CONFIGS)
                        ?.toList()
                        ?: emptyList(),
            )

        systemId = gameMenuRequest.game.systemId
        initialVideoFilter =
            savedInstanceState?.getString(STATE_INITIAL_VIDEO_FILTER)
                ?: videoFilterSignature(this, gameMenuRequest.game.systemId)

        setContent {
            GameMenuScreen(gameMenuRequest)
            NoticeLayer()
        }
    }

    @OptIn(ExperimentalMaterial3Api::class)
    @Composable
    private fun GameMenuScreen(gameMenuRequest: GameMenuRequest) {
        AppTheme {
            val navController = rememberNavController()
            val navBackStackEntry = navController.currentBackStackEntryAsState()
            val currentDestination = navBackStackEntry.value?.destination

            val currentRoute =
                currentDestination
                    ?.route
                    ?.let { GameMenuRoute.findByRoute(it) }
                    ?: GameMenuRoute.HOME

            // NeoBandit: the list setting whose choices the CHOICE page shows.
            val pendingChoice = remember { mutableStateOf<SettingsChoice?>(null) }

            SideMenu {
                TopAppBar(
                    colors =
                        TopAppBarDefaults.topAppBarColors(
                            containerColor = androidx.compose.ui.graphics.Color.Transparent,
                        ),
                    title = {
                        val choice = pendingChoice.value
                        if (currentRoute == GameMenuRoute.CHOICE && choice != null) {
                            choice.title()
                        } else {
                            Text(stringResource(currentRoute.titleId))
                        }
                    },
                    windowInsets = WindowInsets(0.dp),
                    // NeoBandit: the close button (top right, as on Material side sheets) closes the menu,
                    // as do tapping the game beside it and Back. Needed where the menu covers the game.
                    actions = {
                        IconButton(onClick = { onResult { } }) {
                            Icon(Icons.Filled.Close, stringResource(R.string.close))
                        }
                    },
                    navigationIcon = {
                        AnimatedVisibility(
                            visible = currentRoute.canGoBack(),
                            enter = fadeIn(tween(SCREEN_FADE_MS)),
                            exit = fadeOut(tween(SCREEN_FADE_MS)),
                        ) {
                            IconButton(
                                // Two quick taps mustn't go back past the first page (an empty menu).
                                onClick = {
                                    if (navController.previousBackStackEntry !=
                                        null
                                    ) {
                                        navController.popBackStack()
                                    }
                                },
                            ) {
                                Icon(
                                    Icons.AutoMirrored.Filled.ArrowBack,
                                    stringResource(R.string.back),
                                )
                            }
                        }
                    },
                )
                Divider(modifier = Modifier.fillMaxWidth())
                // NeoBandit: compact rows, all the same height, so the menu fits more on screen.
                CompositionLocalProvider(
                    LocalCompactSettingsRowHeight provides MENU_ROW_HEIGHT,
                    LocalSettingsChoicePage provides { choice ->
                        pendingChoice.value = choice
                        navController.navigate(GameMenuRoute.CHOICE.route)
                    },
                ) {
                    // NeoBandit: with a remote or a controller, each page's first row takes the focus.
                    val isTV = rememberIsTV()
                    val pageFocus = remember { FocusRequester() }
                    if (isTV) {
                        LaunchedEffect(navBackStackEntry.value) {
                            delay(SCREEN_FADE_MS.toLong() + PAGE_FOCUS_EXTRA_MS)
                            runCatching { pageFocus.requestFocus() }
                        }
                    }
                    NavHost(
                        modifier =
                            Modifier
                                .fillMaxSize()
                                .then(if (isTV) Modifier.focusRequester(pageFocus).focusGroup() else Modifier),
                        navController = navController,
                        startDestination = GameMenuRoute.HOME.route,
                        enterTransition = { fadeIn(tween(SCREEN_FADE_MS)) },
                        exitTransition = { fadeOut(tween(SCREEN_FADE_MS)) },
                        popEnterTransition = { fadeIn(tween(SCREEN_FADE_MS)) },
                        popExitTransition = { fadeOut(tween(SCREEN_FADE_MS)) },
                    ) {
                        composable(GameMenuRoute.CHOICE) {
                            val choice = pendingChoice.value
                            if (choice != null) {
                                SettingsChoicePage(
                                    choice,
                                    onDone = { navController.popBackStack(GameMenuRoute.CHOICE.route, true) },
                                )
                            } else {
                                LaunchedEffect(Unit) { navController.popBackStack(GameMenuRoute.CHOICE.route, true) }
                            }
                        }
                        composable(GameMenuRoute.VIDEO_FILTER) {
                            GameMenuVideoFilterScreen(gameMenuRequest.game.systemId) {
                                onSetting { putExtra(GameMenuContract.RESULT_SHADER_CHANGED, true) }
                            }
                        }
                        composable(GameMenuRoute.CHEATS) {
                            val onCheatsChanged = {
                                onSetting { putExtra(GameMenuContract.RESULT_CHEATS_CHANGED, true) }
                            }
                            if (FbneoCheats.supports(gameMenuRequest.coreConfig.coreID)) {
                                GameMenuFbneoCheatsScreen(onCheatsChanged)
                            } else {
                                GameMenuCheatsScreen(gameMenuRequest.game, onCheatsChanged)
                            }
                        }
                        composable(GameMenuRoute.HOME) {
                            GameMenuHomeScreen(navController, withChanges(gameMenuRequest), ::onResult, ::onSetting)
                        }
                        composable(GameMenuRoute.SAVE) {
                            GameMenuStatesScreen(
                                viewModel(
                                    factory =
                                        GameMenuStatesViewModel.Factory(
                                            application,
                                            gameMenuRequest,
                                            statesManager,
                                            false,
                                            statesPreviewManager,
                                        ),
                                ),
                                onStateClicked = {
                                    onResult { putExtra(GameMenuContract.RESULT_SAVE, it) }
                                },
                            )
                        }
                        composable(GameMenuRoute.LOAD) {
                            GameMenuStatesScreen(
                                viewModel(
                                    factory =
                                        GameMenuStatesViewModel.Factory(
                                            application,
                                            gameMenuRequest,
                                            statesManager,
                                            true,
                                            statesPreviewManager,
                                        ),
                                ),
                                onStateClicked = {
                                    onResult { putExtra(GameMenuContract.RESULT_LOAD, it) }
                                },
                            )
                        }
                        composable(GameMenuRoute.CONTROLLERS) {
                            InputDevicesSettingsScreen(
                                viewModel =
                                    viewModel(
                                        factory =
                                            InputDevicesSettingsViewModel.Factory(
                                                applicationContext,
                                                inputDeviceManager,
                                            ),
                                    ),
                            )
                        }
                        composable(GameMenuRoute.OPTIONS) {
                            GameMenuCoreOptionsScreen(
                                viewModel(
                                    factory = GameMenuCoreOptionsViewModel.Factory(inputDeviceManager),
                                ),
                                gameMenuRequest,
                            )
                        }
                    }
                }
            }
        }
    }

    @Composable
    private fun SideMenu(content: @Composable () -> Unit) {
        BoxWithConstraints(
            modifier = Modifier.fillMaxSize(),
            contentAlignment = Alignment.CenterEnd,
        ) {
            val panelWidth =
                remember(maxWidth) {
                    minOf(maxWidth * 0.8f, 400f.dp)
                }

            // NeoBandit: tapping the game around the menu closes it. The whole game is dimmed, and
            // shows softly through the see-through panel.
            Box(
                modifier =
                    Modifier
                        .fillMaxSize()
                        .background(
                            androidx.compose.ui.graphics.Color.Black
                                .copy(alpha = SCRIM_ALPHA),
                        ).focusProperties { canFocus = false } // D-pad focus stays in the menu
                        .clickable(
                            interactionSource = remember { MutableInteractionSource() },
                            indication = null,
                            onClick = { onResult { } },
                        ),
            )

            // NeoBandit: a plain side bar from the top to the bottom of the screen; its content
            // stays clear of the status bar, navigation bar and display cutout.
            // NeoBandit: 15% see-through, so the dimmed game shows softly behind the menu (text stays solid).
            Surface(
                modifier =
                    Modifier
                        .fillMaxHeight()
                        .width(panelWidth)
                        .tintedBackground(MENU_ALPHA),
                color = androidx.compose.ui.graphics.Color.Transparent,
                // A see-through colour isn't one of the theme's, so the text colour is set explicitly
                // (otherwise it falls back to black, unreadable in dark mode).
                contentColor = MaterialTheme.colorScheme.onSurface,
            ) {
                Column(
                    modifier =
                        Modifier
                            .fillMaxSize()
                            .windowInsetsPadding(
                                WindowInsets.safeDrawing.only(
                                    WindowInsetsSides.Top + WindowInsetsSides.Bottom + WindowInsetsSides.End,
                                ),
                            ),
                ) {
                    content()
                }
            }
        }
    }

    // NeoBandit: the remote's Menu key (and a controller's Home/Mode button, which opens the menu on
    // TV) closes the menu from any of its pages; Back goes back one page.
    // Menu / Mode pressed while the menu is open: its release closes the menu. The release of the
    // press that opened the menu (from the game, or held into the menu) is not one.
    private var menuKeyPressed = false

    @SuppressLint("RestrictedApi") // a false positive: overriding Activity.dispatchKeyEvent
    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (event.keyCode == KeyEvent.KEYCODE_MENU || event.keyCode == KeyEvent.KEYCODE_BUTTON_MODE) {
            if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) menuKeyPressed = true
            if (event.action == KeyEvent.ACTION_UP && menuKeyPressed) {
                menuKeyPressed = false
                onResult { }
            }
            return true
        }
        return super.dispatchKeyEvent(event)
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) GameSystemBars.showAll(this)
    }

    override fun onConfigurationChanged(newConfig: Configuration) {
        super.onConfigurationChanged(newConfig)
        GameSystemBars.showAll(this)
    }

    // NeoBandit: Android's status and navigation bars always show while the menu is open.
    override fun onResume() {
        super.onResume()
        GameSystemBars.showAll(this)
    }

    /** An action on the game (save, load, quit...): it closes the menu, with any settings changed. */
    private fun onResult(block: Intent.() -> Unit) {
        pendingResult.block()
        finish()
    }

    /**
     * NeoBandit: a setting changed in the menu: the menu stays open, and the game applies it when
     * the menu closes (tap on the game, the close button or Back).
     */
    private fun onSetting(block: Intent.() -> Unit) {
        pendingResult.block()
    }

    private var pendingResult = Intent()

    /** [request] with what was changed in the menu so far: its first page is made again on each visit. */
    private fun withChanges(request: GameMenuRequest): GameMenuRequest =
        request.copy(
            audioEnabled =
                pendingResult.getBooleanExtra(GameMenuContract.RESULT_ENABLE_AUDIO, request.audioEnabled),
            fastForwardEnabled =
                pendingResult.getBooleanExtra(GameMenuContract.RESULT_ENABLE_FAST_FORWARD, request.fastForwardEnabled),
            currentTiltConfiguration =
                pendingResult.serializable<TiltConfiguration>(GameMenuContract.RESULT_CHANGE_TILT_CONFIG)
                    ?: request.currentTiltConfiguration,
        )

    // NeoBandit: the HD mode quality slider changes the setting without closing the menu, so the
    // game is told to reload its shader whenever the menu closes with a different quality.
    // The same goes for the Video filter page's "Only for <console>" switch.
    private var initialVideoFilter: String? = null
    private var systemId: String? = null

    private fun videoFilterChanged(): Boolean {
        val id = systemId ?: return false
        return initialVideoFilter != null && videoFilterSignature(this, id) != initialVideoFilter
    }

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        initialVideoFilter?.let { outState.putString(STATE_INITIAL_VIDEO_FILTER, it) }
        outState.putParcelable(STATE_PENDING_RESULT, pendingResult)
    }

    override fun finish() {
        if (videoFilterChanged()) pendingResult.putExtra(GameMenuContract.RESULT_SHADER_CHANGED, true)
        setResult(RESULT_OK, pendingResult)
        super.finish()
        // NeoBandit: the menu fades out over the game (a translucent screen otherwise just vanishes).
        overridePendingTransition(R.anim.screen_hold, R.anim.screen_fade_out)
    }

    @dagger.Module
    abstract class Module

    private companion object {
        const val MENU_ALPHA = 0.85f
        const val SCRIM_ALPHA = 0.70f
        const val PAGE_FOCUS_EXTRA_MS = 50L
        const val STATE_INITIAL_VIDEO_FILTER = "initial_video_filter"
        const val STATE_PENDING_RESULT = "pending_result"
        val MENU_ROW_HEIGHT = 56.dp
    }
}
