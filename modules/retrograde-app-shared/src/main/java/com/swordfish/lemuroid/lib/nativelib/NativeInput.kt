package com.swordfish.lemuroid.lib.nativelib

/**
 * Lemuroid-S: input rules, in shared C++ (native/shared/src/input): controller types and what
 * "Automatic" picks, button remaps and turbo. Buttons are libretro's RetroPad ids
 * (RETRO_DEVICE_ID_JOYPAD_*). Reading files and preferences stays here.
 */
object NativeInput {
    init {
        SharedNative.load()
    }

    const val AUTOMATIC = "automatic"

    /** Remaps' "nothing": the button sends nothing. */
    const val NO_BUTTON = -1

    fun controllerPreferenceKey(
        systemDbName: String,
        coreName: String,
        port: Int,
    ): String = nativeControllerPreferenceKey(systemDbName, coreName, port)

    fun supportsAutomatic(
        port: Int,
        controllerNames: List<String>,
    ): Boolean = nativeSupportsAutomatic(port, controllerNames.toTypedArray())

    /** The position of the port's controller in [controllerNames]. */
    fun chooseController(
        port: Int,
        controllerNames: List<String>,
        chosen: String?,
        sixButtons: Boolean?,
        vertical: Boolean?,
    ): Int = nativeChooseController(port, controllerNames.toTypedArray(), chosen, sixButtons.toInt(), vertical.toInt())

    fun usesAutomatic(
        port0ControllerNames: List<String>,
        chosen: String?,
    ): Boolean = nativeUsesAutomatic(port0ControllerNames.toTypedArray(), chosen)

    /** Bytes to read from the start of a Mega Drive / Mega-CD game for [segaIoSupport]. */
    const val SEGA_HEAD_BYTES = 512 + 16384

    /** The controllers a Sega game's header lists, or null if it has no header. */
    fun segaIoSupport(
        head: ByteArray,
        fileName: String,
    ): ByteArray? = nativeSegaIoSupport(head, fileName)

    fun segaSixButtons(
        title: String,
        ioSupport: ByteArray?,
    ): Boolean = nativeSegaSixButtons(title, ioSupport)

    fun arcadeSixButtons(joypadButtons: IntArray): Boolean? = nativeArcadeSixButtons(joypadButtons).toBoolean()

    const val WONDERSWAN_FOOTER_BYTES = 10

    fun wonderSwanVertical(footer: ByteArray): Boolean? = nativeWonderSwanVertical(footer).toBoolean()

    /** Per port: button to the button it sends instead (or [NO_BUTTON]). */
    fun parseRemaps(text: String): Map<Int, Map<Int, Int>> {
        val flat = nativeParseRemaps(text)
        val result = HashMap<Int, HashMap<Int, Int>>()
        for (i in 0 until flat.size / 3) {
            result.getOrPut(flat[i * 3]) { HashMap() }[flat[i * 3 + 1]] = flat[i * 3 + 2]
        }
        return result
    }

    fun remapFolders(coreId: String): List<String> = nativeRemapFolders(coreId).toList()

    /** How long a turbo press lasts, then its release, in milliseconds. */
    val turboTimings: Pair<Long, Long> by lazy { nativeTurboTimings().let { it[0].toLong() to it[1].toLong() } }

    /** The turbo state of a game session. [close] it when the session ends. */
    class Turbo : AutoCloseable {
        enum class Action { PASS, CONSUMED, START_REPEAT, STOP_REPEAT }

        private var handle = nativeTurboCreate()

        // After close (events can still arrive while the session ends): nothing happens.
        private val open get() = handle != 0L

        fun setTurboHeld(
            port: Int,
            held: Boolean,
        ) {
            if (open) nativeTurboSetHeld(handle, port, held)
        }

        fun onButton(
            port: Int,
            button: Int,
            pressed: Boolean,
        ): Action = if (open) Action.entries[nativeTurboOnButton(handle, port, button, pressed)] else Action.PASS

        /** The repeating buttons, as (port, button), to release. */
        fun releaseAll(): List<Pair<Int, Int>> = if (open) pairs(nativeTurboReleaseAll(handle)) else emptyList()

        fun clear(forget: Boolean): List<Pair<Int, Int>> =
            if (open) pairs(nativeTurboClear(handle, forget)) else emptyList()

        fun beginRestore(): Boolean = open && nativeTurboBeginRestore(handle)

        fun restore(saved: String) {
            if (open) nativeTurboRestore(handle, saved)
        }

        fun takeChanged(): Boolean = open && nativeTurboTakeChanged(handle)

        fun buttons(port: Int): Set<Int> = if (open) nativeTurboButtons(handle, port).toSet() else emptySet()

        fun encode(): String = if (open) nativeTurboEncode(handle) else ""

        override fun close() {
            if (handle != 0L) nativeTurboDestroy(handle)
            handle = 0L
        }

