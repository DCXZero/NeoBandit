package com.swordfish.lemuroid.metadata.libretrodb.db

import androidx.room.Database
import androidx.room.RoomDatabase
import com.swordfish.lemuroid.metadata.libretrodb.db.dao.GameDao
import com.swordfish.lemuroid.metadata.libretrodb.db.entity.LibretroRom

@Database(
    entities = [LibretroRom::class],
    version = LibretroDatabase.VERSION,
    exportSchema = false,
)
abstract class LibretroDatabase : RoomDatabase() {
    abstract fun gameDao(): GameDao

    companion object {
        /**
         * NeoBandit: raise it whenever libretro-db.sqlite changes. Otherwise updated apps keep the old
         * one, and the games in the library aren't checked again.
         */
        const val VERSION = 10
    }
}
