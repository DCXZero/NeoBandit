package com.swordfish.lemuroid.app.shared.library

import android.content.Context
import android.net.ConnectivityManager
import androidx.core.content.edit
import com.swordfish.lemuroid.app.shared.cheats.CheatsDownloadWork
import com.swordfish.lemuroid.app.shared.covers.CoverStore
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper

/**
 * NeoBandit: "Data saver" (on by default). Cores downloaded after a scan
 * or at start-up, and covers fetched as games appear on screen, then wait for Wi-Fi. Cheat files
 * are tiny and never wait. What the user
 * asks for directly (starting a game, "Download cores and covers") is not held back.
 */
object DownloadSettings {
    const val PREF_WIFI_ONLY = "downloads_wifi_only"
    const val DEFAULT_WIFI_ONLY = true

    /** Tag of downloads waiting for Wi-Fi: they don't count as running operations meanwhile. */
    const val WAITS_FOR_WIFI_TAG = "lemuroid_waits_for_wifi"

    /** Set when the first-launch setup's Data saver was answered. */
    private const val PREF_CHOSEN = "downloads_wifi_only_chosen"

    /** While the setup's Data saver is waiting for an answer, nothing is downloaded. */
    private const val PREF_CHOICE_PENDING = "downloads_wifi_only_choice_pending"

    private fun preferences(context: Context) = SharedPreferencesHelper.getSharedPreferences(context.applicationContext)

    private fun isChosen(context: Context): Boolean = preferences(context).getBoolean(PREF_CHOSEN, false)

    fun isChoicePending(context: Context): Boolean = preferences(context).getBoolean(PREF_CHOICE_PENDING, false)

    /** The first-launch setup asks about Data saver: hold downloads until it's answered. */
    fun holdUntilChosen(context: Context) {
        if (!isChosen(context)) preferences(context).edit { putBoolean(PREF_CHOICE_PENDING, true) }
    }

    /** The setup's answer: saves it and starts what was held back. */
    fun choose(
        context: Context,
        wifiOnly: Boolean,
    ) {
        preferences(context).edit {
            putBoolean(PREF_WIFI_ONLY, wifiOnly)
            putBoolean(PREF_CHOSEN, true)
            putBoolean(PREF_CHOICE_PENDING, false)
        }
        val appContext = context.applicationContext
        // Those of the games found meanwhile.
        CheatsDownloadWork.startFbneoAfterScan(appContext)
        LibraryIndexScheduler.cancelCoreUpdate(appContext)
        LibraryIndexScheduler.scheduleCoreUpdate(appContext)
        // Artwork shown meanwhile is looked up again, now that it may be downloaded.
        CoverStore.get(appContext).forgetMainFolderListings()
    }

    fun wifiOnly(context: Context): Boolean =
        SharedPreferencesHelper
            .getSharedPreferences(context.applicationContext)
            .getBoolean(PREF_WIFI_ONLY, DEFAULT_WIFI_ONLY)

    /** Data saver is on and the phone is on mobile (metered) data. */
    fun savingMobileData(context: Context): Boolean {
        if (!wifiOnly(context)) return false
        val connectivity = context.applicationContext.getSystemService(ConnectivityManager::class.java)
        return connectivity == null || connectivity.isActiveNetworkMetered
    }

    /** Whether automatic downloads may run now. */
    fun automaticDownloadsAllowed(context: Context): Boolean {
        if (isChoicePending(context)) return false
        if (!wifiOnly(context)) return true
        val connectivity = context.applicationContext.getSystemService(ConnectivityManager::class.java)
        return connectivity != null && !connectivity.isActiveNetworkMetered
    }
}
