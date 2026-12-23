package com.swordfish.lemuroid.app.shared.startup

import android.content.Context
import androidx.startup.Initializer
import androidx.work.WorkManagerInitializer
import com.swordfish.lemuroid.app.shared.library.DownloadSettings
import com.swordfish.lemuroid.app.shared.library.LibraryIndexScheduler
import com.swordfish.lemuroid.app.shared.saves.SavesMoveWork
import com.swordfish.lemuroid.app.shared.savesync.SaveSyncWork
import com.swordfish.lemuroid.lib.core.CoresRelease
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import timber.log.Timber

internal const val PREF_CORES_CHECKED = "cores_checked_version"

class MainProcessInitializer : Initializer<Unit> {
    override fun create(context: Context) {
        Timber.i("Requested initialization of main process tasks")
        SaveSyncWork.enqueueAutoWork(context, 0)
        checkCoresAfterUpdate(context)
        SavesMoveWork.enqueue(context)
    }

    /**
     * NeoBandit: each app version uses its own cores snapshot (CoresRelease.VERSION), so cores only
     * need checking when the app is updated to a new snapshot; library scans check them too. It used
     * to run on every start.
     */
    private fun checkCoresAfterUpdate(context: Context) {
        val preferences = SharedPreferencesHelper.getSharedPreferences(context)
        if (preferences.getString(PREF_CORES_CHECKED, null) == CoresRelease.VERSION) return
        if (DownloadSettings.isChoicePending(context)) return
        LibraryIndexScheduler.scheduleCoreUpdate(context)
        preferences.edit().putString(PREF_CORES_CHECKED, CoresRelease.VERSION).apply()
    }

    override fun dependencies(): List<Class<out Initializer<*>>> =
        listOf(WorkManagerInitializer::class.java, DebugInitializer::class.java)
}
