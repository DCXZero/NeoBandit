package com.swordfish.lemuroid.app.tv.setup

import android.content.Context
import android.content.Intent
import android.os.Bundle
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.res.stringResource
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.main.AppFolderScreen
import com.swordfish.lemuroid.app.mobile.feature.main.FirstLaunchSetup
import com.swordfish.lemuroid.app.mobile.feature.main.FirstLaunchSetupScreen
import com.swordfish.lemuroid.app.mobile.feature.main.SetupLibrary
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.AppNightMode
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.AppTheme
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.THEME_SYSTEM
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.rememberStringPreference
import com.swordfish.lemuroid.app.shared.library.DownloadSettings
import com.swordfish.lemuroid.app.shared.notices.NoticeLayer
import com.swordfish.lemuroid.lib.android.RetrogradeComponentActivity
import com.swordfish.lemuroid.lib.bios.BiosCheck
import com.swordfish.lemuroid.lib.bios.BiosManager
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import javax.inject.Inject

/**
 * NeoBandit: the first-launch setup on Android TV / Google TV, and by itself its page for TVs where no folder can
 * be chosen (Android 11 or newer without a folder picker): games are copied into the app's own folder.
 */
class TVSetupActivity : RetrogradeComponentActivity() {
    @Inject
    lateinit var biosManager: BiosManager

    @Inject
    lateinit var retrogradeDb: RetrogradeDatabase

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val appFolderOnly = intent.getBooleanExtra(EXTRA_APP_FOLDER_INFO, false)
        setContent {
            // Leaving the setup early with Back: the downloads waiting for the Data saver answer go ahead with
            // the default one instead of staying on hold.
            val leaveEarly = {
                if (DownloadSettings.isChoicePending(applicationContext)) {
                    DownloadSettings.choose(applicationContext, DownloadSettings.wifiOnly(applicationContext))
                }
                done()
            }
            BackHandler(onBack = leaveEarly)
            val themeChoice by rememberStringPreference(stringResource(R.string.pref_key_theme), THEME_SYSTEM)
            LaunchedEffect(themeChoice) { AppNightMode.apply(this@TVSetupActivity) }
            AppTheme {
                if (!appFolderOnly) {
                    val library =
                        remember {
                            val games = retrogradeDb.gameDao()
                            SetupLibrary(games, BiosCheck(applicationContext, biosManager, games))
                        }
                    FirstLaunchSetupScreen(library, onDone = { done() }, onBack = leaveEarly)
                } else {
                    AppFolderScreen(onDone = { done() })
                }
                NoticeLayer()
            }
        }
    }

    private fun done() {
        FirstLaunchSetup.finish(applicationContext)
        finish()
    }

    companion object {
        private const val EXTRA_APP_FOLDER_INFO = "EXTRA_APP_FOLDER_INFO"

        /**
         * First launch: the setup. [review]: opened again from Settings, every step
         * shows (done or not), so the NeoBandit or ROMs folder can be changed.
         */
        fun start(
            context: Context,
            review: Boolean = false,
        ) {
            if (review) FirstLaunchSetup.show()
            context.startActivity(Intent(context, TVSetupActivity::class.java))
        }

        /** "Choose ROMs folder" on a TV without a folder picker: where to copy the games. */
        fun showAppFolder(context: Context) {
            context.startActivity(
                Intent(context, TVSetupActivity::class.java).putExtra(EXTRA_APP_FOLDER_INFO, true),
            )
        }
    }
}
