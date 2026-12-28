package com.swordfish.lemuroid.lib.library.db.dao

import androidx.paging.PagingSource
import androidx.room.Dao
import androidx.room.RawQuery
import androidx.room.RoomDatabase
import androidx.sqlite.db.SimpleSQLiteQuery
import androidx.sqlite.db.SupportSQLiteDatabase
import androidx.sqlite.db.SupportSQLiteQuery
import com.swordfish.lemuroid.lib.library.db.entity.Game

class GameSearchDao(
    private val internalDao: Internal,
) {
    object CALLBACK : RoomDatabase.Callback() {
        override fun onCreate(db: SupportSQLiteDatabase) {
            super.onCreate(db)
            createSearchTable(db)
        }

        /**
         * NeoBandit: a schema change without a migration rebuilds the database. Room drops only its own
         * tables (the triggers go with "games"), so the old search index is dropped here and rebuilt
         * when the database opens: [onCreate] isn't called then, and search would stop working.
         */
        override fun onDestructiveMigration(db: SupportSQLiteDatabase) {
            super.onDestructiveMigration(db)
            db.execSQL("DROP TABLE IF EXISTS fts_games")
        }

        override fun onOpen(db: SupportSQLiteDatabase) {
            super.onOpen(db)
            val exists =
                db.query("SELECT 1 FROM sqlite_master WHERE name = 'fts_games'").use { it.moveToFirst() }
            if (exists) return
            // In one transaction: an index left without its triggers would never be repaired.
            db.beginTransaction()
            try {
                createSearchTable(db)
                db.setTransactionSuccessful()
            } finally {
                db.endTransaction()
            }
        }
    }

    companion object {
        /** The search index over game titles (custom names first), kept up to date by triggers. */
        private fun createSearchTable(database: SupportSQLiteDatabase) {
            database.execSQL(
                """
                CREATE VIRTUAL TABLE fts_games USING FTS4(
                  tokenize=unicode61 "remove_diacritics=1",
                  content="games",
                  title);
                """,
            )
            database.execSQL(
                """
                CREATE TRIGGER games_bu BEFORE UPDATE ON games BEGIN
                  DELETE FROM fts_games WHERE docid=old.id;
                END;
                """,
            )
            database.execSQL(
                """
                CREATE TRIGGER games_bd BEFORE DELETE ON games BEGIN
                  DELETE FROM fts_games WHERE docid=old.id;
                END;
                """,
            )
            database.execSQL(
                """
                CREATE TRIGGER games_au AFTER UPDATE ON games BEGIN
                  INSERT INTO fts_games(docid, title) VALUES(new.id, COALESCE(new.customName, new.title));
                END;
                """,
            )
            database.execSQL(
                """
                CREATE TRIGGER games_ai AFTER INSERT ON games BEGIN
                  INSERT INTO fts_games(docid, title) VALUES(new.id, COALESCE(new.customName, new.title));
                END;
                """,
            )
            database.execSQL(
                """
                INSERT INTO fts_games(docid, title) SELECT id, COALESCE(customName, title) FROM games;
                """,
            )
        }
    }

    fun search(query: String): PagingSource<Int, Game> {
        // NeoBandit: the typed text isn't passed as FTS syntax (quotes, brackets or a trailing AND
        // made the query fail). Each word is matched as a prefix, so "zel" finds Zelda; lowercase
        // words are never read as AND/OR/NOT.
        val tokens = query.split(Regex("[^\\p{L}\\p{N}]+")).filter { it.isNotEmpty() }
        val match = tokens.joinToString(" ") { it.lowercase() + "*" }
        return internalDao.rawSearch(
            SimpleSQLiteQuery(
                """
                SELECT games.*
                    FROM fts_games
                    JOIN games ON games.id = fts_games.docid
                    WHERE ${if (tokens.isEmpty()) "0" else "fts_games MATCH ?"}
                    ORDER BY COALESCE(games.customName, games.title) COLLATE NOCASE ASC, games.id DESC
                """,
                if (tokens.isEmpty()) emptyArray() else arrayOf(match),
            ),
        )
    }

    @Dao
    interface Internal {
        @RawQuery(observedEntities = [(Game::class)])
        fun rawSearch(query: SupportSQLiteQuery): PagingSource<Int, Game>
    }
}
