package com.swordfish.lemuroid.app.shared.cheats

import android.content.Context
import androidx.work.CoroutineWorker
import androidx.work.ExistingWorkPolicy
import androidx.work.OneTimeWorkRequestBuilder
import androidx.work.WorkManager
import androidx.work.WorkerParameters
import androidx.work.workDataOf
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
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import timber.log.Timber
import javax.inject.Inject

/**
 * NeoBandit: downloads the cheat files of the games in the library that have cheats in libretro's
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

    // Downloads and file writes block: run them on the IO threads, not the CPU ones.
    override suspend fun doWork(): Result =
        withContext(Dispatchers.IO) {
            AndroidWorkerInjection.inject(this@CheatsDownloadWork)
            if (inputData.getBoolean(KEY_FBNEO_AFTER_SCAN, false)) return@withContext fbneoAfterScan()
            WorkReport(
                this@CheatsDownloadWork,
                Operation.CHEATS_DOWNLOAD,
                NotificationsManager.CHEATS_DOWNLOAD_NOTIFICATION_ID,
                NotificationsManager::cheatsDownloadNotification,
            ).during(::download)
        }

    private suspend fun download(report: WorkReport): Result {
        val notifications = NotificationsManager(applicationContext)

        val store = CheatStore(applicationContext)
        var downloaded = 0
        var noStorage = false
        runCatching {
            val (fbneoGames, otherGames) =
                retrogradeDatabase.gameDao().selectAll().partition {
                    FbneoCheats.supports(
                        it,
                    )
                }
            // FBNeo games get FBNeo's own cheat files (the core reads them as the game loads).
            val missing = fbneoGames.filter { !FbneoCheats.isDownloaded(applicationContext, it) }
            val all = otherGames.size + missing.size
            for ((index, game) in otherGames.withIndex()) {
                report.tell(index, all)
                if (isStopped) break
                // NeoBandit: stop once the storage is full, and say so.
                if (LowStorage.isLow(applicationContext)) {
                    noStorage = true
                    break
                }
                if (store.downloadIfMissing(game)) downloaded++
            }
            // Many at once come from FBNeo's whole collection, downloaded once.
            val tellFbneo = { index: Int -> report.tell(otherGames.size + index, all) }
            val fromArchive =
                if (!isStopped && !noStorage && missing.size >= FbneoCheats.ARCHIVE_THRESHOLD) {
                    FbneoCheats.downloadFromArchive(applicationContext, missing, tellFbneo)
                } else {
                    null
                }
            if (fromArchive != null) {
                downloaded += fromArchive
            } else {
                for ((index, game) in missing.withIndex()) {
                    tellFbneo(index)
                    if (isStopped || noStorage) break
                    if (LowStorage.isLow(applicationContext)) {
                        noStorage = true
                        break
                    }
                    if (FbneoCheats.downloadIfMissing(applicationContext, game, explicit = true)) downloaded++
                }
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
            problem = noStorage,
        )
        return Result.success()
    }

    /**
     * After a library scan: the cheat files of FBNeo games that don't have one yet, quietly (about
     * 10 KB each), so their cheats are there from the first launch.
     */
    private suspend fun fbneoAfterScan(): Result {
        runCatching {
            val missing =
                retrogradeDatabase.gameDao().selectAll().filter {
                    FbneoCheats.supports(it) && !FbneoCheats.isDownloaded(applicationContext, it)
                }
            // Many at once (a new romset folder): FBNeo's whole collection, like Download resources.
            val fromArchive =
                if (missing.size >= FbneoCheats.ARCHIVE_THRESHOLD && !LowStorage.isLow(applicationContext)) {
                    FbneoCheats.downloadFromArchive(applicationContext, missing) {}
                } else {
                    null
                }
            if (fromArchive == null) {
                for (game in missing) {
                    if (isStopped || LowStorage.isLow(applicationContext)) break
                    FbneoCheats.downloadIfMissing(applicationContext, game)
                }
            }
        }.onFailure { Timber.w(it, "FBNeo cheats download after scan failed") }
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
        private val FBNEO_AFTER_SCAN_WORK_ID: String = UNIQUE_WORK_ID + "FbneoAfterScan"
        private const val KEY_FBNEO_AFTER_SCAN = "fbneo_after_scan"

        /** After a library scan: FBNeo games' cheat files, quietly (they're tiny, never waiting for Wi-Fi). */
        fun startFbneoAfterScan(context: Context) {
            val request =
                OneTimeWorkRequestBuilder<CheatsDownloadWork>()
                    .setConstraints(LibraryIndexScheduler.networkConstraints(wifiOnly = false))
                    .setInputData(workDataOf(KEY_FBNEO_AFTER_SCAN to true))
                    .build()
            WorkManager.getInstance(context.applicationContext).enqueueUniqueWork(
                FBNEO_AFTER_SCAN_WORK_ID,
                ExistingWorkPolicy.REPLACE,
                request,
            )
        }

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
