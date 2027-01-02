package com.swordfish.touchinput.nativelib

/**
 * NeoBandit: the touch controls, in shared C++ (native/shared/src/touch): layouts, fingers, what to draw,
 * their settings and tilt. Android only draws the shapes, reads the sensor and passes touches on. The library is built by
 * retrograde-app-shared (this module can't depend on it, so it loads the library itself).
 */
object NativeTouch {
    init {
        System.loadLibrary("lemuroidshared")
    }

    /** scale, rotation, marginX, marginY, opacity. */
    class Placement(
        val scale: Float,
        val rotation: Float,
        val marginX: Float,
        val marginY: Float,
        val opacity: Float,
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

    /** How a message calls RetroPad button [button] of a controller; empty if the console doesn't have it. */
    fun signOf(
        controllerId: String,
        button: Int,
    ): String = nativeSignOf(controllerId, button)

    fun defaultSettings(
        leftInsetDp: Float,
        rightInsetDp: Float,
        bottomInsetDp: Float,
    ): Placement = placement(nativeDefaultSettings(leftInsetDp, rightInsetDp, bottomInsetDp))

    fun encode(placement: Placement): String =
        nativeEncode(placement.scale, placement.rotation, placement.marginX, placement.marginY, placement.opacity)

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

    /**
     * The controls of one game screen. Every call that can change something leaves the outcome in
     * the properties below, until the next call. UI thread only; [close] it when done.
     */
    class Controls : AutoCloseable {
        private var handle = nativeControlsCreate()
        private val ints = IntArray(4)
        private val floats = FloatArray(6)

        /** Buttons for the app (see TouchButtons), a bit each: pressed and let go by the last call. */
        val appPressed get() = ints[0]
        val appReleased get() = ints[1]

        /** The game's input changed; what it is now. Sticks: -1..1, y down. */
        val padChanged get() = ints[2] and 1 != 0
        val padButtons get() = ints[3]
        val leftX get() = floats[0]
        val leftY get() = floats[1]
        val rightX get() = floats[2]
        val rightY get() = floats[3]

        val lookChanged get() = ints[2] and 2 != 0
        val pressFeedback get() = ints[2] and 4 != 0
        val releaseFeedback get() = ints[2] and 8 != 0

        /** A finger is on the game itself (its touchscreen), at [screenX], [screenY]. */
        val screenTouched get() = ints[2] and 16 != 0
        val screenX get() = floats[4]
        val screenY get() = floats[5]

        private fun nothingChanged() = ints.fill(0)

        /** See nativeControlsLayout for [values] and [flags]. Returns the game picture's place. */
        fun layOut(
            controller: String,
            values: FloatArray,
            flags: Int,
            remaps: IntArray,
            keypad: Array<String>?,
        ): FloatArray? {
            nothingChanged()
            if (handle == 0L) return null
            return nativeControlsLayout(handle, controller, values, flags, remaps, keypad, ints, floats)
        }

        fun labels(): Array<String> = if (handle != 0L) nativeControlsLabels(handle) else emptyArray()

        fun touch(
            action: Int,
            finger: Int = 0,
            x: Float = 0f,
            y: Float = 0f,
            timeMillis: Long = 0,
        ) {
            nothingChanged()
            if (handle != 0L) nativeControlsTouch(handle, action, finger, x, y, timeMillis, ints, floats)
        }

        fun setTilt(
            buttons: Int,
            dpad: Boolean,
            stick: Int,
            x: Float,
            y: Float,
        ) {
            nothingChanged()
            if (handle != 0L) nativeControlsTilt(handle, buttons, dpad, stick, x, y, ints, floats)
        }

        fun setAppButtons(buttons: Int) {
            if (handle != 0L) nativeControlsAppButtons(handle, buttons)
        }

        /** See nativeControlsDraw. */
        fun draw(
            turbo: Int,
            active: Int,
            shapeFloats: FloatArray,
            shapeInts: IntArray,
        ): Int = if (handle != 0L) nativeControlsDraw(handle, turbo, active, shapeFloats, shapeInts) else 0

        override fun close() {
            if (handle != 0L) nativeControlsDestroy(handle)
            handle = 0L
        }

        companion object {
            const val DOWN = 0
            const val MOVE = 1
            const val UP = 2
            const val CANCEL = 3
        }
    }

    private fun placement(values: FloatArray) = Placement(values[0], values[1], values[2], values[3], values[4])

    @JvmStatic private external fun nativePreferenceKey(
        controllerId: String,
        orientation: Int,
    ): String

    @JvmStatic private external fun nativeSignOf(
        controllerId: String,
        button: Int,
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
        opacity: Float,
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

    @JvmStatic private external fun nativeControlsCreate(): Long

    @JvmStatic private external fun nativeControlsDestroy(handle: Long)

    /**
     * [values]: width, height, density, top inset, side max fraction, aspect ratio, scale, rotation,
     * marginX, marginY, opacity. [flags]: 1 landscape, 2 visible, 4 over the game, 8 fast-forward
     * button, 16 turbo button, 32 keypad button. Returns { left, top, right, bottom }.
     */
    @JvmStatic private external fun nativeControlsLayout(
        handle: Long,
        controller: String,
        values: FloatArray,
        flags: Int,
        remaps: IntArray,
        keypad: Array<String>?,
        ints: IntArray,
        floats: FloatArray,
    ): FloatArray?

    @JvmStatic private external fun nativeControlsLabels(handle: Long): Array<String>

    @JvmStatic private external fun nativeControlsTouch(
        handle: Long,
        action: Int,
        finger: Int,
        x: Float,
        y: Float,
        timeMillis: Long,
        ints: IntArray,
        floats: FloatArray,
    )

    @JvmStatic private external fun nativeControlsTilt(
        handle: Long,
        buttons: Int,
        dpad: Boolean,
        stick: Int,
        x: Float,
        y: Float,
        ints: IntArray,
        floats: FloatArray,
    )

    @JvmStatic private external fun nativeControlsAppButtons(
        handle: Long,
        buttons: Int,
    )

    /**
     * 6 floats a shape (left, top, right, bottom, radius, blur) and 3 ints (kind, color, asset).
     * Returns the number of shapes; arrays too small for them are left alone.
     */
    @JvmStatic private external fun nativeControlsDraw(
        handle: Long,
        turbo: Int,
        active: Int,
        floats: FloatArray,
        ints: IntArray,
    ): Int
}
