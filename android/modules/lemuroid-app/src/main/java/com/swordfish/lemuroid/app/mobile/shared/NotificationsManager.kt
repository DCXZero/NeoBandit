package com.swordfish.lemuroid.app.mobile.shared

import android.Manifest
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import androidx.core.app.NotificationCompat
import androidx.core.app.NotificationManagerCompat
import androidx.core.content.ContextCompat
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.shared.library.CoreUpdateBroadcastReceiver
import com.swordfish.lemuroid.app.shared.library.LibraryIndexBroadcastReceiver
import com.swordfish.lemuroid.app.shared.library.PendingOperationsMonitor.Operation
import com.swordfish.lemuroid.app.shared.library.WorkProgress
import com.swordfish.lemuroid.app.shared.notices.AppNotices

class NotificationsManager(
    private val applicationContext: Context,
) {
    fun gameRunningNotification(gameIntent: Intent): Notification {
        createDefaultNotificationChannel()

        val intent =
            Intent(gameIntent).apply {
                addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP or Intent.FLAG_ACTIVITY_REORDER_TO_FRONT)
            }
        val contentIntent =
            PendingIntent.getActivity(
                applicationContext,
                0,
                intent,
                PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE,
            )

        val title = applicationContext.getString(R.string.game_running_notification_title_alternative)

        val builder =
            NotificationCompat
                .Builder(applicationContext, DEFAULT_CHANNEL_ID)
                .setSmallIcon(R.drawable.ic_lemuroid_tiny)
                .setContentTitle(title)
                .setContentText(applicationContext.getString(R.string.game_running_notification_message))
                .setPriority(NotificationCompat.PRIORITY_MIN)
                .setOngoing(true)
                .setVibrate(null)
                .setSound(null)
                .setContentIntent(contentIntent)

        return builder.build()
    }

    /** NeoBandit: shown while "Import Saves from other Emulators" runs, like the ROMs scan. */
    fun savesImportNotification(progress: WorkProgress.Progress? = null): Notification =
        progressNotification(
            R.string.saves_import_notification_title,
            R.string.saves_import_notification_message,
            progress,
        ).build()

    fun coversDownloadNotification(progress: WorkProgress.Progress? = null): Notification =
        progressNotification(
            R.string.covers_download_notification_title,
            R.string.covers_download_notification_message,
            progress,
        ).build()

    fun cheatsDownloadNotification(progress: WorkProgress.Progress? = null): Notification =
        progressNotification(
            R.string.cheats_download_notification_title,
            R.string.cheats_download_notification_message,
            progress,
        ).build()

    fun coversImportNotification(progress: WorkProgress.Progress? = null): Notification =
        progressNotification(
            R.string.covers_import_notification_title,
            R.string.covers_import_notification_message,
            progress,
            // Its files aren't something to count for the user.
            text = { WorkProgress.percentOf(it.part ?: 0f) },
        ).build()

    /** With how much is done instead of the message, once it's known. */
    private fun progressNotification(
        title: Int,
        message: Int,
        progress: WorkProgress.Progress?,
        text: (WorkProgress.Progress) -> String = { WorkProgress.amountOf(applicationContext, it) },
    ): NotificationCompat.Builder {
        createDefaultNotificationChannel()
        val part = progress?.part
        return NotificationCompat
            .Builder(applicationContext, DEFAULT_CHANNEL_ID)
            .setSmallIcon(R.drawable.ic_lemuroid_tiny)
            .setContentTitle(applicationContext.getString(title))
            .setContentText(if (part != null) text(progress) else applicationContext.getString(message))
            .setProgress(PROGRESS_MAX, ((part ?: 0f) * PROGRESS_MAX).toInt(), part == null)
            .setOnlyAlertOnce(true)
            .setPriority(NotificationCompat.PRIORITY_LOW)
    }

    private fun cancelAction(receiver: Class<out BroadcastReceiver>) =
        NotificationCompat.Action(
            null,
            applicationContext.getString(R.string.cancel),
            PendingIntent.getBroadcast(
                applicationContext,
                0,
                Intent(applicationContext, receiver),
                PendingIntent.FLAG_IMMUTABLE,
            ),
        )

    /**
     * NeoBandit: a notification left after a scan or import finishes, with its results. Tapping it
     * opens the app; it can be swiped away.
     */
    fun showResult(
        id: Int,
        title: String,
        message: String,
        problem: Boolean = false,
        /** What the app itself shows, when it's on the screen (on TV that's all there is). */
        inApp: String = message,
    ) {
        AppNotices.showInApp(inApp, problem)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU &&
            ContextCompat.checkSelfPermission(applicationContext, Manifest.permission.POST_NOTIFICATIONS) !=
            PackageManager.PERMISSION_GRANTED
        ) {
            return
        }
        createResultsNotificationChannel()
        val openApp =
            applicationContext.packageManager.getLaunchIntentForPackage(applicationContext.packageName)?.let {
                // NeoBandit: opening the app from a notification never starts the last game.
                it.putExtra(EXTRA_FROM_NOTIFICATION, true)
                PendingIntent.getActivity(applicationContext, id, it, PendingIntent.FLAG_IMMUTABLE)
            }
        val notification =
            NotificationCompat
                .Builder(applicationContext, RESULTS_CHANNEL_ID)
                .setSmallIcon(R.drawable.ic_lemuroid_tiny)
                .setContentTitle(title)
                .setContentText(message)
                .setStyle(NotificationCompat.BigTextStyle().bigText(message))
                .setContentIntent(openApp)
                .setAutoCancel(true)
                .setPriority(NotificationCompat.PRIORITY_LOW)
                .build()
        NotificationManagerCompat.from(applicationContext).notify(id, notification)
    }

    fun libraryIndexingNotification(progress: WorkProgress.Progress? = null): Notification =
        progressNotification(
            R.string.library_index_notification_title,
            R.string.library_index_notification_message,
            progress,
            text = { WorkProgress.textOf(applicationContext, Operation.LIBRARY_INDEX, it) },
        ).addAction(cancelAction(LibraryIndexBroadcastReceiver::class.java)).build()

    fun installingCoresNotification(progress: WorkProgress.Progress? = null): Notification =
        progressNotification(
            com.swordfish.lemuroid.ext.R.string.installing_core_notification_title,
            com.swordfish.lemuroid.ext.R.string.installing_core_notification_message,
            progress,
        ).addAction(cancelAction(CoreUpdateBroadcastReceiver::class.java)).build()

    fun saveSyncNotification(progress: WorkProgress.Progress? = null): Notification =
        progressNotification(
            R.string.save_sync_notification_title,
            R.string.save_sync_notification_message,
            progress,
            // Its files aren't something to count for the user.
            text = { WorkProgress.percentOf(it.part ?: 0f) },
        ).build()

    /** Results stay visible in the status bar (the progress channel is the quietest kind), without sound. */
    private fun createResultsNotificationChannel() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            val name = applicationContext.getString(R.string.notification_channel_results)
            val channel = NotificationChannel(RESULTS_CHANNEL_ID, name, NotificationManager.IMPORTANCE_LOW)
            ContextCompat
                .getSystemService(applicationContext, NotificationManager::class.java)
                ?.createNotificationChannel(channel)
        }
    }

    private fun createDefaultNotificationChannel() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            val name = applicationContext.getString(R.string.notification_channel_name)
            val importance = NotificationManager.IMPORTANCE_MIN
            val mChannel = NotificationChannel(DEFAULT_CHANNEL_ID, name, importance)
            val notificationManager =
                ContextCompat.getSystemService(applicationContext, NotificationManager::class.java)

            notificationManager?.createNotificationChannel(mChannel)
        }
    }

    companion object {
        /** NeoBandit: set on the intent of a notification's tap ("Open last game on start" skips it). */
        const val EXTRA_FROM_NOTIFICATION = "from_notification"
        const val DEFAULT_CHANNEL_ID = "DEFAULT_CHANNEL_ID"
        const val RESULTS_CHANNEL_ID = "RESULTS_CHANNEL_ID"

        private const val PROGRESS_MAX = 1000

        const val LIBRARY_INDEXING_NOTIFICATION_ID = 1
        const val SAVE_SYNC_NOTIFICATION_ID = 2
        const val GAME_RUNNING_NOTIFICATION_ID = 3
        const val CORE_INSTALL_NOTIFICATION_ID = 4
        const val SAVES_IMPORT_NOTIFICATION_ID = 5
        const val COVERS_IMPORT_NOTIFICATION_ID = 6
        const val LIBRARY_RESULT_NOTIFICATION_ID = 7
        const val SAVES_IMPORT_RESULT_NOTIFICATION_ID = 8
        const val COVERS_IMPORT_RESULT_NOTIFICATION_ID = 9
        const val COVERS_DOWNLOAD_NOTIFICATION_ID = 10
        const val COVERS_DOWNLOAD_RESULT_NOTIFICATION_ID = 11
        const val CHEATS_DOWNLOAD_NOTIFICATION_ID = 12
        const val CHEATS_DOWNLOAD_RESULT_NOTIFICATION_ID = 13
        const val CORE_INSTALL_RESULT_NOTIFICATION_ID = 14
    }
}
