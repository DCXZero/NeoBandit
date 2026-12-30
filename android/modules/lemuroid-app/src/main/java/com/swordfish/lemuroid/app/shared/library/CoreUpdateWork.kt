package com.swordfish.lemuroid.app.shared.library

import android.content.Context
import androidx.work.CoroutineWorker
import androidx.work.WorkerParameters
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.shared.NotificationsManager
import com.swordfish.lemuroid.app.shared.library.PendingOperationsMonitor.Operation
import com.swordfish.lemuroid.app.shared.startup.PREF_CORES_CHECKED
import com.swordfish.lemuroid.lib.core.CoreUpdater
import com.swordfish.lemuroid.lib.core.CoresSelection
import com.swordfish.lemuroid.lib.injection.AndroidWorkerInjection
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.lemuroid.lib.storage.LowStorage
import dagger.Binds
import dagger.android.AndroidInjector
import dagger.multibindings.ClassKey
import dagger.multibindings.IntoMap
import kotlinx.coroutines.flow.asFlow
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.flow.toList
import timber.log.Timber
import javax.inject.Inject

class CoreUpdateWork(
    context: Context,
    workerParams: WorkerParameters,
) : CoroutineWorker(context, workerParams) {
    @Inject
    lateinit var retrogradeDatabase: RetrogradeDatabase

    @Inject
    lateinit var coreUpdater: CoreUpdater

    @Inject
    lateinit var coresSelection: CoresSelection

    override suspend fun doWork(): Result {
        AndroidWorkerInjection.inject(this)
        return WorkReport(
            this,
            Operation.CORE_UPDATE,
            NotificationsManager.CORE_INSTALL_NOTIFICATION_ID,
            NotificationsManager::installingCoresNotification,
        ).during(::update)
    }

    private suspend fun update(report: WorkReport): Result {
        Timber.i("Starting core update/install work")

        val notificationsManager = NotificationsManager(applicationContext)

        var cores: List<CoreID> = emptyList()
        var error: Throwable? = null
        try {
            // NeoBandit: "Download cores and covers" asks for specific cores.
            val requested =
                inputData
                    .getStringArray(KEY_CORES)
                    ?.mapNotNull { name -> runCatching { CoreID.valueOf(name) }.getOrNull() }
            // Requests replaced by a newer one, or that failed earlier, are included again.
            val pending = LibraryIndexScheduler.PendingCoreRequests.get(applicationContext)
            val library =
                if (requested != null) {
                    emptyList()
                } else {
                    retrogradeDatabase
                        .gameDao()
                        .selectSystems()
                        .asFlow()
                        .map { GameSystem.findById(it) }
                        .map { coresSelection.getCoreConfigForSystem(it) }
                        .map { it.coreID }
                        .toList()
                }
            cores = (library + requested.orEmpty() + pending).distinct()

            coreUpdater.downloadCores(applicationContext, cores) { done, all ->
                report.tell(WorkProgress.Progress(done, all, bytes = true))
            }
        } catch (e: Throwable) {
            error = e
            Timber.e(e, "Core update work failed with exception: ${e.message}")
            // NeoBandit: the cores are checked again at the next start.
            runCatching {
                SharedPreferencesHelper
                    .getSharedPreferences(applicationContext)
                    .edit()
                    .remove(PREF_CORES_CHECKED)
                    .apply()
            }
        }

        // Cancelled, or replaced by a newer request (which includes these cores): nothing failed.
        if (isStopped) return Result.success()

        // NeoBandit: cores left out for lack of storage get a notification saying so.
        val status = runCatching { coreUpdater.coreStatus(applicationContext, cores) }.getOrNull()
        status?.let {
            LibraryIndexScheduler.PendingCoreRequests.remove(
                applicationContext,
                it
                    .filterValues { s ->
                        s.installed
                    }.keys,
            )
        }
        val missing = status?.values?.count { !it.installed } ?: 0
        val askedFor = !inputData.getStringArray(KEY_CORES).isNullOrEmpty()
        if (missing > 0 && LowStorage.explains(applicationContext, error)) {
            notificationsManager.showResult(
                NotificationsManager.CORE_INSTALL_RESULT_NOTIFICATION_ID,
                applicationContext.getString(R.string.storage_full_title),
                applicationContext.getString(R.string.storage_full_cores),
                problem = true,
            )
        } else if (askedFor && (error != null || missing > 0)) {
            // Cores the user asked for: say they didn't download (they're tried again next time).
            notificationsManager.showResult(
                NotificationsManager.CORE_INSTALL_RESULT_NOTIFICATION_ID,
                applicationContext.getString(com.swordfish.lemuroid.ext.R.string.installing_core_notification_title),
                applicationContext.getString(R.string.core_download_failed),
                problem = true,
            )
        }

        return Result.success()
    }

    companion object {
        const val KEY_CORES = "cores"
    }

    @dagger.Module(subcomponents = [Subcomponent::class])
    abstract class Module {
        @Binds
        @IntoMap
        @ClassKey(CoreUpdateWork::class)
        abstract fun bindMyWorkerFactory(builder: Subcomponent.Builder): AndroidInjector.Factory<*>
    }

    @dagger.Subcomponent
    interface Subcomponent : AndroidInjector<CoreUpdateWork> {
        @dagger.Subcomponent.Builder
        abstract class Builder : AndroidInjector.Builder<CoreUpdateWork>()
    }
}
