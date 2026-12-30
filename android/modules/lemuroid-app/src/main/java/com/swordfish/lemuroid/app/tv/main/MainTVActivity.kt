package com.swordfish.lemuroid.app.tv.main

import android.Manifest
import android.app.Activity
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import android.os.Bundle
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.ui.res.stringResource
import androidx.core.content.ContextCompat
import androidx.lifecycle.ViewModelProvider
import androidx.lifecycle.lifecycleScope
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.main.FirstLaunchSetup
import com.swordfish.lemuroid.app.mobile.feature.settings.general.CoreDownloads
import com.swordfish.lemuroid.app.mobile.feature.shortcuts.ShortcutsGenerator
import com.swordfish.lemuroid.app.mobile.shared.NotificationsManager
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.AppNightMode
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.AppTheme
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.THEME_SYSTEM
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.rememberStringPreference
import com.swordfish.lemuroid.app.shared.GameInteractor
import com.swordfish.lemuroid.app.shared.game.BaseGameActivity
import com.swordfish.lemuroid.app.shared.game.GameLaunchHost
import com.swordfish.lemuroid.app.shared.game.GameLaunchLayer
import com.swordfish.lemuroid.app.shared.game.GameLauncher
import com.swordfish.lemuroid.app.shared.input.InputDeviceManager
import com.swordfish.lemuroid.app.shared.main.BusyActivity
import com.swordfish.lemuroid.app.shared.main.GameLaunchTaskHandler
import com.swordfish.lemuroid.app.shared.settings.SettingsInteractor
import com.swordfish.lemuroid.app.tv.channel.ChannelUpdateWork
import com.swordfish.lemuroid.app.tv.compose.TVActions
import com.swordfish.lemuroid.app.tv.compose.TVApp
import com.swordfish.lemuroid.app.tv.compose.TVPageSources
import com.swordfish.lemuroid.app.tv.setup.TVSetupActivity
import com.swordfish.lemuroid.app.tv.shared.BaseTVActivity
import com.swordfish.lemuroid.app.tv.shared.TVHelper
import com.swordfish.lemuroid.app.tv.shared.TVUpdateDialogs
import com.swordfish.lemuroid.common.coroutines.safeLaunch
import com.swordfish.lemuroid.common.displayToast
import com.swordfish.lemuroid.lib.bios.BiosCheck
import com.swordfish.lemuroid.lib.bios.BiosManager
import com.swordfish.lemuroid.lib.core.CoreUpdater
import com.swordfish.lemuroid.lib.injection.PerActivity
import com.swordfish.lemuroid.lib.library.covers.CustomCoverManager
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import com.swordfish.lemuroid.lib.savesync.SaveSyncManager
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import dagger.Provides
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import javax.inject.Inject

