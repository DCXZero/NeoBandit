package com.swordfish.lemuroid.app.shared.library

import android.content.Context
import androidx.work.Constraints
import androidx.work.ExistingWorkPolicy
import androidx.work.NetworkType
import androidx.work.OneTimeWorkRequest
import androidx.work.OneTimeWorkRequestBuilder
import androidx.work.WorkManager
import androidx.work.workDataOf
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper

object LibraryIndexScheduler {
    val CORE_UPDATE_WORK_ID: String = CoreUpdateWork::class.java.simpleName
    val LIBRARY_INDEX_WORK_ID: String = LibraryIndexWork::class.java.simpleName

    fun scheduleLibrarySync(applicationContext: Context) {
        // Lemuroid-S: waits for the first-launch setup's Data saver card (see DownloadSettings).
        if (DownloadSettings.isChoicePending(applicationContext)) {
            DownloadSettings.deferScan(applicationContext)
            return
        }
        WorkManager
            .getInstance(applicationContext)
            .beginUniqueWork(
                LIBRARY_INDEX_WORK_ID,
                ExistingWorkPolicy.APPEND_OR_REPLACE,
                OneTimeWorkRequestBuilder<LibraryIndexWork>().build(),
            ).enqueue()
    }

    fun scheduleCoreUpdate(applicationContext: Context) {
        if (DownloadSettings.isChoicePending(applicationContext)) return
        WorkManager
            .getInstance(applicationContext)
            .beginUniqueWork(
                CORE_UPDATE_WORK_ID,
                // One queued update is enough; asked-for cores are kept in PendingCoreRequests.
                ExistingWorkPolicy.KEEP,
                coreWorkRequest(applicationContext, null, DownloadSettings.wifiOnly(applicationContext)),
            ).enqueue()
    }

    /** Lemuroid-S: downloads [cores] now, or once on Wi-Fi when [wifiOnly]. */
    fun scheduleCoreDownload(
        applicationContext: Context,
        cores: List<CoreID>,
        wifiOnly: Boolean,
    ) {
        // Kept until installed, so a request replaced below (or a failed one) isn't forgotten.
        PendingCoreRequests.add(applicationContext, cores)
        if (wifiOnly) {
            WorkManager
                .getInstance(applicationContext)
                .beginUniqueWork(
                    CORE_UPDATE_WORK_ID,
                    ExistingWorkPolicy.APPEND_OR_REPLACE,
                    coreWorkRequest(applicationContext, cores, true),
                ).enqueue()
            return
        }
        // Asked for on any connection: it must not wait behind downloads waiting for Wi-Fi. It
        // replaces them and the automatic core update is queued again after it.
        WorkManager
            .getInstance(applicationContext)
            .beginUniqueWork(
                CORE_UPDATE_WORK_ID,
                ExistingWorkPolicy.REPLACE,
                coreWorkRequest(applicationContext, cores, false),
            ).then(coreWorkRequest(applicationContext, null, DownloadSettings.wifiOnly(applicationContext)))
            .enqueue()
    }

    private fun coreWorkRequest(
        applicationContext: Context,
        cores: List<CoreID>?,
        wifiOnly: Boolean,
    ): OneTimeWorkRequest {
        val builder =
            OneTimeWorkRequestBuilder<CoreUpdateWork>()
                .setConstraints(networkConstraints(wifiOnly))
        if (cores != null) {
            builder.setInputData(workDataOf(CoreUpdateWork.KEY_CORES to cores.map { it.name }.toTypedArray()))
        }
        if (wifiOnly) builder.addTag(DownloadSettings.WAITS_FOR_WIFI_TAG)
        return builder.build()
    }

    fun networkConstraints(wifiOnly: Boolean): Constraints =
        Constraints
            .Builder()
            .setRequiredNetworkType(if (wifiOnly) NetworkType.UNMETERED else NetworkType.CONNECTED)
            .build()

    /** Cores the user asked for that aren't installed yet. */
    object PendingCoreRequests {
        private const val PREF_KEY = "pending_core_requests"

        private fun prefs(context: Context) = SharedPreferencesHelper.getSharedPreferences(context)

        fun get(context: Context): List<CoreID> =
            prefs(context)
                .getStringSet(PREF_KEY, emptySet())
                .orEmpty()
                .mapNotNull { name -> runCatching { CoreID.valueOf(name) }.getOrNull() }

        @Synchronized
        fun add(
            context: Context,
            cores: List<CoreID>,
        ) = update(context) { it + cores.map(CoreID::name) }

        @Synchronized
        fun remove(
            context: Context,
            cores: Collection<CoreID>,
        ) = update(context) { it - cores.map(CoreID::name).toSet() }

        private fun update(
            context: Context,
            change: (Set<String>) -> Set<String>,
        ) {
            val current = prefs(context).getStringSet(PREF_KEY, emptySet()).orEmpty().toSet()
            prefs(context).edit().putStringSet(PREF_KEY, change(current)).apply()
        }
    }

    fun cancelLibrarySync(applicationContext: Context) {
        WorkManager.getInstance(applicationContext).cancelUniqueWork(LIBRARY_INDEX_WORK_ID)
    }

    fun cancelCoreUpdate(applicationContext: Context) {
        WorkManager.getInstance(applicationContext).cancelUniqueWork(CORE_UPDATE_WORK_ID)
    }
}
