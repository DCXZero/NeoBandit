package com.swordfish.lemuroid.app.mobile.feature.main

import android.app.Activity
import android.content.Intent
import android.os.Bundle
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.drawscope.scale
import androidx.compose.ui.graphics.luminance
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.AnnotatedString
import androidx.compose.ui.text.fromHtml
import androidx.lifecycle.lifecycleScope
import androidx.lifecycle.viewmodel.compose.viewModel
import androidx.navigation.NavHostController
import androidx.navigation.compose.NavHost
import androidx.navigation.compose.currentBackStackEntryAsState
import androidx.navigation.compose.rememberNavController
import com.fredporciuncula.flow.preferences.FlowSharedPreferences
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.favorites.FavoritesScreen
import com.swordfish.lemuroid.app.mobile.feature.favorites.FavoritesViewModel
import com.swordfish.lemuroid.app.mobile.feature.games.GamesScreen
import com.swordfish.lemuroid.app.mobile.feature.games.GamesViewModel
import com.swordfish.lemuroid.app.mobile.feature.home.HomeScreen
import com.swordfish.lemuroid.app.mobile.feature.home.HomeViewModel
import com.swordfish.lemuroid.app.mobile.feature.search.SearchScreen
import com.swordfish.lemuroid.app.mobile.feature.search.SearchViewModel
import com.swordfish.lemuroid.app.mobile.feature.settings.about.AboutScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.advanced.AdvancedSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.advanced.AdvancedSettingsViewModel
import com.swordfish.lemuroid.app.mobile.feature.settings.artwork.ArtworkSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.bios.BiosScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.bios.BiosSettingsViewModel
import com.swordfish.lemuroid.app.mobile.feature.settings.cores.CoreSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.fastforward.FastForwardSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.fastforward.TouchButtonsSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.general.ControlsSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.general.CoreDownloads
import com.swordfish.lemuroid.app.mobile.feature.settings.general.GamesSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.general.GeneralSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.general.LibrarySettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.general.LocalCoreDownloads
import com.swordfish.lemuroid.app.mobile.feature.settings.general.SettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.general.SettingsViewModel
import com.swordfish.lemuroid.app.mobile.feature.settings.general.VideoAndSoundSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.inputdevices.InputDevicesSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.inputdevices.InputDevicesSettingsViewModel
import com.swordfish.lemuroid.app.mobile.feature.settings.savesync.SaveSyncSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.savesync.SaveSyncSettingsViewModel
import com.swordfish.lemuroid.app.mobile.feature.settings.videofilter.VideoFilterSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.shortcuts.ShortcutsGenerator
import com.swordfish.lemuroid.app.mobile.feature.systems.MetaSystemsScreen
import com.swordfish.lemuroid.app.mobile.feature.systems.MetaSystemsViewModel
import com.swordfish.lemuroid.app.mobile.shared.NotificationsManager
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.AppNightMode
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.AppTheme
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LocalBackgroundTint
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.THEME_SYSTEM
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.ThemedSystemBars
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.rememberStringPreference
import com.swordfish.lemuroid.app.shared.GameInteractor
import com.swordfish.lemuroid.app.shared.game.BaseGameActivity
import com.swordfish.lemuroid.app.shared.game.GameLaunchHost
import com.swordfish.lemuroid.app.shared.game.GameLauncher
import com.swordfish.lemuroid.app.shared.input.InputDeviceManager
import com.swordfish.lemuroid.app.shared.main.BusyActivity
import com.swordfish.lemuroid.app.shared.main.GameLaunchTaskHandler
import com.swordfish.lemuroid.app.shared.settings.OrientationSettings
import com.swordfish.lemuroid.app.shared.settings.SettingsInteractor
import com.swordfish.lemuroid.app.tv.main.MainTVActivity
import com.swordfish.lemuroid.app.tv.shared.TVHelper
import com.swordfish.lemuroid.app.utils.android.drawBehindSystemBars
import com.swordfish.lemuroid.common.coroutines.safeLaunch
import com.swordfish.lemuroid.ext.feature.review.ReviewManager
import com.swordfish.lemuroid.lib.android.RetrogradeComponentActivity
import com.swordfish.lemuroid.lib.bios.BiosManager
import com.swordfish.lemuroid.lib.core.CoreUpdater
import com.swordfish.lemuroid.lib.injection.PerActivity
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.MetaSystemID
import com.swordfish.lemuroid.lib.library.covers.CustomCoverManager
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.lemuroid.lib.savesync.SaveSyncManager
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import dagger.Provides
import kotlinx.coroutines.DelicateCoroutinesApi
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.GlobalScope
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import javax.inject.Inject