class MainTVActivity :
    BaseTVActivity(),
    BusyActivity,
    GameLaunchHost {
    @Inject
    lateinit var gameLaunchTaskHandler: GameLaunchTaskHandler

    @Inject
    lateinit var gameInteractor: GameInteractor

    @Inject
    lateinit var retrogradeDb: RetrogradeDatabase

    @Inject
    lateinit var saveSyncManager: SaveSyncManager

    @Inject
    lateinit var biosManager: BiosManager

    @Inject
    lateinit var inputDeviceManager: InputDeviceManager

    @Inject
    lateinit var coreUpdater: CoreUpdater

    @Inject
    lateinit var settingsInteractor: SettingsInteractor

    var mainViewModel: MainTVViewModel? = null

    override fun activity(): Activity = this

    override fun isBusy(): Boolean = mainViewModel?.inProgress?.value != null

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        // A home screen channel link while the app is already open: the open screen is used, not
        // a second copy on top of it (or of a game).
        if (!isTaskRoot && intent?.action == Intent.ACTION_VIEW) {
            finish()
            return
        }

        val factory = MainTVViewModel.Factory(applicationContext)
        val viewModel = ViewModelProvider(this, factory).get(MainTVViewModel::class.java)
        mainViewModel = viewModel

        // NeoBandit: the TV interface, in Compose for TV (see TVApp).
        val actions =
            TVActions(
                appContext = applicationContext,
                gameInteractor = gameInteractor,
                saveSyncManager = saveSyncManager,
                chooseRomsFolder = { TVHelper.launchRomsFolderPicker(this) },
                pages =
                    TVPageSources(
                        biosManager,
                        BiosCheck(applicationContext, biosManager, retrogradeDb.gameDao()),
                        inputDeviceManager,
                        CoreDownloads(applicationContext, retrogradeDb, coreUpdater),
                        settingsInteractor,
                    ),
            )
        setContent {
            val themeChoice by rememberStringPreference(stringResource(R.string.pref_key_theme), THEME_SYSTEM)
            LaunchedEffect(themeChoice) { AppNightMode.apply(this@MainTVActivity) }
            TVApp(retrogradeDb, actions, viewModel.inProgress)
            AppTheme { GameLaunchLayer() }
        }

        // Asked once, not again each time the screen is recreated.
        if (savedInstanceState == null) ensureLegacyStoragePermissionsIfNeeded()
        TVUpdateDialogs.attach(this)

        // NeoBandit: first launch on a TV opens the TV setup.
        if (savedInstanceState == null && !FirstLaunchSetup.isDone(applicationContext)) {
            TVSetupActivity.start(this)
        }
        if (savedInstanceState == null) openLastGameIfAsked()
    }

    /** NeoBandit: "Open last game on start" (Settings > General), as on phones. */
    private fun openLastGameIfAsked() {
        if (intent?.action != Intent.ACTION_MAIN) return
        if (intent?.getBooleanExtra(NotificationsManager.EXTRA_FROM_NOTIFICATION, false) == true) return
        if (!FirstLaunchSetup.isDone(applicationContext)) return
        val enabled =
            com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
                .getSharedPreferences(applicationContext)
                .getBoolean(getString(R.string.pref_key_open_last_game), false)
        if (!enabled) return
        lifecycleScope.launch {
            val game =
                withContext(Dispatchers.IO) { retrogradeDb.gameDao().asyncSelectFirstRecents(1).firstOrNull() }
            if (game != null) gameInteractor.onGamePlay(game)
        }
    }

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
        ChannelUpdateWork.enqueue(applicationContext)
        // Tied to this screen: the work needs it (dialogs) and mustn't keep it alive once closed.
        lifecycleScope.safeLaunch {
            gameLaunchTaskHandler.handleGameFinish(false, this@MainTVActivity, resultCode, data)
        }
    }

    private fun ensureLegacyStoragePermissionsIfNeeded() {
        // NeoBandit: only Android 10 and older read a ROMs folder with the storage permission; newer
        // TVs without a folder picker use the app's own folder, which needs no permission.
        if (TVHelper.isSAFSupported(this) || Build.VERSION.SDK_INT > Build.VERSION_CODES.Q || hasLegacyPermissions()) {
            return
        }

        val requestPermission = ActivityResultContracts.RequestPermission()
        val requestPermissionLauncher =
            registerForActivityResult(requestPermission) { isGranted ->
                // The app stays open: games in its own folder still work.
                if (!isGranted) displayToast(R.string.storage_permission_denied)
            }
        requestPermissionLauncher.launch(Manifest.permission.READ_EXTERNAL_STORAGE)
    }

    private fun hasLegacyPermissions(): Boolean {
        val result = ContextCompat.checkSelfPermission(this, Manifest.permission.READ_EXTERNAL_STORAGE)
        return result == PackageManager.PERMISSION_GRANTED
    }

    @dagger.Module
    abstract class Module {
        @dagger.Module
        companion object {
            @Provides
            @PerActivity
            @JvmStatic
            fun settingsInteractor(
                activity: MainTVActivity,
                directoriesManager: DirectoriesManager,
                retrogradeDb: RetrogradeDatabase,
                customCoverManager: CustomCoverManager,
            ) = SettingsInteractor(activity, directoriesManager, retrogradeDb, customCoverManager)

            @Provides
            @PerActivity
            @JvmStatic
            fun gameInteractor(
                activity: MainTVActivity,
                retrogradeDb: RetrogradeDatabase,
                shortcutsGenerator: ShortcutsGenerator,
                gameLauncher: GameLauncher,
                customCoverManager: CustomCoverManager,
            ) = GameInteractor(activity, retrogradeDb, true, shortcutsGenerator, gameLauncher, customCoverManager)
        }
    }
}
