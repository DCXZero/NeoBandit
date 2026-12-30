package com.swordfish.lemuroid.app.shared.library

import android.content.Context
import androidx.work.NetworkType
import androidx.work.WorkInfo
import androidx.work.WorkManager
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

class PendingOperationsMonitor(
    private val appContext: Context,
) {
    /** NeoBandit: [shown]: the user sees that it runs. */
    enum class Operation(
        val uniqueIds: List<String>,
        val shown: Boolean = true,
    ) {
        LIBRARY_INDEX(listOf(LibraryIndexScheduler.LIBRARY_INDEX_WORK_ID)),
        SAVES_IMPORT(listOf(SavesImportWork.UNIQUE_WORK_ID)),
        SAVES_SYNC(listOf(SaveSyncWork.UNIQUE_WORK_ID, SaveSyncWork.UNIQUE_PERIODIC_WORK_ID)),
        CORE_UPDATE(listOf(LibraryIndexScheduler.CORE_UPDATE_WORK_ID)),
        COVERS_IMPORT(listOf(CoversImportWork.UNIQUE_WORK_ID)),
        CHEATS_DOWNLOAD(listOf(CheatsDownloadWork.UNIQUE_WORK_ID)),
        COVERS_DOWNLOAD(listOf(CoversDownloadWork.UNIQUE_WORK_ID)),

        // NeoBandit: saves left in app storage moving into the SAVES folder (at start-up): quick.
        SAVES_MOVE(listOf(SavesMoveWork.UNIQUE_WORK_ID), shown = false),
    }

    /** NeoBandit: what the user sees running: null is the check for updates. How far it is: [WorkProgress]. */
    data class Running(
        val operation: Operation?,
    )

    /** NeoBandit: what's running, the first one in the order above; null when nothing is. */
    fun running(): Flow<Running?> =
        combine(workInProgress(), AppUpdateRequests.checking) { work, checking ->
            work?.let { Running(it) } ?: Running(null).takeIf { checking }
        }

    @OptIn(FlowPreview::class)
    private fun workInProgress(): Flow<Operation?> {
        val shown = Operation.entries.filter { it.shown }
        return combine(shown.map { operationInProgress(it) }) { running ->
            shown.filterIndexed { index, _ -> running[index] }.firstOrNull()
        }.debounce(100)
    }

    fun anySaveOperationInProgress(): Flow<Boolean> = operationsInProgress(Operation.SAVES_SYNC)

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
            Operation.SAVES_SYNC,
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
        combine(
            operation.uniqueIds.map { id ->
                WorkManager
                    .getInstance(appContext)
                    .getWorkInfosForUniqueWorkFlow(id)
                    .map {
                        val periodic = id == SaveSyncWork.UNIQUE_PERIODIC_WORK_ID
                        if (periodic) isPeriodicJobRunning(it) else isJobRunning(it)
                    }
            },
        ) { running -> running.any { it } }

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
