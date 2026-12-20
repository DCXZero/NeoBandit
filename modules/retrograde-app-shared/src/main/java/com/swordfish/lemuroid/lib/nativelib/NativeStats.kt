package com.swordfish.lemuroid.lib.nativelib

/**
 * Lemuroid-S: the temperatures and GPU load Linux kernels expose in /sys and /proc, read in shared
 * C++ (native/shared/src/stats).
 */
object NativeStats {
    init {
        SharedNative.load()
    }

    data class Sample(
        val cpuTemp: Float?,
        val gpuUsage: Float?,
        /** [gpuUsage] is estimated from the GPU's clock (no load file). */
        val gpuUsageEstimated: Boolean,
        val gpuTemp: Float?,
        /** This process's pages in memory. */
        val residentPages: Long?,
    )

    /** The device's sensors, found once. [close] it when the game ends. */
    class Sensors : AutoCloseable {
        private var handle = nativeCreate()

        @Synchronized
        fun sample(): Sample? {
            if (handle == 0L) return null
            val values = nativeSample(handle)

            fun value(index: Int) = values[index].takeUnless { it.isNaN() }
            return Sample(
                cpuTemp = value(0)?.toFloat(),
                gpuUsage = value(1)?.toFloat(),
                gpuUsageEstimated = values[2] != 0.0,
                gpuTemp = value(3)?.toFloat(),
                residentPages = value(4)?.toLong(),
            )
        }

        @Synchronized
        override fun close() {
            if (handle != 0L) nativeDestroy(handle)
            handle = 0L
        }
    }

    @JvmStatic private external fun nativeCreate(): Long

    @JvmStatic private external fun nativeDestroy(handle: Long)

    @JvmStatic private external fun nativeSample(handle: Long): DoubleArray
}
