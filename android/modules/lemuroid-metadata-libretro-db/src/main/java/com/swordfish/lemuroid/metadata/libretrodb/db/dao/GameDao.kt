package com.swordfish.lemuroid.metadata.libretrodb.db.dao

import androidx.room.Dao
import androidx.room.Query
import com.swordfish.lemuroid.metadata.libretrodb.db.entity.LibretroRom

@Dao
interface GameDao {
    /** NeoBandit: hacks and translations have the original's file name too: the original first. */
    @Query(
        "SELECT * FROM games WHERE romName = :romName " +
            "ORDER BY substr(romName, 1, length(name) + 1) = name || '.' DESC, id LIMIT 1",
    )
    suspend fun findByFileName(romName: String): LibretroRom?

    @Query("SELECT * FROM games WHERE romName = :romName AND system IN (:systems)")
    suspend fun findByFileNameInSystems(
        romName: String,
        systems: List<String>,
    ): List<LibretroRom>

    @Query("SELECT * FROM games WHERE crc32 = :crc LIMIT 1")
    suspend fun findByCRC(crc: String): LibretroRom?

    @Query("SELECT * FROM games WHERE serial = :serial LIMIT 1")
    suspend fun findBySerial(serial: String): LibretroRom?
}
