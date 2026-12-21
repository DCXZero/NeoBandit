package com.swordfish.lemuroid.lib.library.db.entity

import androidx.room.Entity

/**
 * Lemuroid-S: the user's data for a game that left the library (e.g. the ROMs folder changed).
 * It is given back when a game with the same system and file name is found again, and is only
 * cleared by Factory reset.
 */
@Entity(tableName = "kept_game_data", primaryKeys = ["systemId", "fileName"])
data class KeptGameData(
    val systemId: String,
    val fileName: String,
    val isFavorite: Boolean,
    val lastPlayedAt: Long?,
    val playTimeMillis: Long,
    val customName: String?,
    val customCoverUri: String?,
) {
    companion object {
        /** The data worth keeping for [game], or null when it has none. */
        fun of(game: Game): KeptGameData? {
            val hasData =
                game.isFavorite || game.lastPlayedAt != null || game.playTimeMillis > 0 ||
                    game.customName != null || game.customCoverUri != null
            if (!hasData) return null
            return KeptGameData(
                systemId = game.systemId,
                fileName = game.fileName,
                isFavorite = game.isFavorite,
                lastPlayedAt = game.lastPlayedAt,
                playTimeMillis = game.playTimeMillis,
                customName = game.customName,
                customCoverUri = game.customCoverUri,
            )
        }
    }
}
