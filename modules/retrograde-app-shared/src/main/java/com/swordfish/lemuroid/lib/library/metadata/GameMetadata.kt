package com.swordfish.lemuroid.lib.library.metadata

data class GameMetadata(
    val name: String?,
    val system: String?,
    val romName: String?,
    val developer: String?,
    val thumbnail: String?,
    /** NeoBandit: how acclaimed the game is, 0-100, from the bundled database (null: unknown). */
    val score: Int? = null,
)

/** NeoBandit: a game's score in the bundled database, by system and ROM file name or game name. */
data class GameScore(
    val system: String,
    val romName: String?,
    val name: String?,
    val score: Int,
)
