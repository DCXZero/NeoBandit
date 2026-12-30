package com.swordfish.lemuroid.app.shared.library

import android.app.Notification
import android.content.Context
import android.os.SystemClock
import android.text.format.Formatter
import androidx.work.CoroutineWorker
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.shared.NotificationsManager
import com.swordfish.lemuroid.app.shared.library.PendingOperationsMonitor.Operation
import com.swordfish.lemuroid.app.utils.android.createSyncForegroundInfo
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.update
import java.text.NumberFormat
import com.swordfish.lemuroid.ext.R as ExtR

/**
 * NeoBandit: how much of the work in the background is done. Kept in memory: the work and the screens that show it
 * run in the same process.
 */
object WorkProgress {
    /** [all]: 0 while it isn't known. */
    data class Progress(
        val done: Long,
        val all: Long,
        val bytes: Boolean = false,
        /** Games, of a scan. */
        val found: Int = 0,
    ) {
        /** From 0 to 1, when it's known. */
        val part: Float? get() = if (all > 0) (done.toFloat() / all).coerceIn(0f, 1f) else null
    }

    private val state = MutableStateFlow<Map<Operation, Progress>>(emptyMap())
    val current: StateFlow<Map<Operation, Progress>> = state

    fun set(
        operation: Operation,
        progress: Progress?,
    ) = state.update { if (progress == null) it - operation else it + (operation to progress) }

    /** What the user reads while [operation] runs (null: the check for updates), as in the desktop app. */
    fun textOf(
        context: Context,
        operation: Operation?,
        progress: Progress?,
    ): String {
        val name = context.getString(nameOf(operation))
        if (operation == Operation.LIBRARY_INDEX) {
            val found = progress?.found ?: 0
            return if (found > 0) context.getString(R.string.activity_scan, count(found.toLong())) else name
        }
        if (progress == null || progress.all <= 0) return name
        // The files aren't something to count for the user.
        if (operation == Operation.SAVES_SYNC || operation == Operation.COVERS_IMPORT) return name
        if (operation == Operation.COVERS_DOWNLOAD || operation == Operation.CHEATS_DOWNLOAD) {
            val counted =
                if (operation == Operation.COVERS_DOWNLOAD) R.string.activity_covers else R.string.activity_cheats
            return context.getString(counted, count(progress.done), count(progress.all))
        }
        return context.getString(R.string.activity_other, name, amountOf(context, progress))
    }

    /** "12 of 340", "6.2 MB of 17 MB". */
    fun amountOf(
        context: Context,
        progress: Progress,
    ): String {
        val amount = { value: Long ->
            if (progress.bytes) Formatter.formatShortFileSize(context, value) else count(value)
        }
        return context.getString(R.string.activity_amount, amount(progress.done), amount(progress.all))
    }

    fun percentOf(part: Float): String = NumberFormat.getPercentInstance().format((part * 100).toInt() / 100.0)

    /** The longest that the texts get: what shows them is as wide for all of them. */
    fun longestTexts(context: Context): List<String> {
        val many = Progress(LONG_COUNT, LONG_COUNT, found = LONG_COUNT.toInt())
        return listOf(textOf(context, null, null)) +
            Operation.entries.filter { it.shown }.map {
                textOf(context, it, if (it == Operation.CORE_UPDATE) Progress(LONG_BYTES, LONG_BYTES, true) else many)
            }
    }

    private fun nameOf(operation: Operation?): Int =
        when (operation) {
            null -> R.string.update_checking
            Operation.LIBRARY_INDEX -> R.string.tv_scanning
            Operation.SAVES_IMPORT -> R.string.saves_import_notification_title
            Operation.SAVES_SYNC, Operation.SAVES_MOVE -> R.string.activity_sync
            Operation.CORE_UPDATE -> ExtR.string.installing_core_notification_title
            Operation.COVERS_IMPORT -> R.string.activity_artwork
            Operation.CHEATS_DOWNLOAD -> R.string.cheats_download_notification_title
            Operation.COVERS_DOWNLOAD -> R.string.covers_download_notification_title
        }

    private fun count(value: Long): String =
        NumberFormat
            .getIntegerInstance()
            .apply {
                isGroupingUsed = false
            }.format(value)

    private const val LONG_COUNT = 8888L
    private const val LONG_BYTES = 88_800_000L
}

/**
 * NeoBandit: tells how far a [worker] is, in the app and in its notification, which Android wants for as long as it
 * runs. Not for each file: the screen and the notification couldn't keep up.
 */
class WorkReport(
    private val worker: CoroutineWorker,
    private val operation: Operation,
    private val notificationId: Int,
    private val notification: NotificationsManager.(WorkProgress.Progress?) -> Notification,
) {
    private val notifications = NotificationsManager(worker.applicationContext)
    private var toldAt = 0L
    private var notifiedAt = 0L

    /** Runs [work] with its notification. */
    suspend fun <T> during(work: suspend (WorkReport) -> T): T {
        WorkProgress.set(operation, null)
        notify(null)
        return try {
            work(this)
        } finally {
            WorkProgress.set(operation, null)
        }
    }

    fun tell(progress: WorkProgress.Progress) {
        val now = SystemClock.elapsedRealtime()
        if (now - toldAt < TOLD_EVERY_MS && progress.done != progress.all) return
        toldAt = now
        WorkProgress.set(operation, progress)
        if (now - notifiedAt < NOTIFIED_EVERY_MS || worker.isStopped) return
        notify(progress)
    }

    fun tell(
        done: Int,
        all: Int,
    ) = tell(WorkProgress.Progress(done.toLong(), all.toLong()))

    private fun notify(progress: WorkProgress.Progress?) {
        notifiedAt = SystemClock.elapsedRealtime()
        worker.setForegroundAsync(createSyncForegroundInfo(notificationId, notifications.notification(progress)))
    }

    private companion object {
        const val TOLD_EVERY_MS = 100L
        const val NOTIFIED_EVERY_MS = 1000L
    }
}
