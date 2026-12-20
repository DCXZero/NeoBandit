package com.swordfish.lemuroid.app.shared.game

import android.app.ActivityManager
import android.content.Context
import android.os.Build
import android.os.PowerManager
import android.os.Process
import android.os.SystemClock
import android.system.Os
import android.system.OsConstants
import com.swordfish.lemuroid.lib.nativelib.NativeStats

/**
 * Lemuroid-S: the numbers of the detailed FPS overlay, read about once a second off the main thread.
 * Android only lets apps read some of them, and which ones differs between devices (vendor files and
 * their permissions), so each value is null when it can't be read; the overlay shows NA for it.
 *
 * Temperatures, GPU load and this app's memory pages come from /sys and /proc, read in shared C++
 * (NativeStats, also used on desktop Linux); the rest from Android. [close] it when done.
 */
class PerformanceStats(
    context: Context,
) : AutoCloseable {
    data class Sample(
        /** This app's share of all CPU cores, in percent. */
        val appCpu: Float?,
        val cpuTemp: Float?,
        /** The whole device's GPU load (no device reports a single app's), in percent. */
        val gpuUsage: Float?,
        /** [gpuUsage] is estimated from the GPU's clock speed against its top speed (no load file). */
        val gpuUsageEstimated: Boolean,
        val gpuTemp: Float?,
        /** This app's memory against the device's total memory, in percent. */
        val appRam: Float?,
        val deviceRam: Float?,
        val throttling: Boolean?,
    )

    private val activityManager = context.applicationContext.getSystemService(ActivityManager::class.java)
    private val powerManager = context.applicationContext.getSystemService(PowerManager::class.java)
    private val cores = Runtime.getRuntime().availableProcessors().coerceAtLeast(1)
    private val pageSize = runCatching { Os.sysconf(OsConstants._SC_PAGESIZE) }.getOrNull()?.takeIf { it > 0 } ?: 4096L
    private val memoryInfo = ActivityManager.MemoryInfo()
    private val sensors = NativeStats.Sensors()

    private var lastCpuMs = -1L
    private var lastWallMs = 0L

    fun sample(): Sample {
        val linux = sensors.sample()
        return Sample(
            appCpu = appCpu(),
            cpuTemp = linux?.cpuTemp,
            gpuUsage = linux?.gpuUsage,
            gpuUsageEstimated = linux?.gpuUsageEstimated == true,
            gpuTemp = linux?.gpuTemp,
            appRam = appRam(linux?.residentPages),
            deviceRam = deviceRam(),
            throttling = throttling(),
        )
    }

    override fun close() = sensors.close()

    private fun appCpu(): Float? {
        val cpuMs = Process.getElapsedCpuTime()
        val wallMs = SystemClock.elapsedRealtime()
        val previousCpu = lastCpuMs
        val previousWall = lastWallMs
        lastCpuMs = cpuMs
        lastWallMs = wallMs
        if (previousCpu < 0 || wallMs <= previousWall) return null
        return ((cpuMs - previousCpu) * 100f / ((wallMs - previousWall) * cores)).coerceIn(0f, 100f)
    }

    private fun appRam(residentPages: Long?): Float? {
        val total = totalMemory() ?: return null
        residentPages ?: return null
        return (residentPages * pageSize * 100f / total).coerceIn(0f, 100f)
    }

    private fun deviceRam(): Float? {
        val total = totalMemory() ?: return null
        return ((total - memoryInfo.availMem) * 100f / total).coerceIn(0f, 100f)
    }

    private fun totalMemory(): Long? {
        runCatching { activityManager?.getMemoryInfo(memoryInfo) }.getOrNull() ?: return null
        return memoryInfo.totalMem.takeIf { it > 0 }
    }

    /** Android 10 and newer report the device's thermal state; "light" and above mean it's slowing down. */
    private fun throttling(): Boolean? {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.Q) return null
        val status = runCatching { powerManager?.currentThermalStatus }.getOrNull() ?: return null
        return status >= PowerManager.THERMAL_STATUS_LIGHT
    }
}
