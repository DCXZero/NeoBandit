package com.swordfish.lemuroid.lib.nativelib

/**
 * Lemuroid-S: cheat files and rules, in shared C++ (native/shared/src/cheats). Downloading and
 * storing the files stays here.
 *
 * Cheats cross as [Entry]: description, code, and whether the user added it or pinned it.
 */
object NativeCheats {
    init {
        SharedNative.load()
    }

    data class Entry(
        val description: String,
        val code: String,
        val custom: Boolean,
        val pinned: Boolean,
    )

    class FbneoOption(
        val key: String,
        val name: String,
        val values: List<String>,
    )

    fun parseCht(text: String): List<Entry> = fromFlat(nativeParseCht(text))

    fun writeCht(cheats: List<Entry>): String = nativeWriteCht(toFlat(cheats))

    fun parseImport(text: String): List<Entry> = fromFlat(nativeParseImport(text))

    /** A file picked by the user: its valid cheats, and how many were left out as not valid codes. */
    data class ImportResult(
        val cheats: List<Entry>,
        val skipped: Int,
    )

    fun import(text: String): ImportResult {
        val flat = nativeImport(text)
        return ImportResult(fromFlat(flat.copyOfRange(1, flat.size)), flat[0].toInt())
    }

    /** Whether [code] (lines joined with '+') looks like real cheat codes. */
    fun isValidCode(code: String): Boolean = nativeIsValidCode(code)

    /** [description] on one line, without control characters, not too long. */
    fun cleanDescription(description: String): String = nativeCleanDescription(description)

    fun looksLikeCht(text: String): Boolean = nativeLooksLikeCht(text)

    fun codeFromLines(text: String): String = nativeCodeFromLines(text)

    fun codeLines(code: String): List<String> = nativeCodeLines(code).toList()

    fun normalizedCode(code: String): String = nativeNormalizedCode(code)

    fun chtFileName(gameTitle: String): String = nativeChtFileName(gameTitle)

    fun mergeDownloaded(files: List<List<Entry>>): List<Entry> =
        fromFlat(nativeMergeDownloaded(files.map { toFlat(it) }.toTypedArray()))

    /** [current] with [imported] added as the user's own; second: how many were added. */
    fun addImported(
        current: List<Entry>,
        imported: List<Entry>,
    ): Pair<List<Entry>, Int> {
        val count = IntArray(1)
        return fromFlat(nativeAddImported(toFlat(current), toFlat(imported), count)) to count[0]
    }

    /** [current] after the database's cheats came back; second: how many came back. */
    fun restoreDatabase(
        current: List<Entry>,
        downloaded: List<Entry>,
    ): Pair<List<Entry>, Int> {
        val count = IntArray(1)
        return fromFlat(nativeRestoreDatabase(toFlat(current), toFlat(downloaded), count)) to count[0]
    }

    /** [current] without [removed]. */
    fun remove(
        current: List<Entry>,
        removed: Collection<Entry>,
    ): List<Entry> = fromFlat(nativeRemove(toFlat(current), toFlat(removed.toList())))

    /** [current] with [old] replaced by [edited], in the same place. */
    fun edit(
        current: List<Entry>,
        old: Entry,
        edited: Entry,
    ): List<Entry> = fromFlat(nativeEdit(toFlat(current), toFlat(listOf(old, edited))))

    /** [current] with [which] pinned, or unpinned. */
    fun setPinned(
        current: List<Entry>,
        which: Collection<Entry>,
        pinned: Boolean,
    ): List<Entry> = fromFlat(nativeSetPinned(toFlat(current), toFlat(which.toList()), pinned))

    /**
     * The cheats that are on, as [coreId] can take them: cheats too long for a core's buffer are
     * split between their lines.
     */
    fun codesForCore(
        coreId: String,
        codes: List<String>,
    ): List<String> = nativeCodesForCore(coreId, codes.toTypedArray())?.toList() ?: codes

    /** Whether the core really applies cheats. */
    fun coreAppliesCheats(coreId: String): Boolean = nativeCoreAppliesCheats(coreId)

    /** Loads the cheat database index once, from [text] when it isn't loaded yet. */
    @Synchronized
    fun ensureIndex(text: () -> String) {
        if (!nativeHasIndex()) nativeLoadIndex(text())
    }

    /** The database's cheat files for a game (after [ensureIndex]). */
    fun matchIndex(
        system: String,
        gameName: String,
    ): List<String> = nativeMatchIndex(system, gameName).toList()

