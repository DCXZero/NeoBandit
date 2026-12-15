package com.swordfish.lemuroid.app.shared.library

import android.content.Context
import androidx.work.NetworkType
import androidx.work.WorkInfo
import androidx.work.WorkManager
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
    enum class Operation(
        val uniqueId: String,
        val isPeriodic: Boolean,
    ) {
        LIBRARY_INDEX(LibraryIndexScheduler.LIBRARY_INDEX_WORK_ID, false),
        CORE_UPDATE(LibraryIndexScheduler.CORE_UPDATE_WORK_ID, false),
        SAVES_SYNC_PERIODIC(SaveSyncWork.UNIQUE_PERIODIC_WORK_ID, true),
        SAVES_SYNC_ONE_SHOT(SaveSyncWork.UNIQUE_WORK_ID, false),
        SAVES_IMPORT(SavesImportWork.UNIQUE_WORK_ID, false),
        COVERS_IMPORT(CoversImportWork.UNIQUE_WORK_ID, false),

        // Lemuroid-S: saves left in app storage moving into the SAVES folder (at start-up).
        SAVES_MOVE(SavesMoveWork.UNIQUE_WORK_ID, false),
    }

    // The quick saves move at start-up shows no progress.
    fun anyOperationInProgress(): Flow<Boolean> =
        operationsInProgress(*Operation.values().filter { it != Operation.SAVES_MOVE }.toTypedArray())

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
     * Lemuroid-S: work a game has to wait for, as it writes the save files a game loads. Core updates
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
        // Lemuroid-S: work waiting for a network (Wi-Fi, or offline) isn't running and mustn't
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