        private fun pairs(flat: IntArray) = (0 until flat.size / 2).map { flat[it * 2] to flat[it * 2 + 1] }
    }

    /** A keypad key: [code] is a RetroPad id, a stick (0 left, 1 right) or a libretro key code, by [kind]. */
    class KeypadKey(
        val label: String,
        val kind: Kind,
        val code: Int,
        val x: Float,
        val y: Float,
    ) {
        enum class Kind { BUTTON, STICK, KEYBOARD }
    }

    const val STICK_LEFT = 0
    const val STICK_RIGHT = 1

    /** The 12 keys of [coreId]'s keypad, in rows of 3, or null: no keypad. */
    fun keypadFor(coreId: String): List<KeypadKey>? {
        val flat = nativeKeypadFor(coreId)
        if (flat.isEmpty()) return null
        return (0 until flat.size / 5).map {
            KeypadKey(
                flat[it * 5],
                KeypadKey.Kind.entries[flat[it * 5 + 1].toInt()],
                flat[it * 5 + 2].toInt(),
                flat[it * 5 + 3].toFloat(),
                flat[it * 5 + 4].toFloat(),
            )
        }
    }

    /** Where the keypad's stick keys put each stick. [close] it when the session ends. */
    class KeypadSticks(
        coreId: String,
    ) : AutoCloseable {
        private var handle = nativeKeypadSticksCreate(coreId)

        /** Key [index] pressed or released: where its stick points now (x, y). */
        @Synchronized
        fun onKey(
            index: Int,
            pressed: Boolean,
        ): Pair<Float, Float> {
            if (handle == 0L) return 0f to 0f
            val xy = nativeKeypadSticksOnKey(handle, index, pressed)
            return xy[0] to xy[1]
        }

        @Synchronized
        override fun close() {
            if (handle != 0L) nativeKeypadSticksDestroy(handle)
            handle = 0L
        }
    }

    private fun Boolean?.toInt() =
        when (this) {
            null -> -1
            false -> 0
            true -> 1
        }

    private fun Int.toBoolean(): Boolean? = if (this < 0) null else this != 0

    @JvmStatic private external fun nativeControllerPreferenceKey(
        systemDbName: String,
        coreName: String,
        port: Int,
    ): String

    @JvmStatic private external fun nativeSupportsAutomatic(
        port: Int,
        names: Array<String>,
    ): Boolean

    @JvmStatic private external fun nativeChooseController(
        port: Int,
        names: Array<String>,
        chosen: String?,
        sixButtons: Int,
        vertical: Int,
    ): Int

    @JvmStatic private external fun nativeUsesAutomatic(
        names: Array<String>,
        chosen: String?,
    ): Boolean

    @JvmStatic private external fun nativeSegaIoSupport(
        head: ByteArray,
        fileName: String,
    ): ByteArray?

    @JvmStatic private external fun nativeSegaSixButtons(
        title: String,
        ioSupport: ByteArray?,
    ): Boolean

    @JvmStatic private external fun nativeArcadeSixButtons(joypadButtons: IntArray): Int

    @JvmStatic private external fun nativeWonderSwanVertical(footer: ByteArray): Int

    @JvmStatic private external fun nativeParseRemaps(text: String): IntArray

    @JvmStatic private external fun nativeRemapFolders(coreId: String): Array<String>

    @JvmStatic private external fun nativeTurboTimings(): IntArray

    @JvmStatic private external fun nativeTurboCreate(): Long

    @JvmStatic private external fun nativeTurboDestroy(handle: Long)

    @JvmStatic private external fun nativeTurboSetHeld(
        handle: Long,
        port: Int,
        held: Boolean,
    )

    @JvmStatic private external fun nativeTurboOnButton(
        handle: Long,
        port: Int,
        button: Int,
        pressed: Boolean,
    ): Int

    @JvmStatic private external fun nativeTurboReleaseAll(handle: Long): IntArray

    @JvmStatic private external fun nativeTurboClear(
        handle: Long,
        forget: Boolean,
    ): IntArray

    @JvmStatic private external fun nativeTurboBeginRestore(handle: Long): Boolean

    @JvmStatic private external fun nativeTurboRestore(
        handle: Long,
        saved: String,
    )

    @JvmStatic private external fun nativeTurboTakeChanged(handle: Long): Boolean

    @JvmStatic private external fun nativeTurboButtons(
        handle: Long,
        port: Int,
    ): IntArray

    @JvmStatic private external fun nativeTurboEncode(handle: Long): String

    @JvmStatic private external fun nativeKeypadFor(coreId: String): Array<String>

    @JvmStatic private external fun nativeKeypadSticksCreate(coreId: String): Long

    @JvmStatic private external fun nativeKeypadSticksDestroy(handle: Long)

    @JvmStatic private external fun nativeKeypadSticksOnKey(
        handle: Long,
        index: Int,
        pressed: Boolean,
    ): FloatArray
}
