package com.swordfish.lemuroid.lib.library.db.dao

import androidx.room.Dao
import androidx.room.Embedded
import androidx.room.Insert
import androidx.room.OnConflictStrategy
import androidx.room.Query
import com.swordfish.lemuroid.lib.library.db.entity.KeptGameData

/** Lemuroid-S: user data of games that left the library, see [KeptGameData]. */
@Dao
interface KeptGameDataDao {
    @Insert(onConflict = OnConflictStrategy.REPLACE)
    fun insert(data: List<KeptGameData>)

    /** Kept data whose game is in the library again. */
    @Query(
        "SELECT games.id AS gameId, kept_game_data.* FROM kept_game_data " +
            "JOIN games ON games.systemId = kept_game_data.systemId AND games.fileName = kept_game_data.fileName",
    )
    fun selectFound(): List<FoundKeptGameData>

    @Query("DELETE FROM kept_game_data WHERE systemId = :systemId AND fileName = :fileName")
    fun delete(
        systemId: String,
        fileName: String,
    )

    @Query("DELETE FROM kept_game_data")
    fun deleteAll()
}

data class FoundKeptGameData(
    val gameId: Int,
    @Embedded val data: KeptGameData,
)