@OptIn(DelicateCoroutinesApi::class)
class MainActivity :
    RetrogradeComponentActivity(),
    BusyActivity,
    GameLaunchHost {
    private var menuOrientationListener: android.content.SharedPreferences.OnSharedPreferenceChangeListener? = null

    override fun onDestroy() {
        menuOrientationListener?.let { OrientationSettings.stopFollowing(this, it) }
        super.onDestroy()
    }

    @Inject
    lateinit var gameLaunchTaskHandler: GameLaunchTaskHandler

    @Inject
    lateinit var saveSyncManager: SaveSyncManager

    @Inject
    lateinit var retrogradeDb: RetrogradeDatabase

    @Inject
    lateinit var gameInteractor: GameInteractor

    @Inject
    lateinit var biosManager: BiosManager

    @Inject
    lateinit var settingsInteractor: SettingsInteractor

    @Inject
    lateinit var inputDeviceManager: InputDeviceManager

    @Inject
    lateinit var coreUpdater: CoreUpdater

    private val reviewManager = ReviewManager()

    private var tvSettings = false

    private val mainViewModel: MainViewModel by viewModels {
        MainViewModel.Factory(applicationContext, saveSyncManager)
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        drawBehindSystemBars()
        super.onCreate(savedInstanceState)
        // NeoBandit: TVs whose launcher only lists phone apps (plain Android on a TV) open this
        // screen: switch to the TV interface, which works with a remote or a controller.
        // On TV, MainTVActivity opens this screen for the full settings (EXTRA_TV_SETTINGS).
        tvSettings = intent?.getBooleanExtra(EXTRA_TV_SETTINGS, false) == true
        if (TVHelper.isTV(applicationContext) && !tvSettings) {
            // The launcher's action goes along, so "Open last game on start" works there too.
            startActivity(
                Intent(this, MainTVActivity::class.java)
                    .setAction(intent?.action)
                    .putExtra(
                        NotificationsManager.EXTRA_FROM_NOTIFICATION,
                        intent?.getBooleanExtra(NotificationsManager.EXTRA_FROM_NOTIFICATION, false) == true,
                    ),
            )
            finish()
            return
        }
        menuOrientationListener = OrientationSettings.followMenuOrientation(this)

        GlobalScope.safeLaunch {
            reviewManager.initialize(applicationContext)
        }

        if (savedInstanceState == null && !tvSettings) openLastGameIfAsked()

        setContent {
            val navController = rememberNavController()
            val coreDownloads = remember { CoreDownloads(applicationContext, retrogradeDb, coreUpdater) }
            val themeChoice by rememberStringPreference(stringResource(R.string.pref_key_theme), THEME_SYSTEM)
            LaunchedEffect(themeChoice) { AppNightMode.apply(this@MainActivity) }
            AppTheme {
                ThemedSystemBars()
                CompositionLocalProvider(LocalCoreDownloads provides coreDownloads) {
                    MainFolderAccessGate {
                        FirstLaunchSetupLayer {
                            MainScreen(navController)
                        }
                        // Also on TV's settings screen: "Check for updates" is answered by the screen in front.
                        AppUpdateDialogs()
                    }
                }
            }
        }
    }

    /**
     * NeoBandit: with "Open last game on start", opening the app from the launcher starts the last
     * played game straight away; closing it shows the start screen. Not from shortcuts.
     */
    private fun openLastGameIfAsked() {
        if (intent?.action != Intent.ACTION_MAIN) return
        if (intent?.getBooleanExtra(NotificationsManager.EXTRA_FROM_NOTIFICATION, false) == true) return
        if (!FirstLaunchSetup.isDone(applicationContext)) return
        val enabled =
            SharedPreferencesHelper
                .getSharedPreferences(applicationContext)
                .getBoolean(getString(R.string.pref_key_open_last_game), false)
        if (!enabled) return
        lifecycleScope.launch {
            val game = withContext(Dispatchers.IO) { retrogradeDb.gameDao().asyncSelectFirstRecents(1).firstOrNull() }
            if (game != null) gameInteractor.onGamePlay(game)
        }
    }

    private fun startScreenRoute(): MainRoute {
        if (tvSettings) {
            val route = intent?.getStringExtra(EXTRA_TV_ROUTE)
            return MainRoute.entries.firstOrNull { it.name == route } ?: MainRoute.SETTINGS
        }
        val value =
            SharedPreferencesHelper
                .getSharedPreferences(applicationContext)
                .getString(getString(R.string.pref_key_start_screen), START_SCREEN_HOME)
        return when (value) {
            START_SCREEN_FAVORITES -> MainRoute.FAVORITES
            START_SCREEN_SYSTEMS -> MainRoute.SYSTEMS
            else -> MainRoute.HOME
        }
    }

    @OptIn(ExperimentalMaterial3Api::class)
    @Composable
    private fun MainScreen(navController: NavHostController) {
        AppTheme {
            val navBackStackEntry = navController.currentBackStackEntryAsState()
            val currentDestination = navBackStackEntry.value?.destination
            val currentRoute =
                currentDestination
                    ?.route
                    ?.let { MainRoute.findByRoute(it) }
                    ?: MainRoute.HOME

            val infoDialogDisplayed =
                remember {
                    mutableStateOf(false)
                }

            LaunchedEffect(currentRoute) {
                mainViewModel.changeRoute(currentRoute)
            }

            val selectedGameState =
                remember {
                    mutableStateOf<Game?>(null)
                }

            val onGameLongClick = { game: Game ->
                selectedGameState.value = game
            }

            val onGameClick = { game: Game ->
                gameInteractor.onGamePlay(game)
            }

            val onGameFavoriteToggle = { game: Game, isFavorite: Boolean ->
                gameInteractor.onFavoriteToggle(game, isFavorite)
            }

            val onHelpPressed = {
                infoDialogDisplayed.value = true
            }

            // NeoBandit: the tab the app opens on (Settings > General > Start screen).
            val startRoute = remember { startScreenRoute() }

            val mainUIState =
                mainViewModel.state
                    .collectAsState(MainViewModel.UiState())
                    .value

            Scaffold(
                // NeoBandit: the page background, with soft light in two corners (see softCornerLight).
                modifier = Modifier.softCornerLight(),
                containerColor = androidx.compose.ui.graphics.Color.Transparent,
                // A transparent container has no matching text colour: set it, or text turns black.
                contentColor = MaterialTheme.colorScheme.onBackground,
                topBar = {
                    MainTopBar(
                        currentRoute = currentRoute,
                        navController = navController,
                        onHelpPressed = onHelpPressed,
                        mainUIState = mainUIState,
                        onUpdateQueryString = { mainViewModel.changeQueryString(it) },
                    )
                },
                bottomBar = { MainNavigationBar(currentRoute, navController) },
            ) { padding ->
                NavHost(
                    modifier = Modifier.fillMaxSize(),
                    navController = navController,
                    startDestination = startRoute.route,
                    // Quick crossfade; the screen being left ignores touches (see ScreenTransitionContent).
                    enterTransition = { fadeIn(tween(SCREEN_FADE_MS)) },
                    exitTransition = { fadeOut(tween(SCREEN_FADE_MS)) },
                    popEnterTransition = { fadeIn(tween(SCREEN_FADE_MS)) },
                    popExitTransition = { fadeOut(tween(SCREEN_FADE_MS)) },
                ) {
                    composable(MainRoute.HOME) {
                        HomeScreen(
                            modifier = Modifier.padding(padding),
                            viewModel =
                                viewModel(
                                    factory =
                                        HomeViewModel.Factory(
                                            applicationContext,
                                            retrogradeDb,
                                        ),
                                ),
                            onGameClick = onGameClick,
                            onGameLongClick = onGameLongClick,
                            onGameFavoriteToggle = onGameFavoriteToggle,
                        )
                    }
                    composable(MainRoute.FAVORITES) {
                        FavoritesScreen(
                            modifier = Modifier.padding(padding),
                            viewModel =
                                viewModel(
                                    factory = FavoritesViewModel.Factory(retrogradeDb),
                                ),
                            onGameClick = onGameClick,
                            onGameLongClick = onGameLongClick,
                            onGameFavoriteToggle = onGameFavoriteToggle,
                        )
                    }
                    composable(MainRoute.SEARCH) {
                        SearchScreen(
                            modifier = Modifier.padding(padding),
                            viewModel =
                                viewModel(
                                    factory = SearchViewModel.Factory(retrogradeDb),
                                ),
                            searchQuery = mainUIState.searchQuery,
                            onGameClick = onGameClick,
                            onGameLongClick = onGameLongClick,
                            onGameFavoriteToggle = onGameFavoriteToggle,
                            onResetSearchQuery = { mainViewModel.changeQueryString("") },
                        )
                    }
                    composable(MainRoute.SYSTEMS) {
                        MetaSystemsScreen(
                            modifier = Modifier.padding(padding),
                            navController = navController,
                            viewModel =
                                viewModel(
                                    factory =
                                        MetaSystemsViewModel.Factory(
                                            retrogradeDb,
                                            applicationContext,
                                        ),
                                ),
                        )
                    }
                    composable(MainRoute.SYSTEM_GAMES) { entry ->
                        val metaSystemId = entry.arguments?.getString("metaSystemId")
                        GamesScreen(
                            modifier = Modifier.padding(padding),
                            viewModel =
                                viewModel(
                                    factory =
                                        GamesViewModel.Factory(
                                            retrogradeDb,
                                            MetaSystemID.valueOf(metaSystemId!!),
                                        ),
                                ),
                            onGameClick = onGameClick,
                            onGameLongClick = onGameLongClick,
                            onGameFavoriteToggle = onGameFavoriteToggle,
                        )
                    }
                    composable(MainRoute.SETTINGS) {
                        SettingsScreen(
                            modifier = Modifier.padding(padding),
                            isSaveSyncSupported = saveSyncManager.isSupported(),
                            navController = navController,
                        )
                    }
                    composable(MainRoute.SETTINGS_GENERAL) {
                        GeneralSettingsScreen(modifier = Modifier.padding(padding), navController = navController)
                    }
                    composable(MainRoute.SETTINGS_LIBRARY) {
                        LibrarySettingsScreen(
                            modifier = Modifier.padding(padding),
                            viewModel =
                                viewModel(
                                    factory =
                                        SettingsViewModel.Factory(
                                            applicationContext,
                                            settingsInteractor,
                                            FlowSharedPreferences(
                                                SharedPreferencesHelper.getLegacySharedPreferences(
                                                    applicationContext,
                                                ),
                                            ),
                                        ),
                                ),
                            navController = navController,
                        )
                    }
                    composable(MainRoute.SETTINGS_VIDEO) {
                        VideoAndSoundSettingsScreen(modifier = Modifier.padding(padding), navController = navController)
                    }
                    composable(MainRoute.SETTINGS_GAMES) {
                        GamesSettingsScreen(modifier = Modifier.padding(padding), navController = navController)
                    }
                    composable(MainRoute.SETTINGS_CONTROLS) {
                        ControlsSettingsScreen(modifier = Modifier.padding(padding), navController = navController)
                    }
                    composable(MainRoute.SETTINGS_ADVANCED) {
                        AdvancedSettingsScreen(
                            modifier = Modifier.padding(padding),
                            viewModel =
                                viewModel(
                                    factory =
                                        AdvancedSettingsViewModel.Factory(
                                            applicationContext,
                                            settingsInteractor,
                                        ),
                                ),
                            navController = navController,
                        )
                    }
                    composable(MainRoute.SETTINGS_ABOUT) {
                        AboutScreen(modifier = Modifier.padding(padding))
                    }
                    composable(MainRoute.SETTINGS_CORES) {
                        CoreSettingsScreen(modifier = Modifier.padding(padding))
                    }
                    composable(MainRoute.SETTINGS_FAST_FORWARD) {
                        FastForwardSettingsScreen(modifier = Modifier.padding(padding))
                    }
                    composable(MainRoute.SETTINGS_TOUCH_BUTTONS) {
                        TouchButtonsSettingsScreen(modifier = Modifier.padding(padding))
                    }
                    composable(MainRoute.SETTINGS_ARTWORK) {
                        ArtworkSettingsScreen(modifier = Modifier.padding(padding))
                    }
                    composable(MainRoute.SETTINGS_THEME) {
                        com.swordfish.lemuroid.app.mobile.feature.settings.theme.ThemeSettingsScreen(
                            modifier = Modifier.padding(padding),
                        )
                    }
                    composable(MainRoute.SETTINGS_DOWNLOADS) {
                        com.swordfish.lemuroid.app.mobile.feature.settings.general.DownloadsScreen(
                            modifier = Modifier.padding(padding),
                            onStarted = { navController.goBack(MainRoute.SETTINGS_DOWNLOADS) },
                        )
                    }
                    composable(MainRoute.SETTINGS_VIDEO_FILTER) {
                        VideoFilterSettingsScreen(modifier = Modifier.padding(padding))
                    }
                    composable(MainRoute.SETTINGS_BIOS) {
                        BiosScreen(
                            modifier = Modifier.padding(padding),
                            viewModel =
                                viewModel(
                                    factory = BiosSettingsViewModel.Factory(biosManager),
                                ),
                        )
                    }
                    composable(MainRoute.SETTINGS_INPUT_DEVICES) {
                        InputDevicesSettingsScreen(
                            modifier = Modifier.padding(padding),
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
                    composable(MainRoute.SETTINGS_SAVE_SYNC) {
                        SaveSyncSettingsScreen(
                            modifier = Modifier.padding(padding),
                            viewModel =
                                viewModel(
                                    factory =
                                        SaveSyncSettingsViewModel.Factory(
                                            application,
                                            saveSyncManager,
                                        ),
                                ),
                        )
                    }
                }
            }

            MainGameContextActions(
                selectedGameState = selectedGameState,
                shortcutSupported = gameInteractor.supportShortcuts(),
                onGamePlay = { gameInteractor.onGamePlay(it) },
                onGameRestart = { gameInteractor.onGameRestart(it) },
                onFavoriteToggle = { game: Game, isFavorite: Boolean ->
                    gameInteractor.onFavoriteToggle(game, isFavorite)
                },
                onCreateShortcut = { gameInteractor.onCreateShortcut(it) },
                onSetCustomName = { game, name -> gameInteractor.onSetCustomName(game, name) },
                onClearCustomName = { game -> gameInteractor.onClearCustomName(game) },
                onSetCustomCoverUri = { game, uri -> gameInteractor.onSetCustomCoverUri(game, uri) },
                onClearCustomCoverUri = { game -> gameInteractor.onClearCustomCoverUri(game) },
            )

            if (infoDialogDisplayed.value) {
                val message =
                    remember {
                        val systemFolders =
                            GameSystem
                                .all()
                                .joinToString(", ") { "<i>${it.id.dbname}</i>" }

                        getString(R.string.lemuroid_help_content)
                            .replace("\$SYSTEMS", systemFolders)
                    }

                AlertDialog(
                    // NeoBandit: Compose's own HTML support (bold, italic, line breaks).
                    text = { Text(text = AnnotatedString.fromHtml(message)) },
                    onDismissRequest = { infoDialogDisplayed.value = false },
                    confirmButton = { },
                )
            }
        }
    }

    override fun activity(): Activity = this

    override fun isBusy(): Boolean = mainViewModel.state.value.operationInProgress ?: false

    // NeoBandit: the game screen's result through the activity result API (was onActivityResult).
    private val gameLauncher =
        registerForActivityResult(ActivityResultContracts.StartActivityForResult()) { result ->
            onGameFinished(result.resultCode, result.data)
        }

    override fun launchGameActivity(intent: Intent) = gameLauncher.launch(intent)

    private fun onGameFinished(
        resultCode: Int,
        data: Intent?,
    ) {
        GlobalScope.safeLaunch {
            gameLaunchTaskHandler.handleGameFinish(
                true,
                this@MainActivity,
                resultCode,
                data,
            )
        }
    }

    companion object {
        private const val EXTRA_TV_SETTINGS = "tv_settings"
        private const val EXTRA_TV_ROUTE = "tv_route"

        /**
         * NeoBandit: the phone settings screens, for the TV interface (D-pad friendly in Compose), on
         * the main settings page or on one of its pages ([route]).
         */
        fun startTVSettings(
            context: android.content.Context,
            route: MainRoute? = null,
        ) {
            val intent =
                Intent(context, MainActivity::class.java)
                    .putExtra(EXTRA_TV_SETTINGS, true)
                    .putExtra(EXTRA_TV_ROUTE, route?.name)
            context.startActivity(intent)
        }
    }

    @dagger.Module
    abstract class Module {
        @dagger.Module
        companion object {
            @Provides
            @PerActivity
            @JvmStatic
            fun settingsInteractor(
                activity: MainActivity,
                directoriesManager: DirectoriesManager,
                retrogradeDb: RetrogradeDatabase,
                customCoverManager: CustomCoverManager,
            ) = SettingsInteractor(activity, directoriesManager, retrogradeDb, customCoverManager)

            @Provides
            @PerActivity
            @JvmStatic
            fun gameInteractor(
                activity: MainActivity,
                retrogradeDb: RetrogradeDatabase,
                shortcutsGenerator: ShortcutsGenerator,
                gameLauncher: GameLauncher,
                customCoverManager: CustomCoverManager,
            ) = GameInteractor(activity, retrogradeDb, false, shortcutsGenerator, gameLauncher, customCoverManager)
        }
    }
}

private const val START_SCREEN_HOME = "home"
private const val START_SCREEN_FAVORITES = "favorites"
private const val START_SCREEN_SYSTEMS = "systems"

/**
 * NeoBandit: the page background with a soft glow of the theme's accent colour from the top-left
 * corner and a fainter one from the bottom-right, for a little depth. A static gradient, so it costs
 * no battery. None with Tint background off or the black theme.
 */
@Composable
internal fun Modifier.softCornerLight(): Modifier {
    val colors = MaterialTheme.colorScheme
    val background = colors.background
    val light = colors.primaryContainer
    val tint = LocalBackgroundTint.current
    val strength = if (background.luminance() > 0.5f) LIGHT_THEME_GLOW else DARK_THEME_GLOW
    return drawBehind {
        drawRect(background)
        if (!tint) return@drawBehind

        fun glow(
            center: Offset,
            radiusX: Float,
            radiusY: Float,
            alpha: Float,
        ) {
            scale(scaleX = 1f, scaleY = radiusY / radiusX, pivot = center) {
                drawCircle(
                    brush =
                        Brush.radialGradient(
                            listOf(light.copy(alpha = alpha), light.copy(alpha = 0f)),
                            center,
                            radiusX,
                        ),
                    radius = radiusX,
                    center = center,
                )
            }
        }
        glow(Offset.Zero, size.width * 0.9f, size.height * 0.45f, strength)
        glow(Offset(size.width, size.height), size.width * 0.8f, size.height * 0.4f, strength * 0.7f)
    }
}

private const val DARK_THEME_GLOW = 0.55f
private const val LIGHT_THEME_GLOW = 0.5f
