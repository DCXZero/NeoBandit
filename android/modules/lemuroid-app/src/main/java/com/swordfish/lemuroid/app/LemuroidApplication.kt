package com.swordfish.lemuroid.app

import android.annotation.SuppressLint
import android.app.Activity
import android.content.Context
import androidx.startup.AppInitializer
import androidx.work.ListenableWorker
import coil.ImageLoader
import coil.ImageLoaderFactory
import com.google.android.material.color.DynamicColors
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.shared.covers.CoverUtils
import com.swordfish.lemuroid.app.shared.showDialogOver
import com.swordfish.lemuroid.app.shared.startup.GameProcessInitializer
import com.swordfish.lemuroid.app.shared.startup.MainProcessInitializer
import com.swordfish.lemuroid.app.shared.storage.LemuroidDocumentsProvider
import com.swordfish.lemuroid.app.utils.android.isMainProcess
import com.swordfish.lemuroid.common.coroutines.safeLaunch
import com.swordfish.lemuroid.ext.feature.context.ContextHandler
import com.swordfish.lemuroid.lib.android.AppDialog
import com.swordfish.lemuroid.lib.android.AppDialogs
import com.swordfish.lemuroid.lib.injection.HasWorkerInjector
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import dagger.android.AndroidInjector
import dagger.android.DispatchingAndroidInjector
import dagger.android.support.DaggerApplication
import kotlinx.coroutines.DelicateCoroutinesApi
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.GlobalScope
import javax.inject.Inject

class LemuroidApplication :
    DaggerApplication(),
    HasWorkerInjector,
    ImageLoaderFactory,
    AppDialogs {
    @Inject
    lateinit var workerInjector: DispatchingAndroidInjector<ListenableWorker>

    @Inject
    lateinit var retrogradeDb: dagger.Lazy<RetrogradeDatabase>

    override fun showDialog(
        activity: Activity,
        dialog: AppDialog,
    ) = showDialogOver(activity, dialog)

    @SuppressLint("CheckResult")
    override fun onCreate() {
        super.onCreate()

        val initializeComponent =
            if (isMainProcess()) {
                MainProcessInitializer::class.java
            } else {
                GameProcessInitializer::class.java
            }

        AppInitializer.getInstance(this).initializeComponent(initializeComponent)

        if (isMainProcess()) {
            // NeoBandit: the screen in front is known from the start (e.g. for Google Play's
            // confirmation of a large core download, which can start before any game is played).
            com.swordfish.lemuroid.app.shared.game.GameLaunchHosts
                .register(this)
            removeHiddenSystemsGames()
        }
        // NeoBandit: the main process runs the file manager entry and clears its own folder cache.
        if (!isMainProcess()) LemuroidDocumentsProvider.watchFolderChanges(this)

        DynamicColors.applyToActivitiesIfAvailable(this)
    }

    /** NeoBandit: games of systems hidden in this version leave the library (once shown again, a rescan brings them back). */
    @OptIn(DelicateCoroutinesApi::class)
    private fun removeHiddenSystemsGames() {
        GlobalScope.safeLaunch(Dispatchers.IO) {
            retrogradeDb.get().gameDao().deleteBySystems(GameSystem.HIDDEN_SYSTEMS.map { it.dbname })
        }
    }

    override fun attachBaseContext(base: Context) {
        super.attachBaseContext(base)
        ContextHandler.attachBaseContext(base)
    }

    override fun applicationInjector(): AndroidInjector<out DaggerApplication> =
        DaggerLemuroidApplicationComponent.builder().create(this)

    override fun workerInjector(): AndroidInjector<ListenableWorker> = workerInjector

    override fun newImageLoader(): ImageLoader = CoverUtils.buildImageLoader(applicationContext)
}
