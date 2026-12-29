package com.swordfish.lemuroid.app.shared.library

import android.content.Context
import androidx.work.NetworkType
import androidx.work.WorkInfo
import androidx.work.WorkManager
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.main.AppUpdateRequests
import com.swordfish.lemuroid.app.shared.cheats.CheatsDownloadWork
import com.swordfish.lemuroid.app.shared.covers.CoversDownloadWork
import com.swordfish.lemuroid.app.shared.covers.CoversImportWork
import com.swordfish.lemuroid.app.shared.saves.SavesImportWork
import com.swordfish.lemuroid.app.shared.saves.SavesMoveWork
import com.swordfish.lemuroid.app.shared.savesync.SaveSyncWork
import kotlinx.coroutines.FlowPreview
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.flow.debounce
import kotlinx.coroutines.flow.map
import com.swordfish.lemuroid.ext.R as ExtR

class PendingOperationsMonitor(
    private val appContext: Context,
) {
    /** NeoBandit: [nameId] is what the user sees while it runs, null for work that shows no progress. */
    enum class Operation(
        val uniqueId: String,
        val isPeriodic: Boolean,
        val nameId: Int?,
    ) {
        LIBRARY_INDEX(LibraryIndexScheduler.LIBRARY_INDEX_WORK_ID, false, R.string.tv_scanning),
        SAVES_IMPORT(SavesImportWork.UNIQUE_WORK_ID, false, R.string.saves_import_notification_title),
        SAVES_SYNC_ONE_SHOT(SaveSyncWork.UNIQUE_WORK_ID, false, R.string.save_sync_notification_title),
        SAVES_SYNC_PERIODIC(SaveSyncWork.UNIQUE_PERIODIC_WORK_ID, true, R.string.save_sync_notification_title),
        CORE_UPDATE(LibraryIndexScheduler.CORE_UPDATE_WORK_ID, false, ExtR.string.installing_core_notification_title),
        COVERS_IMPORT(CoversImportWork.UNIQUE_WORK_ID, false, R.string.covers_import_notification_title),
        CHEATS_DOWNLOAD(CheatsDownloadWork.UNIQUE_WORK_ID, false, R.string.cheats_download_notification_title),
        COVERS_DOWNLOAD(CoversDownloadWork.UNIQUE_WORK_ID, false, R.string.covers_download_notification_title),

        // NeoBandit: saves left in app storage moving into the SAVES folder (at start-up): quick.
        SAVES_MOVE(SavesMoveWork.UNIQUE_WORK_ID, false, null),
    }

    /** NeoBandit: the name of what's running, the first one in the order above; null when nothing is. */
    fun operationNameInProgress(): Flow<Int?> =
        combine(workNameInProgress(), AppUpdateRequests.checking) { work, checking ->
            work ?: R.string.update_checking.takeIf { checking }
        }

    @OptIn(FlowPreview::class)
    private fun workNameInProgress(): Flow<Int?> {
        val shown = Operation.entries.filter { it.nameId != null }
        return combine(shown.map { operationInProgress(it) }) { running ->
            shown.filterIndexed { index, _ -> running[index] }.firstOrNull()?.nameId
        }.debounce(100)
    }

    fun anySaveOperationInProgress(): Flow<Boolean> =
        operationsInProgress(Operation.SAVES_SYNC_ONE_SHOT, Operation.SAVES_SYNC_PERIODIC)

    fun anyLibraryOperationInProgress(): Flow<Boolean> =
        operationsInProgress(
            Operation.LIBRARY_INDEX,
            Operation.CORE_UPDATE,
            Operation.SAVES_IMPORT,
            Operation.COVERS_IMPORT,
        )

    /**
     * NeoBandit: work a game has to wait for, as it writes the save files a game loads. Core updates
     * and library scans don't hold games back: a missing core is asked for when the game starts.
     */
    fun gameLaunchBlocked(): Flow<Boolean> =
        operationsInProgress(
            Operation.SAVES_IMPORT,
            Operation.SAVES_SYNC_ONE_SHOT,
            Operation.SAVES_SYNC_PERIODIC,
            Operation.SAVES_MOVE,
        )

    fun isCoversImportInProgress(): Flow<Boolean> = operationsInProgress(Operation.COVERS_IMPORT)

    fun isDirectoryScanInProgress(): Flow<Boolean> = operationsInProgress(Operation.LIBRARY_INDEX)

    @OptIn(FlowPreview::class)
    private fun operationsInProgress(vararg operations: Operation): Flow<Boolean> {
        val operationFlows = operations.map { operationInProgress(it) }
        val result =
            combine(operationFlows) { operationInProgress ->
                operationInProgress.any { it }
            }
        return result.debounce(100)
    }

    private fun operationInProgress(operation: Operation): Flow<Boolean> =
        WorkManager
            .getInstance(appContext)
            .getWorkInfosForUniqueWorkFlow(operation.uniqueId)
            .map { if (operation.isPeriodic) isPeriodicJobRunning(it) else isJobRunning(it) }

    private fun isJobRunning(workInfos: List<WorkInfo>): Boolean {
        // NeoBandit: work waiting for a network (Wi-Fi, or offline) isn't running and mustn't
        // show as busy or block games meanwhile.
        return workInfos.any {
            it.state == WorkInfo.State.RUNNING ||
                (
                    it.state == WorkInfo.State.ENQUEUED &&
                        DownloadSettings.WAITS_FOR_WIFI_TAG !in it.tags &&
                        it.constraints.requiredNetworkType == NetworkType.NOT_REQUIRED
                )
        }
    }

    private fun isPeriodicJobRunning(workInfos: List<WorkInfo>): Boolean =
        workInfos
            .map { it.state }
            .any { it in listOf(WorkInfo.State.RUNNING) }
}
