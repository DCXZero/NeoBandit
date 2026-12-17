package com.swordfish.lemuroid.app.shared.game

import android.app.Activity
import android.app.Application
import android.content.Intent
import android.os.Bundle
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleOwner
import com.swordfish.lemuroid.lib.android.ForegroundActivity
import java.lang.ref.WeakReference

/**
 * Lemuroid-S: a screen that can start the game screen and get its result back, using Android's
 * activity result API (replaces startActivityForResult/onActivityResult).
 */
interface GameLaunchHost {
    fun launchGameActivity(intent: Intent)
}

/**
 * Lemuroid-S: the game-launching screen currently shown. A launch can wait (for the previous game,
 * saves work or a core download) while the screen is recreated (rotation): it then goes through
 * the new screen, not the destroyed one.
 */
object GameLaunchHosts {
    private var registered = false
    private var current: WeakReference<Activity>? = null

    fun register(application: Application) {
        if (registered) return
        registered = true
        application.registerActivityLifecycleCallbacks(
            object : Application.ActivityLifecycleCallbacks {
                override fun onActivityCreated(
                    activity: Activity,
                    savedInstanceState: Bundle?,
                ) = track(activity)

                override fun onActivityStarted(activity: Activity) = track(activity)

                override fun onActivityResumed(activity: Activity) {
                    track(activity)
                    ForegroundActivity.onResumed(activity)
                }

                override fun onActivityPaused(activity: Activity) = ForegroundActivity.onPaused(activity)

                override fun onActivityStopped(activity: Activity) = Unit

                override fun onActivitySaveInstanceState(
                    activity: Activity,
                    outState: Bundle,
                ) = Unit

                override fun onActivityDestroyed(activity: Activity) {
                    if (current?.get() === activity) current = null
                }
            },
        )
    }

    private fun track(activity: Activity) {
        if (activity is GameLaunchHost) current = WeakReference(activity)
    }

    /** [preferred] while it's alive, else the game-launching screen shown now, if any. */
    fun alive(preferred: Activity): Activity? =
        preferred.takeIf { it.isUsable() } ?: current?.get()?.takeIf { it.isUsable() }

    // A stopped screen (the user went to another app) doesn't count: the game would start behind their back.
    private fun Activity.isUsable(): Boolean =
        !isFinishing &&
            !isDestroyed &&
            (this !is LifecycleOwner || lifecycle.currentState.isAtLeast(Lifecycle.State.STARTED))
}
