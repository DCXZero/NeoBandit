package com.swordfish.touchinput.nativelib

/**
 * Lemuroid-S: touch control rules, in shared C++ (native/shared/src/touch): the controllers' placement
 * settings and tilt. Drawing the controls and reading the sensor stay here. The library is built by
 * retrograde-app-shared (this module can't depend on it, so it loads the library itself).
 */
object NativeTouch {
    init {
        System.loadLibrary("lemuroidshared")
    }

    /** scale, rotation, marginX, marginY. */
    class Placement(
        val scale: Float,
        val rotation: Float,
        val marginX: Float,
        val marginY: Float,
    )

    /** The tilt as a d-pad (each axis -1, 0 or 1), a stick, and two buttons. */
    class TiltControls(
        val crossX: Int,
        val crossY: Int,
        val stickX: Float,
        val stickY: Float,
        val left: Boolean,
        val right: Boolean,
    )

    /** [orientation]: 0 portrait, 1 landscape. */
    fun preferenceKey(
        controllerId: String,
        orientation: Int,
    ): String = nativePreferenceKey(controllerId, orientation)

    fun defaultSettings(
        leftInsetDp: Float,
        rightInsetDp: Float,
        bottomInsetDp: Float,
    ): Placement = placement(nativeDefaultSettings(leftInsetDp, rightInsetDp, bottomInsetDp))

    fun encode(placement: Placement): String =
        nativeEncode(placement.scale, placement.rotation, placement.marginX, placement.marginY)

    /** null if damaged. */
    fun decode(json: String): Placement? = nativeDecode(json)?.let { placement(it) }

    fun tiltControls(
        x: Float,
        y: Float,
    ): TiltControls {
        val values = nativeTiltControls(x, y)
        return TiltControls(
            values[0].toInt(),
            values[1].toInt(),
            values[2],
            values[3],
            values[4] != 0f,
            values[5] != 0f,
        )
    }

    /** Turns the device's angles into a tilt, from its resting position. [close] it when done. */
    class TiltFilter : AutoCloseable {
        private var handle = nativeTiltCreate()

        @Synchronized
        fun setSensitivity(sensitivity: Float) {
            if (handle != 0L) nativeTiltSetSensitivity(handle, sensitivity)
        }

        @Synchronized
        fun reset() {
            if (handle != 0L) nativeTiltReset(handle)
        }

        /** The tilt (x, y) for the device's pitch and roll, or null while its resting position is measured. */
        @Synchronized
        fun onOrientation(
            pitch: Float,
            roll: Float,
        ): Pair<Float, Float>? {
            if (handle == 0L) return null
            return nativeTiltOnOrientation(handle, pitch, roll)?.let { it[0] to it[1] }
        }

        @Synchronized
        override fun close() {
            if (handle != 0L) nativeTiltDestroy(handle)
            handle = 0L
        }
    }

    private fun placement(values: FloatArray) = Placement(values[0], values[1], values[2], values[3])

    @JvmStatic private external fun nativePreferenceKey(
        controllerId: String,
        orientation: Int,
    ): String

    @JvmStatic private external fun nativeDefaultSettings(
        leftInsetDp: Float,
        rightInsetDp: Float,
        bottomInsetDp: Float,
    ): FloatArray

    @JvmStatic private external fun nativeEncode(
        scale: Float,
        rotation: Float,
        marginX: Float,
        marginY: Float,
    ): String

    @JvmStatic private external fun nativeDecode(json: String): FloatArray?

    @JvmStatic private external fun nativeTiltCreate(): Long

    @JvmStatic private external fun nativeTiltDestroy(handle: Long)

    @JvmStatic private external fun nativeTiltSetSensitivity(
        handle: Long,
        sensitivity: Float,
    )

    @JvmStatic private external fun nativeTiltReset(handle: Long)

    @JvmStatic private external fun nativeTiltOnOrientation(
        handle: Long,
        pitch: Float,
        roll: Float,
    ): FloatArray?

    @JvmStatic private external fun nativeTiltControls(
        x: Float,
        y: Float,
    ): FloatArray
}
