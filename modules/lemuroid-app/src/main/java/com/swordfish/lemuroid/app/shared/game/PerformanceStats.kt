package com.swordfish.lemuroid.app.shared.game

import android.app.ActivityManager
import android.content.Context
import android.os.Build
import android.os.PowerManager
import android.os.Process
import android.os.SystemClock
import android.system.Os
import android.system.OsConstants
import java.io.File

/**
 * Lemuroid-S: the numbers of the detailed FPS overlay, read about once a second off the main thread.
 * Android only lets apps read some of them, and which ones differs between devices (vendor files and
 * their permissions), so each value is null when it can't be read; the overlay shows NA for it.
 */
class PerformanceStats(
    context: Context,
) {
    data class Sample(
        /** This app's share of all CPU cores, in percent. */
        val appCpu: Float?,
        val cpuTemp: Float?,
        /** The whole device's GPU load (no device reports a single app's), in percent. */
        val gpuUsage: Float?,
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

    private var lastCpuMs = -1L
    private var lastWallMs = 0L

    private val cpuZones: List<File>
    private val gpuZones: List<File>
    private var gpuSource: GpuSource? = null
    private var gpuSearched = false

    init {
        val zones =
            runCatching {
                File(THERMAL_DIR)
                    .listFiles { file -> file.name.startsWith("thermal_zone") }
                    ?.mapNotNull { zone -> readText(File(zone, "type"))?.lowercase()?.let { zone to it } }
            }.getOrNull().orEmpty()
        gpuZones = zones.filter { (_, type) -> "gpu" in type }.map { File(it.first, "temp") }
        cpuZones =
            zones
                .filter { (_, type) ->
                    CPU_ZONE_WORDS.any { it in type } && NOT_CPU_ZONE_WORDS.none { it in type } && "gpu" !in type
                }.map { File(it.first, "temp") }
    }

    fun sample(): Sample =
        Sample(
            appCpu = appCpu(),
            cpuTemp = maxTemperature(cpuZones),
            gpuUsage = gpuUsage(),
            gpuTemp = maxTemperature(gpuZones),
            appRam = appRam(),
            deviceRam = deviceRam(),
            throttling = throttling(),
        )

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

    private fun appRam(): Float? {
        val total = totalMemory() ?: return null
        // The pages this app has in memory: the second number of /proc/self/statm.
        val residentPages = readText(File("/proc/self/statm"))?.split(' ')?.getOrNull(1)?.toLongOrNull() ?: return null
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

    private fun maxTemperature(zones: List<File>): Float? = zones.mapNotNull { readTemperature(it) }.maxOrNull()

    /** Thermal zones give millidegrees on most devices, tenths or whole degrees on some. */
    private fun readTemperature(file: File): Float? {
        val raw = readText(file)?.toLongOrNull() ?: return null
        val celsius =
            when {
                raw > 1000 -> raw / 1000f
                raw > 200 -> raw / 10f
                else -> raw.toFloat()
            }
        return celsius.takeIf { it in 1f..150f }
    }

    private fun gpuUsage(): Float? {
        gpuSource?.let { return it.read() }
        if (gpuSearched) return null
        gpuSearched = true
        val found = GPU_SOURCES.firstOrNull { it.read() != null } ?: return null
        gpuSource = found
        return found.read()
    }

    /** A vendor file with the GPU's load: Adreno (kgsl), Mali, MediaTek (ged), Samsung. */
    private class GpuSource(
        private val path: String,
        private val busyAndTotal: Boolean = false,
    ) {
        fun read(): Float? {
            val numbers =
                readText(File(path))
                    ?.split(' ', '%', '\t')
                    ?.mapNotNull { it.trim().toLongOrNull() }
                    ?: return null
            val percent =
                if (busyAndTotal) {
                    val busy = numbers.getOrNull(0) ?: return null
                    val total = numbers.getOrNull(1) ?: return null
                    if (total > 0) busy * 100f / total else 0f
                } else {
                    numbers.firstOrNull()?.toFloat() ?: return null
                }
            return percent.takeIf { it in 0f..100f }
        }
    }

    companion object {
        private const val THERMAL_DIR = "/sys/class/thermal"

        private val CPU_ZONE_WORDS = listOf("cpu", "soc", "cluster", "tsens", "mtktscpu", "apc", "big", "little")
        private val NOT_CPU_ZONE_WORDS =
            listOf("battery", "skin", "charger", "usb", "modem", "pa_", "xo", "bms", "case", "quiet", "wifi", "socd")

        private val GPU_SOURCES =
            listOf(
                GpuSource("/sys/class/kgsl/kgsl-3d0/gpu_busy_percentage"),
                GpuSource("/sys/class/kgsl/kgsl-3d0/gpubusy", busyAndTotal = true),
                GpuSource("/sys/kernel/gpu/gpu_busy"),
                GpuSource("/sys/kernel/ged/hal/gpu_utilization"),
                GpuSource("/sys/module/ged/parameters/gpu_loading"),
                GpuSource("/sys/class/misc/mali0/device/utilization"),
                GpuSource("/sys/devices/platform/mali.0/utilization"),
            )

        private fun readText(file: File): String? =
            runCatching {
                file.readText().trim()
            }.getOrNull()?.takeIf { it.isNotEmpty() }
    }
}
