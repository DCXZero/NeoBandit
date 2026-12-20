package com.swordfish.lemuroid.lib.saves

import android.content.Context
import com.swordfish.lemuroid.lib.nativelib.NativeSaves

/**
 * Lemuroid-S: counts a game's starts from its autosave that never got going (the game crashed or
 * was killed while loading it). After [FAILURES_BEFORE_BACKUP] in a row the autosave is taken to be
 * damaged and its backups are used instead, newest first.
 *
 * Kept in its own file, written only by the game process, so the app's settings (written by the
 * main process) are never rewritten from a stale copy.
 */
object AutoSaveStartGuard {
    val FAILURES_BEFORE_BACKUP: Int get() = NativeSaves.failuresBeforeBackup
    private const val PREFS_NAME = "autosave_start_guard"

    private fun prefs(context: Context) = context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)

    private fun key(gameId: Int) = "failed_starts_$gameId"

    fun failedStarts(
        context: Context,
        gameId: Int,
    ): Int = prefs(context).getInt(key(gameId), 0)

    /** Before the autosave goes into the core: written at once, as the process may die right after. */
    fun onStarting(
        context: Context,
        gameId: Int,
    ) {
        prefs(context).edit().putInt(key(gameId), failedStarts(context, gameId) + 1).commit()
    }

    /** The game ran fine (or was closed normally): the count starts over. */
    fun onStarted(
        context: Context,
        gameId: Int,
    ) {
        if (prefs(context).contains(key(gameId))) prefs(context).edit().remove(key(gameId)).commit()
    }

    /**
     * Which autosave backup to start from (1 = newest), or null for the autosave itself. Past the
     * last backup, 0: start without any.
     */
    fun backupToUse(
        context: Context,
        gameId: Int,
    ): Int? = NativeSaves.backupToUse(failedStarts(context, gameId))
}
