package com.swordfish.lemuroid.app.shared.covers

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
import com.swordfish.lemuroid.app.shared.library.PendingOperationsMonitor.Operation
import com.swordfish.lemuroid.app.shared.library.WorkReport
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
 * NeoBandit: downloads the artwork (game cover, screenshot and title screen) of every game in the
 * library that doesn't have it yet (from
 * "Download cores and covers"), instead of waiting for each game to show up on screen.
 */
class CoversDownloadWork(
    context: Context,
    workerParams: WorkerParameters,
) : CoroutineWorker(context, workerParams) {
    @Inject
    lateinit var retrogradeDatabase: RetrogradeDatabase

    override suspend fun doWork(): Result {
        AndroidWorkerInjection.inject(this)
        return WorkReport(
            this,
            Operation.COVERS_DOWNLOAD,
            NotificationsManager.COVERS_DOWNLOAD_NOTIFICATION_ID,
            NotificationsManager::coversDownloadNotification,
        ).during(::download)
    }

    private suspend fun download(report: WorkReport): Result {
        val notifications = NotificationsManager(applicationContext)
        val coverStore = CoverStore.get(applicationContext)
        var downloaded = 0
        var noStorage = false
        runCatching {
            val games = retrogradeDatabase.gameDao().selectAll()
            for ((index, game) in games.withIndex()) {
                report.tell(index, games.size)
                if (isStopped) break
                // NeoBandit: stop once the storage is full, and say so.
                if (LowStorage.isLow(applicationContext)) {
                    noStorage = true
                    break
                }
                if (game.customCoverUri != null) continue
                val target = CoverUrls.target(applicationContext, game) ?: continue
                // Every artwork type, so switching between them later needs no download.
                for (type in ArtworkType.entries) {
                    if (isStopped) break
                    val resolved = coverStore.resolve(target.copy(artworkType = type), userRequested = true)
                    if (resolved?.downloaded == true) downloaded++
                }
            }
        }.onFailure {
            noStorage = noStorage || LowStorage.isCause(it)
            Timber.e(it, "Covers download failed")
        }

        // Stopped (e.g. Wi-Fi lost with Data saver on): carry on later, without a result yet.
        if (isStopped) return Result.retry()

        // Shown game artwork looks again, now that it's on the device.
        coverStore.forgetMainFolderListings()
        notifications.showResult(
            NotificationsManager.COVERS_DOWNLOAD_RESULT_NOTIFICATION_ID,
            applicationContext.getString(R.string.covers_download_result_title),
            applicationContext.getString(R.string.covers_download_result, downloaded) +
                if (noStorage) "\n" + applicationContext.getString(R.string.storage_full_covers) else "",
            problem = noStorage,
        )
        return Result.success()
    }

    @dagger.Module(subcomponents = [Subcomponent::class])
    abstract class Module {
        @Binds
        @IntoMap
        @ClassKey(CoversDownloadWork::class)
        abstract fun bindMyWorkerFactory(builder: Subcomponent.Builder): AndroidInjector.Factory<*>
    }

    @dagger.Subcomponent
    interface Subcomponent : AndroidInjector<CoversDownloadWork> {
        @dagger.Subcomponent.Builder
        abstract class Builder : AndroidInjector.Builder<CoversDownloadWork>()
    }

    companion object {
        val UNIQUE_WORK_ID: String = CoversDownloadWork::class.java.simpleName

        fun start(
            context: Context,
            wifiOnly: Boolean,
        ) {
            val request =
                OneTimeWorkRequestBuilder<CoversDownloadWork>()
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
