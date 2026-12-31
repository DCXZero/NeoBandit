package com.swordfish.lemuroid.app.mobile.feature.main

import android.app.Activity
import android.content.Intent
import android.graphics.Bitmap
import android.os.Bundle
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Scaffold
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.graphics.luminance
import androidx.compose.ui.graphics.toArgb
import androidx.compose.ui.layout.onSizeChanged
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.IntSize
import androidx.lifecycle.lifecycleScope
import androidx.lifecycle.viewmodel.compose.viewModel
import androidx.navigation.NavGraph.Companion.findStartDestination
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
import com.swordfish.lemuroid.app.mobile.feature.settings.about.CreditsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.about.HelpScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.about.LicensesScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.about.LogScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.about.SystemsListScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.artwork.ArtworkSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.bios.BiosScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.bios.BiosSettingsViewModel
import com.swordfish.lemuroid.app.mobile.feature.settings.cores.CoreSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.fastforward.TouchButtonsSettingsScreen
import com.swordfish.lemuroid.app.mobile.feature.settings.general.AdvancedSettingsScreen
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
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LocalTintColor
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.THEME_SYSTEM
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.ThemedSystemBars
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.rememberStringPreference
import com.swordfish.lemuroid.app.shared.GameInteractor
import com.swordfish.lemuroid.app.shared.game.BaseGameActivity
import com.swordfish.lemuroid.app.shared.game.GameLaunchHost
import com.swordfish.lemuroid.app.shared.game.GameLaunchLayer
import com.swordfish.lemuroid.app.shared.game.GameLauncher
import com.swordfish.lemuroid.app.shared.input.InputDeviceManager
import com.swordfish.lemuroid.app.shared.main.BusyActivity
import com.swordfish.lemuroid.app.shared.main.GameLaunchTaskHandler
import com.swordfish.lemuroid.app.shared.notices.NoticeLayer
import com.swordfish.lemuroid.app.shared.settings.OrientationSettings
import com.swordfish.lemuroid.app.shared.settings.SettingsInteractor
import com.swordfish.lemuroid.app.tv.main.MainTVActivity
import com.swordfish.lemuroid.app.tv.shared.TVHelper
import com.swordfish.lemuroid.app.utils.android.drawBehindSystemBars
import com.swordfish.lemuroid.common.coroutines.safeLaunch
import com.swordfish.lemuroid.ext.feature.review.ReviewManager
import com.swordfish.lemuroid.lib.android.RetrogradeComponentActivity
import com.swordfish.lemuroid.lib.bios.BiosCheck
import com.swordfish.lemuroid.lib.bios.BiosManager
import com.swordfish.lemuroid.lib.core.CoreUpdater
import com.swordfish.lemuroid.lib.injection.PerActivity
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
import kotlin.math.roundToInt
import kotlin.math.sqrt
import android.graphics.Color as AndroidColor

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

    private val biosCheck by lazy { BiosCheck(applicationContext, biosManager, retrogradeDb.gameDao()) }

    @Inject
    lateinit var settingsInteractor: SettingsInteractor

    @Inject
    lateinit var inputDeviceManager: InputDeviceManager

    @Inject
    lateinit var coreUpdater: CoreUpdater

    private val reviewManager = ReviewManager()

    private val mainViewModel: MainViewModel by viewModels {
        MainViewModel.Factory(applicationContext, saveSyncManager)
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        drawBehindSystemBars()
        super.onCreate(savedInstanceState)
        // NeoBandit: TVs whose launcher only lists phone apps (plain Android on a TV) open this
        // screen: switch to the TV interface, which works with a remote or a controller.
        if (TVHelper.isTV(applicationContext)) {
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

        if (savedInstanceState == null) openLastGameIfAsked()

        setContent {
            val navController = rememberNavController()
            val setupLibrary = remember { SetupLibrary(retrogradeDb.gameDao(), biosCheck) }
            val coreDownloads = remember { CoreDownloads(applicationContext, retrogradeDb, coreUpdater) }
            val themeChoice by rememberStringPreference(stringResource(R.string.pref_key_theme), THEME_SYSTEM)
            LaunchedEffect(themeChoice) { AppNightMode.apply(this@MainActivity) }
            AppTheme {
                ThemedSystemBars()
                CompositionLocalProvider(LocalCoreDownloads provides coreDownloads) {
                    MainFolderAccessGate {
                        FirstLaunchSetupLayer(setupLibrary) {
                            MainScreen(navController)
                        }
                        AppUpdateDialogs()
                        GameLaunchLayer()
                    }
                    NoticeLayer(bottom = with(LocalDensity.current) { bottomBarHeight.intValue.toDp() })
                }
            }
        }
    }

    /** In pixels: the notices are above it. */
    private val bottomBarHeight = mutableIntStateOf(0)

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

            // NeoBandit: the tab the app opens on (Settings > General > Start screen).
            val startRoute = remember { startScreenRoute() }

            val goToStart by FirstLaunchSetup.goToStart.collectAsState()
            LaunchedEffect(goToStart) {
                if (!goToStart) return@LaunchedEffect
                FirstLaunchSetup.goToStart(false)
                // Read now: it may have been changed in Settings.
                navController.navigate(startScreenRoute().route) {
                    popUpTo(navController.graph.findStartDestination().id)
                    launchSingleTop = true
                }
            }

            val mainUIState =
                mainViewModel.state
                    .collectAsState(MainViewModel.UiState())
                    .value

            Scaffold(
                // NeoBandit: the page background, with the Background tint.
                modifier = Modifier.tintedBackground(),
                containerColor = androidx.compose.ui.graphics.Color.Transparent,
                // A transparent container has no matching text colour: set it, or text turns black.
                contentColor = MaterialTheme.colorScheme.onBackground,
                topBar = {
                    MainTopBar(
                        currentRoute = currentRoute,
                        navController = navController,
                        mainUIState = mainUIState,
                        onUpdateQueryString = { mainViewModel.changeQueryString(it) },
                    )
                },
                bottomBar = {
                    MainNavigationBar(currentRoute, navController, onHeight = { bottomBarHeight.intValue = it })
                },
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
                                    factory = HomeViewModel.Factory(retrogradeDb),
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
                            navController = navController,
                        )
                    }
                    composable(MainRoute.SETTINGS_GENERAL) {
                        GeneralSettingsScreen(
                            modifier = Modifier.padding(padding),
                            navController = navController,
                        )
                    }
                    composable(MainRoute.SETTINGS_LIBRARY) {
                        LibrarySettingsScreen(
                            modifier = Modifier.padding(padding),
                            viewModel =
                                viewModel(
                                    factory =
                                        SettingsViewModel.Factory(
                                            applicationContext,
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
                        GamesSettingsScreen(
                            modifier = Modifier.padding(padding),
                            isSaveSyncSupported = saveSyncManager.isSupported(),
                            navController = navController,
                        )
                    }
                    composable(MainRoute.SETTINGS_ADVANCED) {
                        AdvancedSettingsScreen(
                            modifier = Modifier.padding(padding),
                            onReset = {
                                settingsInteractor.resetAllSettings()
                                navController.popBackStack()
                            },
                        )
                    }
                    composable(MainRoute.SETTINGS_CONTROLS) {
                        ControlsSettingsScreen(modifier = Modifier.padding(padding), navController = navController)
                    }
                    composable(MainRoute.SETTINGS_ABOUT) {
                        AboutScreen(modifier = Modifier.padding(padding), onOpen = navController::navigateToRoute)
                    }
                    composable(MainRoute.SETTINGS_HELP) {
                        HelpScreen(modifier = Modifier.padding(padding), onOpen = navController::navigateToRoute)
                    }
                    composable(MainRoute.SETTINGS_LOG) {
                        LogScreen(modifier = Modifier.padding(padding))
                    }
                    composable(MainRoute.SETTINGS_SYSTEMS) {
                        SystemsListScreen(modifier = Modifier.padding(padding))
                    }
                    composable(MainRoute.SETTINGS_CREDITS) {
                        CreditsScreen(modifier = Modifier.padding(padding))
                    }
                    composable(MainRoute.SETTINGS_LICENSES) {
                        LicensesScreen(modifier = Modifier.padding(padding))
                    }
                    composable(MainRoute.SETTINGS_CORES) {
                        CoreSettingsScreen(modifier = Modifier.padding(padding))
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
                            onStarted = { navController.popBackStack() },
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
                                    factory = BiosSettingsViewModel.Factory(biosManager, biosCheck),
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
                filesOf = gameInteractor::filesOf,
                onDeleteGame = { gameInteractor.onDeleteGame(it) },
            )
        }
    }

    override fun activity(): Activity = this

    override fun isBusy(): Boolean = mainViewModel.state.value.operationInProgress != null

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
 * NeoBandit: the page background, with Background tint as Windows 11's own windows have it: the accent colour's hue in
 * a wide soft area left of the middle, as bright as the rest. The same on the desktop (tintOf() and tintAt() in
 * theme.cpp). Pages higher than wide would stretch it: they have two near corners, with a third of the page left
 * plain. A picture made once for the page's size, so it costs no battery. None on the black theme.
 */
@Composable
internal fun Modifier.tintedBackground(alpha: Float = 1f): Modifier {
    val background = MaterialTheme.colorScheme.background
    val tints = LocalBackgroundTint.current
    val most = if (tints) background.withHueOf(LocalTintColor.current) else background
    val plain = if (tints) background.besideTint() else background
    var size by remember { mutableStateOf(IntSize.Zero) }
    // For another size, the last one is there until the new one is made; for other colours, none.
    val colors = plain to most
    val tint by produceState<Pair<Pair<Color, Color>, ImageBitmap>?>(null, colors, size) {
        val empty = !tints || size.width == 0 || size.height == 0
        value = if (empty) null else colors to withContext(Dispatchers.Default) { tintPicture(size, plain, most) }
    }
    return onSizeChanged { size = it }.drawBehind {
        val picture = tint?.takeIf { it.first == colors }?.second
        // Under the picture too, unless what's behind has to show the same through both.
        if (picture == null || alpha == 1f) drawRect(plain, alpha = alpha)
        if (picture == null) return@drawBehind
        val whole = IntSize(this.size.width.roundToInt(), this.size.height.roundToInt())
        drawImage(picture, dstSize = whole, alpha = alpha, filterQuality = FilterQuality.None)
    }
}

/** A soft area of tint in a picture: its middle, and how far it goes from there, as parts of the picture. */
private class TintArea(
    width: Int,
    height: Int,
    x: Float,
    y: Float,
    wide: Float,
    high: Float,
) {
    private val across = FloatArray(width) { ((it / width.toFloat() - x) / wide).let { away -> away * away } }
    private val down = FloatArray(height) { ((it / height.toFloat() - y) / high).let { away -> away * away } }

    /** How much tint there is, up to [TINT_ONE]. */
    fun at(
        x: Int,
        y: Int,
    ) = STEPS[((across[x] + down[y]) * TINT_STEPS).toInt().coerceAtMost(TINT_STEPS)]

    private companion object {
        /** By the distance squared to the middle: 1 is the edge. */
        val STEPS =
            IntArray(TINT_STEPS + 1) {
                val much = ((1 - sqrt(it / TINT_STEPS.toFloat())) / 0.75f).coerceAtMost(1f)
                (much * much * (3 - 2 * much) * TINT_ONE).toInt()
            }
    }
}

/** At half the size, which isn't seen: a quarter of the memory. */
private fun tintPicture(
    size: IntSize,
    from: Color,
    to: Color,
): ImageBitmap {
    val width = (size.width + 1) / 2
    val height = (size.height + 1) / 2
    val portrait = height > width
    val first =
        if (portrait) {
            TintArea(width, height, 0.1f, 0.1f, 0.9f, 0.4f)
        } else {
            TintArea(width, height, 0.34f, 0.45f, 0.6f, 1.1f)
        }
    // Over the navigation bar.
    val second = if (portrait) TintArea(width, height, 0.95f, 0.78f, 0.9f, 0.37f) else null
    val start = from.toArgb()
    val end = to.toArgb()
    val red = AndroidColor.red(end) - AndroidColor.red(start)
    val green = AndroidColor.green(end) - AndroidColor.green(start)
    val blue = AndroidColor.blue(end) - AndroidColor.blue(start)
    val pixels = IntArray(width * height)
    for (y in 0 until height) {
        for (x in 0 until width) {
            val one = first.at(x, y)
            val other = if (second == null) 0 else second.at(x, y)
            // Where they meet, never more than all of the tint.
            val much = one + ((TINT_ONE - one).toLong() * other / TINT_ONE).toInt()
            // Less than a step of noise: without it, so few steps so far apart are seen as bands.
            val noise = ((x * 73856093) xor (y * 19349663)) * -1640531527 ushr 16
            pixels[y * width + x] = start +
                ((red * much + noise shr 16) shl 16) +
                ((green * much + noise shr 16) shl 8) +
                (blue * much + noise shr 16)
        }
    }
    return Bitmap.createBitmap(pixels, width, height, Bitmap.Config.ARGB_8888).asImageBitmap()
}

/** Away from the tint: a little darker on dark, where gray looks lighter than a colour that's as bright. */
private fun Color.besideTint(): Color {
    if (luminance() > 0.5f) return this

    // Never under black, which the colours fade from after the black theme.
    fun less(part: Float) = (part - DARK_THEME_LESS).coerceAtLeast(0f)
    return Color(less(red), less(green), less(blue))
}

/** What [accent] has over a gray that's as bright, on this colour. Pale ones tint less. */
private fun Color.withHueOf(accent: Color): Color {
    val gray = 0.2126f * accent.red + 0.7152f * accent.green + 0.0722f * accent.blue
    val range = maxOf(accent.red, accent.green, accent.blue) - minOf(accent.red, accent.green, accent.blue)
    val much = (if (luminance() > 0.5f) LIGHT_THEME_TINT else DARK_THEME_TINT) / range.coerceAtLeast(PALE_ACCENT)

    fun part(
        own: Float,
        its: Float,
    ) = (own + (its - gray) * much).coerceIn(0f, 1f)
    return Color(part(red, accent.red), part(green, accent.green), part(blue, accent.blue))
}

/** Parts of the tint's distance, and what all of the tint is in [tintPicture]'s whole numbers. */
private const val TINT_STEPS = 4096
private const val TINT_ONE = 1 shl 16
private const val DARK_THEME_TINT = 15 / 255f
private const val LIGHT_THEME_TINT = 10 / 255f
private const val DARK_THEME_LESS = 3 / 255f
private const val PALE_ACCENT = 48 / 255f
