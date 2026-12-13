package com.swordfish.lemuroid.app.shared.library

import android.content.Context
import android.os.Handler
import android.os.Looper
import android.widget.Toast
import androidx.work.CoroutineWorker
import androidx.work.WorkerParameters
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.shared.NotificationsManager
import com.swordfish.lemuroid.app.shared.cheats.CheatsDownloadWork
import com.swordfish.lemuroid.app.shared.settings.RomsFolder
import com.swordfish.lemuroid.app.utils.android.createSyncForegroundInfo
import com.swordfish.lemuroid.lib.injection.AndroidWorkerInjection
import com.swordfish.lemuroid.lib.library.LemuroidLibrary
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import com.swordfish.lemuroid.lib.saves.StatesManager
import com.swordfish.lemuroid.lib.saves.StatesPreviewManager
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import com.swordfish.lemuroid.lib.storage.MainFolder
import dagger.Binds
import dagger.android.AndroidInjector
import dagger.multibindings.ClassKey
import dagger.multibindings.IntoMap
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import timber.log.Timber
import javax.inject.Inject

class LibraryIndexWork(
    context: Context,
    workerParams: WorkerParameters,
) : CoroutineWorker(context, workerParams) {
    @Inject
    lateinit var lemuroidLibrary: LemuroidLibrary

    @Inject
    lateinit var retrogradeDatabase: RetrogradeDatabase

    @Inject
    lateinit var statesManager: StatesManager

    private suspend fun removeUnusedPreviews() {
        runCatching {
            val games = retrogradeDatabase.gameDao().selectAll()
            StatesPreviewManager(DirectoriesManager(applicationContext)).removeUnused(games, statesManager)
        }.onFailure { Timber.w(it, "State previews cleanup failed") }
    }

    override suspend fun doWork(): Result {
        AndroidWorkerInjection.inject(this)

        val notificationsManager = NotificationsManager(applicationContext)

        val foregroundInfo =
            createSyncForegroundInfo(
                NotificationsManager.LIBRARY_INDEXING_NOTIFICATION_ID,
                notificationsManager.libraryIndexingNotification(),
            )

        setForegroundAsync(foregroundInfo)

        val gamesBefore = runCatching { retrogradeDatabase.gameDao().count() }.getOrDefault(0)
        val result =
            withContext(Dispatchers.IO) {
                // Lemuroid-S: keeps the Lemuroid-S and ROMs folders out of Gallery (folders chosen before 1.1.3 too).
                // Housekeeping that fails doesn't stop the scan.
                runCatching { MainFolder(applicationContext).ensureNoMedia() }
                runCatching { RomsFolder.ensureNoMedia(applicationContext) }
                runCatching { RomsFolder.createMissingSystemFolders(applicationContext) }
                runCatching { StatesPreviewManager(DirectoriesManager(applicationContext)).shrinkOldPreviews() }
                kotlin.runCatching { lemuroidLibrary.indexLibrary() }.also {
                    // Lemuroid-S: after a complete scan only, so the library is up to date.
                    if (it.isSuccess) removeUnusedPreviews()
                }
            }
        if (result.isSuccess) {
            // Lemuroid-S: FBNeo reads a game's cheats only as it loads: get them before the first launch.
            if (!DownloadSettings.isChoicePending(applicationContext)) {
                CheatsDownloadWork.startFbneoAfterScan(applicationContext)
            }
            val gamesAfter = runCatching { retrogradeDatabase.gameDao().count() }.getOrDefault(0)
            notificationsManager.showResult(
                NotificationsManager.LIBRARY_RESULT_NOTIFICATION_ID,
                applicationContext.getString(R.string.library_result_title),
                applicationContext.getString(
                    R.string.library_result_message,
                    gamesAfter,
                    maxOf(gamesAfter - gamesBefore, 0),
                ),
            )
        }

        result.exceptionOrNull()?.let {
            Timber.e(it, "Library indexing work terminated with an exception")
            // Lemuroid-S: say why, so a failed scan isn't silent.
            val message = "${it.javaClass.simpleName}: ${it.message}"
            notificationsManager.showResult(
                NotificationsManager.LIBRARY_RESULT_NOTIFICATION_ID,
                applicationContext.getString(R.string.library_failed_title),
                message,
            )
            Handler(Looper.getMainLooper()).post {
                Toast
                    .makeText(
                        applicationContext,
                        applicationContext.getString(R.string.library_failed_title) + "\n" + message,
                        Toast.LENGTH_LONG,
                    ).show()
            }
        }

        LibraryIndexScheduler.scheduleCoreUpdate(applicationContext)

        return Result.success()
    }

    @dagger.Module(subcomponents = [Subcomponent::class])
    abstract class Module {
        @Binds
        @IntoMap
        @ClassKey(LibraryIndexWork::class)
        abstract fun bindMyWorkerFactory(builder: Subcomponent.Builder): AndroidInjector.Factory<*>
    }

    @dagger.Subcomponent
    interface Subcomponent : AndroidInjector<LibraryIndexWork> {
        @dagger.Subcomponent.Builder
        abstract class Builder : AndroidInjector.Builder<LibraryIndexWork>()
    }
}
