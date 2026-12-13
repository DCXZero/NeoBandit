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

    private var lastCpuMs = -1L
    private var lastWallMs = 0L

    private val cpuSensors: List<File>
    private val gpuSensors: List<File>
    private var gpuSource: GpuSource? = null
    private var gpuSearchWait = 0
    private var gpuSearchesLeft = GPU_SEARCHES

    init {
        // Temperature sensors with what they measure: thermal zones (their type), then hwmon sensors (the
        // chip's name and the sensor's label), for devices that only have one of the two.
        val sensors = thermalZones() + hwmonSensors()
        gpuSensors = sensors.filter { (_, name) -> "gpu" in name || "mali" in name }.map { it.first }
        cpuSensors =
            sensors
                .filter { (_, name) ->
                    CPU_SENSOR_WORDS.any { it in name } &&
                        NOT_CPU_SENSOR_WORDS.none { it in name } &&
                        "gpu" !in name &&
                        "mali" !in name
                }.map { it.first }
    }

    private fun thermalZones(): List<Pair<File, String>> =
        runCatching {
            File(THERMAL_DIR)
                .listFiles { file -> file.name.startsWith("thermal_zone") }
                ?.mapNotNull { zone -> readText(File(zone, "type"))?.lowercase()?.let { File(zone, "temp") to it } }
        }.getOrNull().orEmpty()

    private fun hwmonSensors(): List<Pair<File, String>> =
        runCatching {
            File(HWMON_DIR).listFiles()?.flatMap { chip ->
                val chipName = readText(File(chip, "name"))?.lowercase().orEmpty()
                chip
                    .listFiles { file -> file.name.startsWith("temp") && file.name.endsWith("_input") }
                    ?.map { input ->
                        val label = readText(File(chip, input.name.replace("_input", "_label")))?.lowercase().orEmpty()
                        input to "$chipName $label"
                    }.orEmpty()
            }
        }.getOrNull().orEmpty()

    fun sample(): Sample =
        Sample(
            appCpu = appCpu(),
            cpuTemp = maxTemperature(cpuSensors),
            gpuUsage = gpuUsage(),
            gpuUsageEstimated = gpuSource?.fromClock == true,
            gpuTemp = maxTemperature(gpuSensors),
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

    /** One temperature per part: its hottest readable sensor. */
    private fun maxTemperature(sensors: List<File>): Float? = sensors.mapNotNull { readTemperature(it) }.maxOrNull()

    /** Each sensor's unit (its divisor), fixed by its first reading so a hot sensor can't change scale. */
    private val sensorDivisors = HashMap<File, Float>()

    /**
     * Sensors give millidegrees (the kernel's unit, used by most devices), some old ones tenths or whole
     * degrees. A first reading of at least 10000 is millidegrees (a device isn't below 10 °C), one over
     * 150 tenths, otherwise whole degrees.
     */
    private fun readTemperature(file: File): Float? {
        val raw = readText(file)?.toLongOrNull()?.takeIf { it > 0 } ?: return null
        val divisor =
            sensorDivisors.getOrPut(file) {
                when {
                    raw >= 10_000 -> 1000f
                    raw > 150 -> 10f
                    else -> 1f
                }
            }
        return (raw / divisor).takeIf { it in 1f..150f }
    }

    /** The first GPU source that can be read: a load file, or else the clock speed against the top speed. */
    private fun gpuUsage(): Float? {
        gpuSource?.let { return it.read() }
        // Searched again every 10 samples (about 10 s) for the first 2 minutes of each game while none
        // is found (a file can be empty or out of range for a moment, e.g. while the GPU is idle), then
        // not again until the next game.
        if (gpuSearchesLeft <= 0 || gpuSearchWait-- > 0) return null
        gpuSearchWait = GPU_SEARCH_INTERVAL
        gpuSearchesLeft--
        val found = (GPU_LOAD_SOURCES + gpuClockSources()).firstOrNull { it.read() != null } ?: return null
        gpuSource = found
        return found.read()
    }

    /**
     * GPU clock files, for when no load file can be read. A GPU's clock follows its load closely (unlike
     * a CPU's), so its speed against its top speed is a fair estimate; the overlay marks it with "~".
     */
    private fun gpuClockSources(): List<GpuSource> {
        val devfreq =
            runCatching {
                File(DEVFREQ_DIR)
                    .listFiles()
                    ?.filter { dir ->
                        dir.name.lowercase().let { name ->
                            GPU_DEVFREQ_WORDS.any { it in name } &&
                                "bus" !in name
                        }
                    }?.map { GpuSource("${it.path}/cur_freq", maxPath = "${it.path}/max_freq") }
            }.getOrNull().orEmpty()
        return listOf(
            GpuSource(
                "/sys/class/kgsl/kgsl-3d0/devfreq/cur_freq",
                maxPath = "/sys/class/kgsl/kgsl-3d0/devfreq/max_freq",
            ),
            GpuSource("/sys/class/kgsl/kgsl-3d0/gpuclk", maxPath = "/sys/class/kgsl/kgsl-3d0/max_gpuclk"),
            // Amlogic (many Android TVs).
            GpuSource("/sys/class/mpgpu/cur_freq", maxPath = "/sys/class/mpgpu/max_freq"),
        ) + devfreq
    }

    /**
     * A vendor file with the GPU's load (Adreno/kgsl, Mali, MediaTek/ged, Samsung), or with its clock when
     * [maxPath] names the file with its top clock.
     */
    private class GpuSource(
        private val path: String,
        private val busyAndTotal: Boolean = false,
        private val maxPath: String? = null,
    ) {
        val fromClock = maxPath != null

        fun read(): Float? {
            val numbers = readNumbers(path) ?: return null
            val percent =
                when {
                    maxPath != null -> {
                        val current = numbers.firstOrNull() ?: return null
                        val max = readNumbers(maxPath)?.firstOrNull()?.takeIf { it > 0 } ?: return null
                        // A boost clock can go a little over the listed top speed.
                        (current * 100f / max).coerceAtMost(100f)
                    }

                    busyAndTotal -> {
                        val busy = numbers.getOrNull(0) ?: return null
                        val total = numbers.getOrNull(1) ?: return null
                        if (total > 0) busy * 100f / total else 0f
                    }

                    else -> {
                        numbers.firstOrNull()?.toFloat() ?: return null
                    }
                }
            return percent.takeIf { it in 0f..100f }
        }

        private fun readNumbers(file: String) =
            readText(File(file))?.split(' ', '%', '\t', '\n')?.mapNotNull { it.trim().toLongOrNull() }
    }

    companion object {
        private const val THERMAL_DIR = "/sys/class/thermal"
        private const val HWMON_DIR = "/sys/class/hwmon"
        private const val GPU_SEARCH_INTERVAL = 10
        private const val GPU_SEARCHES = 12
        private const val DEVFREQ_DIR = "/sys/class/devfreq"

        private val GPU_DEVFREQ_WORDS = listOf("gpu", "mali", "kgsl", "g3d", "sgx", "pvr")

        private val CPU_SENSOR_WORDS =
            listOf("cpu", "soc", "cluster", "tsens", "mtktscpu", "apc", "big", "little", "coretemp", "core ")
        private val NOT_CPU_SENSOR_WORDS =
            listOf("battery", "skin", "charger", "usb", "modem", "pa_", "xo", "bms", "case", "quiet", "wifi", "socd")

        private val GPU_LOAD_SOURCES =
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
