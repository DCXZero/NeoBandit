package com.swordfish.lemuroid.app.shared.game.viewmodel

import android.content.Context
import android.view.KeyEvent
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/**
 * Lemuroid-S turbo. While a player's turbo button is held, pressing a button turns turbo on or off for
 * it. A button with turbo on is pressed and released repeatedly for as long as it's held.
 *
 * The buttons with turbo on are remembered per game.
 */
class GameViewModelTurbo(
    private val appContext: Context,
    private val gameId: Int,
    private val retroGameView: GameViewModelRetroGameView,
    private val scope: CoroutineScope,
) {
    private data class PortKey(
        val port: Int,
        val keyCode: Int,
    )

    private val turboHeld = mutableSetOf<Int>()
    private val turboKeys = MutableStateFlow<Map<Int, Set<Int>>>(emptyMap())
    private val toggleKeys = mutableSetOf<PortKey>()
    private val repeaters = mutableMapOf<PortKey, Job>()

    /** The first player's buttons with turbo on, highlighted on the touch controls. */
    val firstPlayerTurboKeys: Flow<Set<Int>> = turboKeys.map { it[0].orEmpty() }.distinctUntilChanged()

    private var savedRestored = false

    /** Turns turbo back on for the game's buttons from last time, once per session. */
    fun restoreSaved() {
        if (savedRestored) return
        savedRestored = true
        scope.launch {
            val saved = withContext(Dispatchers.IO) { runCatching { readSaved() }.getOrNull() }
            // Unless a button was toggled meanwhile.
            if (saved != null && turboKeys.value.isEmpty()) turboKeys.value = saved
        }
    }

    /**
     * Turbo off for every button (the turbo button was hidden, so it couldn't be turned off any more).
     * With [forget], the game's remembered buttons go too; without, they come back once the turbo
     * button is shown again.
     */
    fun clear(forget: Boolean) {
        repeaters.forEach { (key, job) ->
            job.cancel()
            send(KeyEvent.ACTION_UP, key)
        }
        repeaters.clear()
        if (forget) {
            savedRestored = true
            if (turboKeys.value.isNotEmpty()) turboKeys.value = emptyMap()
            save()
        } else {
            // Not remembered as "no turbo": the next restore brings the game's buttons back.
            savedRestored = false
            turboKeys.value = emptyMap()
        }
    }

    private fun save() {
        val value = encode(turboKeys.value)
        runCatching {
            prefs()
                .edit()
                .apply {
                    if (value.isEmpty()) remove(prefsKey()) else putString(prefsKey(), value)
                }.apply()
        }
    }

    private fun readSaved(): Map<Int, Set<Int>>? = prefs().getString(prefsKey(), null)?.let { decode(it) }

    // Its own file, written only by the game process (like the autosave start guard).
    private fun prefs() = appContext.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)

    private fun prefsKey() = "game_$gameId"

    fun setTurboHeld(
        port: Int,
        held: Boolean,
    ) {
        if (held) turboHeld.add(port) else turboHeld.remove(port)
    }

    /** Handles a button of [port]. Returns true if the event is taken care of here and must not reach the core. */
    fun onButton(
        port: Int,
        keyCode: Int,
        pressed: Boolean,
    ): Boolean {
        val key = PortKey(port, keyCode)

        if (!pressed) {
            if (toggleKeys.remove(key)) return true
            val repeater = repeaters.remove(key) ?: return false
            repeater.cancel()
            send(KeyEvent.ACTION_UP, key)
            return true
        }

        if (port in turboHeld && keyCode in TURBO_BUTTONS) {
            val keys = turboKeys.value[port].orEmpty()
            turboKeys.value += port to (if (keyCode in keys) keys - keyCode else keys + keyCode)
            save()
            toggleKeys.add(key)
            return true
        }

        if (keyCode !in turboKeys.value[port].orEmpty()) return false

        repeaters.remove(key)?.cancel()
        repeaters[key] =
            scope.launch {
                while (true) {
                    send(KeyEvent.ACTION_DOWN, key)
                    delay(TURBO_PRESS_MILLIS)
                    send(KeyEvent.ACTION_UP, key)
                    delay(TURBO_RELEASE_MILLIS)
                }
            }
        return true
    }

    /** Stops every repeating button and forgets held turbo buttons (the game is being paused). */
    fun releaseAll() {
        repeaters.forEach { (key, job) ->
            job.cancel()
            send(KeyEvent.ACTION_UP, key)
        }
        repeaters.clear()
        toggleKeys.clear()
        turboHeld.clear()
    }

    private fun send(
        action: Int,
        key: PortKey,
    ) {
        retroGameView.retroGameView?.sendKeyEvent(action, key.keyCode, key.port)
    }

    companion object {
        private const val PREFS_NAME = "game_turbo"

        /** "0:96,97;1:99": player, then key codes. */
        private fun encode(keys: Map<Int, Set<Int>>): String =
            keys
                .filterValues { it.isNotEmpty() }
                .entries
                .joinToString(";") { (port, codes) -> "$port:${codes.sorted().joinToString(",")}" }

        private fun decode(value: String): Map<Int, Set<Int>> =
            value
                .split(';')
                .mapNotNull { part ->
                    val port = part.substringBefore(':').toIntOrNull() ?: return@mapNotNull null
                    val codes =
                        part
                            .substringAfter(':', "")
                            .split(',')
                            .mapNotNull { it.toIntOrNull() }
                            .filter { it in TURBO_BUTTONS }
                            .toSet()
                    port to codes
                }.toMap()

        // About 10 presses per second: each press lasts a few frames, so every game notices it.
        private const val TURBO_PRESS_MILLIS = 50L
        private const val TURBO_RELEASE_MILLIS = 50L

        /** Action buttons only: not the d-pad, sticks, Start, Select or the menu. */
        private val TURBO_BUTTONS =
            setOf(
                KeyEvent.KEYCODE_BUTTON_A,
                KeyEvent.KEYCODE_BUTTON_B,
                KeyEvent.KEYCODE_BUTTON_C,
                KeyEvent.KEYCODE_BUTTON_X,
                KeyEvent.KEYCODE_BUTTON_Y,
                KeyEvent.KEYCODE_BUTTON_Z,
                KeyEvent.KEYCODE_BUTTON_L1,
                KeyEvent.KEYCODE_BUTTON_R1,
                KeyEvent.KEYCODE_BUTTON_L2,
                KeyEvent.KEYCODE_BUTTON_R2,
            )
    }
}
