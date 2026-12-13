package com.swordfish.lemuroid.app.shared.cheats

import android.content.Context
import androidx.work.CoroutineWorker
import androidx.work.ExistingWorkPolicy
import androidx.work.OneTimeWorkRequestBuilder
import androidx.work.WorkManager
import androidx.work.WorkerParameters
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.shared.NotificationsManager
import com.swordfish.lemuroid.app.shared.library.DownloadSettings
import com.swordfish.lemuroid.app.shared.library.LibraryIndexScheduler
import com.swordfish.lemuroid.app.utils.android.createSyncForegroundInfo
import com.swordfish.lemuroid.lib.injection.AndroidWorkerInjection
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import com.swordfish.lemuroid.lib.storage.LowStorage
import dagger.Binds
import dagger.android.AndroidInjector
import dagger.multibindings.ClassKey
import dagger.multibindings.IntoMap
import timber.log.Timber
import javax.inject.Inject

/**
 * Lemuroid-S: downloads the cheat files of the games in the library that have cheats in libretro's
 * database (FBNeo games: FBNeo's cheat files) and don't have them on the device yet (from
 * "Download resources"). Only the library's
 * games: the whole database is about 40 MB, mostly for games the user doesn't have.
 */
class CheatsDownloadWork(
    context: Context,
    workerParams: WorkerParameters,
) : CoroutineWorker(context, workerParams) {
    @Inject
    lateinit var retrogradeDatabase: RetrogradeDatabase

    override suspend fun doWork(): Result {
        AndroidWorkerInjection.inject(this)

        val notifications = NotificationsManager(applicationContext)
        setForegroundAsync(
            createSyncForegroundInfo(
                NotificationsManager.CHEATS_DOWNLOAD_NOTIFICATION_ID,
                notifications.cheatsDownloadNotification(),
            ),
        )

        val store = CheatStore(applicationContext)
        var downloaded = 0
        var noStorage = false
        runCatching {
            for (game in retrogradeDatabase.gameDao().selectAll()) {
                if (isStopped) break
                // Lemuroid-S: stop once the storage is full, and say so.
                if (LowStorage.isLow(applicationContext)) {
                    noStorage = true
                    break
                }
                // Lemuroid-S: FBNeo games get FBNeo's own cheat file (the core reads it as the game loads).
                val got =
                    if (FbneoCheats.supports(game)) {
                        FbneoCheats.downloadIfMissing(applicationContext, game, ignoreMissingMarker = true)
                    } else {
                        store.downloadIfMissing(game)
                    }
                if (got) downloaded++
            }
        }.onFailure {
            noStorage = noStorage || LowStorage.isCause(it)
            Timber.e(it, "Cheats download failed")
        }

        // Stopped (e.g. Wi-Fi lost with Data saver on): carry on later, without a result yet.
        if (isStopped) return Result.retry()

        notifications.showResult(
            NotificationsManager.CHEATS_DOWNLOAD_RESULT_NOTIFICATION_ID,
            applicationContext.getString(R.string.cheats_download_result_title),
            applicationContext.getString(R.string.cheats_download_result, downloaded) +
                if (noStorage) "\n" + applicationContext.getString(R.string.storage_full_cheats) else "",
        )
        return Result.success()
    }

    @dagger.Module(subcomponents = [Subcomponent::class])
    abstract class Module {
        @Binds
        @IntoMap
        @ClassKey(CheatsDownloadWork::class)
        abstract fun bindMyWorkerFactory(builder: Subcomponent.Builder): AndroidInjector.Factory<*>
    }

    @dagger.Subcomponent
    interface Subcomponent : AndroidInjector<CheatsDownloadWork> {
        @dagger.Subcomponent.Builder
        abstract class Builder : AndroidInjector.Builder<CheatsDownloadWork>()
    }

    companion object {
        val UNIQUE_WORK_ID: String = CheatsDownloadWork::class.java.simpleName

        fun start(
            context: Context,
            wifiOnly: Boolean,
        ) {
            val request =
                OneTimeWorkRequestBuilder<CheatsDownloadWork>()
                    .setConstraints(LibraryIndexScheduler.networkConstraints(wifiOnly))
            if (wifiOnly) request.addTag(DownloadSettings.WAITS_FOR_WIFI_TAG)
            WorkManager.getInstance(context.applicationContext).enqueueUniqueWork(
                UNIQUE_WORK_ID,
                ExistingWorkPolicy.REPLACE,
                request.build(),
            )
        }
    }
}
