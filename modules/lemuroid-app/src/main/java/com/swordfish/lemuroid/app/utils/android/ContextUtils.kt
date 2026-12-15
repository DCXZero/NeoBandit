package com.swordfish.lemuroid.app.utils.android

import android.app.ActivityManager
import android.content.Context
import android.os.Build
import android.os.Process
import dagger.android.support.DaggerApplication
import java.io.File

fun Context.isMainProcess(): Boolean = retrieveProcessName(this) == this.packageName

private fun retrieveProcessName(context: Context): String? {
    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
        return DaggerApplication.getProcessName()
    }

    val currentPID = Process.myPid()
    val manager = context.getSystemService(DaggerApplication.ACTIVITY_SERVICE) as ActivityManager
    // The list can be null (e.g. briefly at start-up): then the process names itself.
    return manager.runningAppProcesses
        ?.firstOrNull { it.pid == currentPID }
        ?.processName
        ?: runCatching { File("/proc/self/cmdline").readText().substringBefore('\u0000').trim() }
            .getOrNull()
            ?.takeIf { it.isNotEmpty() }
}

fun Context.getGLSLVersion(): Int {
    val activityManager = getSystemService(Context.ACTIVITY_SERVICE) as ActivityManager
    return if (activityManager.deviceConfigurationInfo.reqGlEsVersion >= 0x30000) {
        3
    } else {
        2
    }
}
