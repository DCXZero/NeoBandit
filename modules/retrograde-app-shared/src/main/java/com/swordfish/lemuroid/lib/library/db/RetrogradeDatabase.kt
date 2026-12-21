/*
 * RetrogradeDatabase.kt
 *
 * Copyright (C) 2017 Retrograde Project
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

package com.swordfish.lemuroid.lib.library.db

import androidx.room.Database
import androidx.room.RoomDatabase
import androidx.room.migration.Migration
import androidx.sqlite.db.SupportSQLiteDatabase
import com.swordfish.lemuroid.lib.library.db.dao.DataFileDao
import com.swordfish.lemuroid.lib.library.db.dao.GameDao
import com.swordfish.lemuroid.lib.library.db.dao.GameSearchDao
import com.swordfish.lemuroid.lib.library.db.dao.KeptGameDataDao
import com.swordfish.lemuroid.lib.library.db.entity.DataFile
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.library.db.entity.KeptGameData

@Database(
    entities = [Game::class, DataFile::class, KeptGameData::class],
    version = 13,
    exportSchema = true,
)
abstract class RetrogradeDatabase : RoomDatabase() {
    companion object {
        const val DB_NAME = "retrograde"

        /** Lemuroid-S: adds kept_game_data, so favorites and play time survive a ROMs folder change. */
        val MIGRATION_12_13 =
            object : Migration(12, 13) {
                override fun migrate(db: SupportSQLiteDatabase) {
                    db.execSQL(
                        "CREATE TABLE IF NOT EXISTS `kept_game_data` (`systemId` TEXT NOT NULL, " +
                            "`fileName` TEXT NOT NULL, `isFavorite` INTEGER NOT NULL, `lastPlayedAt` INTEGER, " +
                            "`playTimeMillis` INTEGER NOT NULL, `customName` TEXT, `customCoverUri` TEXT, " +
                            "PRIMARY KEY(`systemId`, `fileName`))",
                    )
                }
            }
    }

    abstract fun gameDao(): GameDao

    abstract fun dataFileDao(): DataFileDao

    abstract fun keptGameDataDao(): KeptGameDataDao

    fun gameSearchDao() = GameSearchDao(gameSearchDaoInternal())

    protected abstract fun gameSearchDaoInternal(): GameSearchDao.Internal
}
