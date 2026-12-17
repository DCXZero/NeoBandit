package com.swordfish.lemuroid.lib.android

import android.app.Activity
import java.lang.ref.WeakReference

/**
 * Lemuroid-S: the app screen in the foreground, if any, for work that has to show a system dialog
 * (e.g. Google Play asking to confirm a large core download).
 */
object ForegroundActivity {
    @Volatile
    private var current: WeakReference<Activity>? = null

    fun onResumed(activity: Activity) {
        current = WeakReference(activity)
    }

    fun onPaused(activity: Activity) {
        if (current?.get() === activity) current = null
    }

    fun get(): Activity? = current?.get()?.takeIf { !it.isFinishing && !it.isDestroyed }
}