    fun fbneoParseOptions(variables: List<Pair<String, String>>): List<FbneoOption> {
        val flat =
            nativeFbneoParseOptions(
                variables.map { it.first }.toTypedArray(),
                variables.map { it.second }.toTypedArray(),
            )
        val options = mutableListOf<FbneoOption>()
        var i = 0
        while (i < flat.size) {
            val count = flat[i + 2].toInt()
            options += FbneoOption(flat[i], flat[i + 1], flat.slice(i + 3 until i + 3 + count))
            i += 3 + count
        }
        return options
    }

    fun fbneoLabel(value: String): String = nativeFbneoLabel(value)

    fun fbneoIncludes(text: String): List<String> = nativeFbneoIncludes(text).toList()

    fun fbneoLooksLikeCheatFile(text: String): Boolean = nativeFbneoLooksLikeCheatFile(text)

    fun fbneoIsValidName(name: String): Boolean = nativeFbneoIsValidName(name)

    fun fbneoRomset(fileName: String): String? = nativeFbneoRomset(fileName)

    fun fbneoArchiveEntryName(path: String): String? = nativeFbneoArchiveEntryName(path)

    private fun toFlat(cheats: List<Entry>): Array<String> =
        Array(cheats.size * 3) { i ->
            val cheat = cheats[i / 3]
            when (i % 3) {
                0 -> cheat.description
                1 -> cheat.code
                else -> (if (cheat.custom) "c" else "") + (if (cheat.pinned) "p" else "")
            }
        }

    private fun fromFlat(flat: Array<String>): List<Entry> =
        (flat.indices step 3).map { i -> Entry(flat[i], flat[i + 1], 'c' in flat[i + 2], 'p' in flat[i + 2]) }

    @JvmStatic private external fun nativeParseCht(text: String): Array<String>

    @JvmStatic private external fun nativeWriteCht(list: Array<String>): String

    @JvmStatic private external fun nativeParseImport(text: String): Array<String>

    @JvmStatic private external fun nativeLooksLikeCht(text: String): Boolean

    @JvmStatic private external fun nativeImport(text: String): Array<String>

    @JvmStatic private external fun nativeIsValidCode(code: String): Boolean

    @JvmStatic private external fun nativeCleanDescription(description: String): String

    @JvmStatic private external fun nativeCodeFromLines(text: String): String

    @JvmStatic private external fun nativeCodeLines(code: String): Array<String>

    @JvmStatic private external fun nativeNormalizedCode(code: String): String

    @JvmStatic private external fun nativeChtFileName(title: String): String

    @JvmStatic private external fun nativeMergeDownloaded(files: Array<Array<String>>): Array<String>

    @JvmStatic private external fun nativeAddImported(
        current: Array<String>,
        imported: Array<String>,
        count: IntArray,
    ): Array<String>

    @JvmStatic private external fun nativeRestoreDatabase(
        current: Array<String>,
        downloaded: Array<String>,
        count: IntArray,
    ): Array<String>

    @JvmStatic private external fun nativeRemove(
        current: Array<String>,
        removed: Array<String>,
    ): Array<String>

    @JvmStatic private external fun nativeEdit(
        current: Array<String>,
        oldAndEdited: Array<String>,
    ): Array<String>

    @JvmStatic private external fun nativeSetPinned(
        current: Array<String>,
        which: Array<String>,
        pinned: Boolean,
    ): Array<String>

    @JvmStatic private external fun nativeCodesForCore(
        coreId: String,
        codes: Array<String>,
    ): Array<String>?

    @JvmStatic private external fun nativeCoreAppliesCheats(coreId: String): Boolean

    @JvmStatic private external fun nativeHasIndex(): Boolean

    @JvmStatic private external fun nativeLoadIndex(text: String)

    @JvmStatic private external fun nativeMatchIndex(
        system: String,
        gameName: String,
    ): Array<String>

    @JvmStatic private external fun nativeFbneoParseOptions(
        keys: Array<String>,
        descriptions: Array<String>,
    ): Array<String>

    @JvmStatic private external fun nativeFbneoLabel(value: String): String

    @JvmStatic private external fun nativeFbneoIncludes(text: String): Array<String>

    @JvmStatic private external fun nativeFbneoLooksLikeCheatFile(text: String): Boolean

    @JvmStatic private external fun nativeFbneoIsValidName(name: String): Boolean

    @JvmStatic private external fun nativeFbneoRomset(fileName: String): String?

    @JvmStatic private external fun nativeFbneoArchiveEntryName(path: String): String?
}
