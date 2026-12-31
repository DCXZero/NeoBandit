package com.swordfish.lemuroid.lib.library.db.dao

import androidx.room.Dao
import androidx.room.Delete
import androidx.room.Insert
import androidx.room.Query
import com.swordfish.lemuroid.lib.library.db.entity.DataFile

@Dao
interface DataFileDao {
    @Query("SELECT * FROM datafiles where gameId = :gameId")
    fun selectDataFilesForGame(gameId: Int): List<DataFile>

    /** NeoBandit: two track lists may share a track. */
    @Query("SELECT COUNT(*) FROM datafiles WHERE fileUri = :fileUri AND gameId != :gameId")
    fun countOfOtherGames(
        fileUri: String,
        gameId: Int,
    ): Int

    @Query("SELECT * FROM datafiles WHERE lastIndexedAt < :lastIndexedAt")
    fun selectByLastIndexedAtLessThan(lastIndexedAt: Long): List<DataFile>

    @Insert
    fun insert(dataFile: DataFile)

    @Insert
    fun insert(dataFiles: List<DataFile>)

    @Delete
    fun delete(dataFiles: List<DataFile>)

    /** NeoBandit: marks a known data file as seen; returns 0 if it isn't in the table yet. */
    @Query(
        "UPDATE datafiles SET lastIndexedAt = :lastIndexedAt, fileName = :fileName, path = :path " +
            "WHERE gameId = :gameId AND fileUri = :fileUri",
    )
    fun touch(
        gameId: Int,
        fileUri: String,
        fileName: String,
        path: String?,
        lastIndexedAt: Long,
    ): Int

    /** NeoBandit: removes copies left by scans that stopped before their clean-up. */
    @Query("DELETE FROM datafiles WHERE id NOT IN (SELECT MIN(id) FROM datafiles GROUP BY gameId, fileUri)")
    fun deleteDuplicates()
}
