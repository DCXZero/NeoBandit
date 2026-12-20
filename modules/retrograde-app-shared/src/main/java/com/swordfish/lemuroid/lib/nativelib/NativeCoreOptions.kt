package com.swordfish.lemuroid.lib.nativelib

/**
 * Lemuroid-S: core option rules, in shared C++ (native/shared/src/coreoptions): the options a game
 * starts with, the keys choices are stored under, and the settings menus' values. Storing the
 * choices (SharedPreferences) stays here.
 */
object NativeCoreOptions {
    init {
        SharedNative.load()
    }

    /** A stored choice: a list choice's text, or a switch's "enabled"/"disabled". */
    class Stored(
        val preferenceKey: String,
        val value: String,
        val isText: Boolean,
    )

    class SnapshotOption(
        val key: String,
        val current: String,
        val coreDefault: String,
        val values: List<String>,
    )

    fun preferenceKey(
        key: String,
        coreName: String,
    ): String = nativePreferenceKey(key, coreName)

    fun originalKey(
        preferenceKey: String,
        coreName: String,
    ): String = nativeOriginalKey(preferenceKey, coreName)

    fun matches(
        settingKey: String,
        coreKey: String,
    ): Boolean = nativeMatches(settingKey, coreKey)

    fun resolveKey(
        settingKey: String,
        gameFileName: String?,
    ): String = nativeResolveKey(settingKey, gameFileName)

    /** The options a game of [systemId] starts with on [coreId], as key to value (in order). */
    fun optionsForCore(
        systemId: String,
        coreId: String,
        stored: List<Stored>,
        gameFileName: String?,
    ): List<Pair<String, String>> {
        val flat =
            stored
                .flatMap { listOf(it.preferenceKey, it.value, if (it.isText) "t" else "b") }
                .toTypedArray()
        return pairs(nativeOptionsForCore(systemId, coreId, flat, gameFileName) ?: return emptyList())
    }

    /** The values Lemuroid-S sets for [coreId]'s options, [preferredSystemId]'s winning. */
    fun lemuroidDefaults(
        coreId: String,
        preferredSystemId: String? = null,
    ): Map<String, String> = pairs(nativeLemuroidDefaults(coreId, preferredSystemId)).toMap()

    /** A core's "Name; first|second" option description, as its name and values. */
    fun parseDescription(description: String): Pair<String, List<String>>? {
        val parsed = nativeParseDescription(description) ?: return null
        return parsed[0] to parsed.drop(1)
    }

    fun entryValues(
        settingValues: List<String>,
        offeredValues: List<String>?,
        appValues: Collection<String>,
        coreValues: List<String>,
    ): List<String> =
        nativeEntryValues(
            settingValues.toTypedArray(),
            offeredValues?.toTypedArray(),
            appValues.toTypedArray(),
            coreValues.toTypedArray(),
        ).toList()

    fun defaultValue(
        entryValues: List<String>,
        lemuroidDefault: String?,
        coreDefault: String?,
        current: String,
    ): String = nativeDefaultValue(entryValues.toTypedArray(), lemuroidDefault, coreDefault, current)

    fun currentIndex(
        entryValues: List<String>,
        current: String,
    ): Int = nativeCurrentIndex(entryValues.toTypedArray(), current)

    fun isSwitch(entryValues: List<String>): Boolean = nativeIsSwitch(entryValues.toTypedArray())

    fun snapshotOptions(
        coreId: String,
        snapshotJson: String,
    ): List<SnapshotOption> {
        val flat = nativeSnapshotOptions(coreId, snapshotJson)
        val result = mutableListOf<SnapshotOption>()
        var i = 0
        while (i + 3 < flat.size) {
            val count = flat[i + 3].toInt()
            result += SnapshotOption(flat[i], flat[i + 1], flat[i + 2], flat.copyOfRange(i + 4, i + 4 + count).toList())
            i += 4 + count
        }
        return result
    }

    fun dsUsername(value: String): String = nativeDsUsername(value)

    private fun pairs(flat: Array<String>): List<Pair<String, String>> =
        (0 until flat.size / 2).map {
            flat[it * 2] to
                flat[it * 2 + 1]
        }

    @JvmStatic private external fun nativePreferenceKey(
        key: String,
        coreName: String,
    ): String

    @JvmStatic private external fun nativeOriginalKey(
        preferenceKey: String,
        coreName: String,
    ): String

    @JvmStatic private external fun nativeMatches(
        settingKey: String,
        coreKey: String,
    ): Boolean

    @JvmStatic private external fun nativeResolveKey(
        settingKey: String,
        gameFileName: String?,
    ): String

    @JvmStatic private external fun nativeOptionsForCore(
        systemId: String,
        coreId: String,
        stored: Array<String>,
        gameFileName: String?,
    ): Array<String>?

    @JvmStatic private external fun nativeLemuroidDefaults(
        coreId: String,
        preferredSystemId: String?,
    ): Array<String>

    @JvmStatic private external fun nativeParseDescription(description: String): Array<String>?

    @JvmStatic private external fun nativeEntryValues(
        settingValues: Array<String>,
        offeredValues: Array<String>?,
        appValues: Array<String>,
        coreValues: Array<String>,
    ): Array<String>

    @JvmStatic private external fun nativeDefaultValue(
        entryValues: Array<String>,
        lemuroidDefault: String?,
        coreDefault: String?,
        current: String,
    ): String

    @JvmStatic private external fun nativeCurrentIndex(
        entryValues: Array<String>,
        current: String,
    ): Int

    @JvmStatic private external fun nativeIsSwitch(entryValues: Array<String>): Boolean

    @JvmStatic private external fun nativeSnapshotOptions(
        coreId: String,
        snapshotJson: String,
    ): Array<String>

    @JvmStatic private external fun nativeDsUsername(value: String): String
}
