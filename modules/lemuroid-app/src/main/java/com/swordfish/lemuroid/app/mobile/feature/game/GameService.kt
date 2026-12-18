package com.swordfish.lemuroid.app.mobile.feature.game

import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import androidx.core.app.NotificationManagerCompat
import androidx.core.app.ServiceCompat
import com.swordfish.lemuroid.app.mobile.shared.NotificationsManager
import dagger.android.DaggerService
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import timber.log.Timber
import kotlin.system.exitProcess

class GameService : DaggerService() {
    private val serviceScope = CoroutineScope(SupervisorJob() + Dispatchers.IO)

    override fun onBind(intent: Intent?) = null

    override fun onCreate() {
        super.onCreate()
        serviceScope.launch {
            awaitTermination()
            withContext(Dispatchers.Main) {
                ServiceCompat.stopForeground(this@GameService, ServiceCompat.STOP_FOREGROUND_REMOVE)
                stopSelf()
                exitProcess(0)
            }
        }
    }

    override fun onStartCommand(
        intent: Intent,
        flags: Int,
        startId: Int,
    ): Int {
        displayNotification(intent)
        return START_NOT_STICKY
    }

    private fun displayNotification(intent: Intent) {
        val gameIntent =
            intent.getParcelableExtra<Intent>(EXTRA_GAME_ACTIVITY_INTENT)
                ?: return
        val notification = NotificationsManager(applicationContext).gameRunningNotification(gameIntent)
        ServiceCompat.startForeground(
            this,
            NotificationsManager.GAME_RUNNING_NOTIFICATION_ID,
            notification,
            ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC,
        )
    }

    private fun hideNotification() {
        NotificationManagerCompat.from(this).cancel(NotificationsManager.GAME_RUNNING_NOTIFICATION_ID)
    }

    /**
     * Lemuroid-S: from Android 15 a data sync service may run 6 hours a day. Past that, Android asks
     * it to stop and would crash the game if it didn't. The game keeps running without the
     * notification, and its pending saves still run in this process.
     */
    override fun onTimeout(
        startId: Int,
        fgsType: Int,
    ) {
        Timber.w("GameService reached the foreground service time limit")
        timedOut = true
        ServiceCompat.stopForeground(this, ServiceCompat.STOP_FOREGROUND_REMOVE)
        stopSelf()
    }

    private var timedOut = false

    override fun onDestroy() {
        if (!timedOut) serviceScope.cancel()
        ServiceCompat.stopForeground(this, ServiceCompat.STOP_FOREGROUND_REMOVE)
        hideNotification()
    }

    companion object {
        private const val EXTRA_GAME_ACTIVITY_INTENT = "EXTRA_GAME_ACTIVITY_INTENT"

        private data class GameProcessTask(
            val task: suspend () -> Unit = {},
            val terminate: Boolean = false,
        )

        // Lemuroid-S: unlimited, so a save task is never dropped.
        private val tasks = Channel<GameProcessTask>(capacity = Channel.UNLIMITED)

        fun startService(
            context: Context,
            gameActivityIntent: Intent,
        ) {
            context.startService(
                Intent(context, GameService::class.java).apply {
                    putExtra(EXTRA_GAME_ACTIVITY_INTENT, gameActivityIntent)
                },
            )
        }

        fun schedule(task: suspend () -> Unit) {
            val result = tasks.trySend(GameProcessTask(task = task))
            Timber.i("GameService.schedule sent=%s", result.isSuccess)
        }

        /** Lemuroid-S: run once when the game process closes, after every pending task. */
        @Volatile
        private var exitTask: (suspend () -> Unit)? = null

        fun setExitTask(task: suspend () -> Unit) {
            exitTask = task
        }

        /**
         * Lemuroid-S: unloads the core before the process ends. Some cores write their files only then
         * (FBNeo and MAME high scores and NVRAM...): ending the process first would lose them.
         */
        @Volatile
        private var releaseCore: (() -> Unit)? = null

        fun setReleaseCore(release: () -> Unit) {
            releaseCore = release
        }

        fun requestTermination() {
            val result = tasks.trySend(GameProcessTask(terminate = true))
            Timber.i("GameService.requestTermination sent=%s", result.isSuccess)
        }

        private suspend fun awaitTermination() {
            for (task in tasks) {
                runCatching { task.task() }
                    .onFailure { Timber.e(it, "GameService task failed") }

                if (task.terminate) {
                    releaseCore?.let { release ->
                        releaseCore = null
                        withContext(Dispatchers.Main) {
                            runCatching { release() }.onFailure { Timber.e(it, "Could not unload the core") }
                        }
                    }
                    exitTask?.let { exit ->
                        exitTask = null
                        runCatching { exit() }.onFailure { Timber.e(it, "GameService exit task failed") }
                    }
                    return
                }
            }
        }
    }
}
