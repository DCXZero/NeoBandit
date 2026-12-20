package com.swordfish.lemuroid.app.shared.game.viewmodel

import android.content.Context
import android.view.KeyEvent
import com.swordfish.lemuroid.app.shared.input.RetroPadKeys
import com.swordfish.lemuroid.lib.nativelib.NativeInput
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/**
 * Lemuroid-S turbo. While a player's turbo button is held, pressing a button turns turbo on or off for
 * it. A button with turbo on is pressed and released repeatedly for as long as it's held.
 *
 * The buttons with turbo on are remembered per game. The rules are in shared C++ (NativeInput.Turbo);
 * the repeating, the key events and storing the buttons are here. [close] it when the session ends.
 */
class GameViewModelTurbo(
    private val appContext: Context,
    private val gameId: Int,
    private val retroGameView: GameViewModelRetroGameView,
    private val scope: CoroutineScope,
) : AutoCloseable {
    private val turbo = NativeInput.Turbo()
    private val repeaters = mutableMapOf<Pair<Int, Int>, Job>()
    private val firstPlayerKeys = MutableStateFlow<Set<Int>>(emptySet())

    /** The first player's buttons (key codes) with turbo on, highlighted on the touch controls. */
    val firstPlayerTurboKeys: Flow<Set<Int>> = firstPlayerKeys

    /** Turns turbo back on for the game's buttons from last time, once per session. */
    fun restoreSaved() {
        if (!turbo.beginRestore()) return
        scope.launch {
            val saved = withContext(Dispatchers.IO) { runCatching { prefs().getString(prefsKey(), null) }.getOrNull() }
            if (saved != null) turbo.restore(saved)
            updateKeys()
        }
    }

    /**
     * Turbo off for every button (the turbo button was hidden, so it couldn't be turned off any more).
     * With [forget], the game's remembered buttons go too; without, they come back once the turbo
     * button is shown again.
     */
    fun clear(forget: Boolean) {
        release(turbo.clear(forget))
        saveIfChanged()
        updateKeys()
    }

    fun setTurboHeld(
        port: Int,
        held: Boolean,
    ) = turbo.setTurboHeld(port, held)

    /** Handles a button of [port]. Returns true if the event is taken care of here and must not reach the core. */
    fun onButton(
        port: Int,
        keyCode: Int,
        pressed: Boolean,
    ): Boolean {
        val button = RetroPadKeys.retroId(keyCode) ?: return false
        val key = port to button
        return when (turbo.onButton(port, button, pressed)) {
            NativeInput.Turbo.Action.PASS -> {
                false
            }

            NativeInput.Turbo.Action.CONSUMED -> {
                saveIfChanged()
                updateKeys()
                true
            }

            NativeInput.Turbo.Action.STOP_REPEAT -> {
                release(listOf(key))
                true
            }

            NativeInput.Turbo.Action.START_REPEAT -> {
                repeaters.remove(key)?.cancel()
                val (pressMillis, releaseMillis) = NativeInput.turboTimings
                repeaters[key] =
                    scope.launch {
                        while (true) {
                            send(KeyEvent.ACTION_DOWN, key)
                            delay(pressMillis)
                            send(KeyEvent.ACTION_UP, key)
                            delay(releaseMillis)
                        }
                    }
                true
            }
        }
    }

    /** Stops every repeating button and forgets held turbo buttons (the game is being paused). */
    fun releaseAll() = release(turbo.releaseAll())

    override fun close() {
        repeaters.values.forEach { it.cancel() }
        repeaters.clear()
        turbo.close()
    }

    private fun release(keys: List<Pair<Int, Int>>) {
        keys.forEach { key ->
            repeaters.remove(key)?.cancel()
            send(KeyEvent.ACTION_UP, key)
        }
    }

    private fun updateKeys() {
        firstPlayerKeys.value = turbo.buttons(0).mapNotNull { RetroPadKeys.keyCode(it) }.toSet()
    }

    private fun saveIfChanged() {
        if (!turbo.takeChanged()) return
        val value = turbo.encode()
        runCatching {
            prefs()
                .edit()
                .apply {
                    if (value.isEmpty()) remove(prefsKey()) else putString(prefsKey(), value)
                }.apply()
        }
    }

    // Its own file, written only by the game process (like the autosave start guard).
    private fun prefs() = appContext.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)

    private fun prefsKey() = "game_$gameId"

    private fun send(
        action: Int,
        key: Pair<Int, Int>,
    ) {
        val keyCode = RetroPadKeys.keyCode(key.second) ?: return
        retroGameView.retroGameView?.sendKeyEvent(action, keyCode, key.first)
    }

    companion object {
        private const val PREFS_NAME = "game_turbo"
    }
}
