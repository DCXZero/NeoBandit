package com.swordfish.lemuroid.app.shared.startup

import android.content.Context
import android.os.StrictMode
import android.util.Log
import androidx.startup.Initializer
import com.swordfish.lemuroid.BuildConfig
import timber.log.Timber

class DebugInitializer : Initializer<Unit> {
    override fun create(context: Context) {
        if (BuildConfig.DEBUG) {
            Timber.plant(Timber.DebugTree())
            enableStrictMode()
        } else {
            Timber.plant(LogTree())
        }
    }

    /** NeoBandit: what matters goes in the system's log, for Help > Show the log. */
    private class LogTree : Timber.Tree() {
        override fun isLoggable(
            tag: String?,
            priority: Int,
        ) = priority >= Log.INFO

        override fun log(
            priority: Int,
            tag: String?,
            message: String,
            t: Throwable?,
        ) {
            Log.println(priority, tag ?: "NeoBandit", message)
        }
    }

    private fun enableStrictMode() {
        StrictMode.setThreadPolicy(
            StrictMode.ThreadPolicy
                .Builder()
                .detectAll()
                .penaltyLog()
                .build(),
        )
    }

    override fun dependencies(): List<Class<out Initializer<*>>> = emptyList()
}
