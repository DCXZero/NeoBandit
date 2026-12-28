package com.swordfish.lemuroid.app.shared.cheats

/**
 * NeoBandit: the cheats of the game being played and which ones are on. Kept only in memory, in the
 * game's process (the game and its menu share it): whether a cheat is on is never saved, so a game
 * started from the games list always begins with every cheat off. Restarting the game or loading a
 * state from the in-game menu keeps them on (the game re-applies them).
 */
object CheatSession {
    private var gameId: Int? = null
    private var cheats: List<Cheat> = emptyList()
    private val enabled = HashSet<String>()

    /** A game was started (not just its screen recreated): every cheat off. */
    @Synchronized
    fun start(gameId: Int) {
        this.gameId = gameId
        cheats = emptyList()
        enabled.clear()
    }

    @Synchronized
    fun setCheats(
        gameId: Int,
        list: List<Cheat>,
    ) {
        if (this.gameId != gameId) start(gameId)
        cheats = list
        // Cheats that were removed can't stay on.
        enabled.retainAll(list.map { it.key }.toSet())
    }

    @Synchronized
    fun cheats(gameId: Int): List<Cheat> = if (this.gameId == gameId) cheats else emptyList()

    @Synchronized
    fun isEnabled(cheat: Cheat): Boolean = cheat.key in enabled

    @Synchronized
    fun setEnabled(
        cheat: Cheat,
        on: Boolean,
    ) {
        if (on) enabled.add(cheat.key) else enabled.remove(cheat.key)
    }

    @Synchronized
    fun enabledKeys(): Set<String> = enabled.toSet()

    @Synchronized
    fun anyEnabled(): Boolean = enabled.isNotEmpty()

    /** Every cheat with whether it's on, for applying them to the core in a stable order. */
    @Synchronized
    fun snapshot(): List<Pair<Cheat, Boolean>> = cheats.map { it to (it.key in enabled) }
}
