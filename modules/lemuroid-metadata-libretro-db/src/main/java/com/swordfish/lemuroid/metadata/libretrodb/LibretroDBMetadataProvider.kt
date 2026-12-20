package com.swordfish.lemuroid.metadata.libretrodb

import com.swordfish.lemuroid.lib.library.metadata.GameMetadata
import com.swordfish.lemuroid.lib.library.metadata.GameMetadataProvider
import com.swordfish.lemuroid.lib.library.metadata.GameScore
import com.swordfish.lemuroid.lib.nativelib.NativeLibraryScan
import com.swordfish.lemuroid.lib.storage.StorageFile
import com.swordfish.lemuroid.metadata.libretrodb.db.LibretroDBManager
import com.swordfish.lemuroid.metadata.libretrodb.db.entity.LibretroRom
import timber.log.Timber

/**
 * Identifies games with the bundled game database. Lemuroid-S: the matching rules (CRC, serial,
 * arcade sets, file names, extensions and folders) are in shared C++
 * (native/shared/src/library/metadata.cpp); this looks up the candidate rows.
 */
class LibretroDBMetadataProvider(
    private val ovgdbManager: LibretroDBManager,
) : GameMetadataProvider {
    override suspend fun gameScores(): List<GameScore> =
        ovgdbManager.dbInstance.gameDao().selectScores().flatMap { row ->
            val system = row.system ?: return@flatMap emptyList()
            // The library stores FBNeo's title for arcade games and the No-Intro name otherwise.
            listOfNotNull(row.title, row.name).distinct().map { name ->
                GameScore(system = system, romName = row.romName, name = name, score = row.score)
            }
        }

    override suspend fun retrieveMetadata(storageFile: StorageFile): GameMetadata? {
        val dao = ovgdbManager.dbInstance.gameDao()

        Timber.d("Looking metadata for file: $storageFile")

        val metadata =
            runCatching {
                val crc = storageFile.crc
                val serial = storageFile.serial
                val arcade =
                    if (NativeLibraryScan.needsArcadeLookup(storageFile.name, storageFile.path)) {
                        dao.findByFileNameInSystems(storageFile.name, NativeLibraryScan.arcadeSystems)
                    } else {
                        emptyList()
                    }
                NativeLibraryScan.identify(
                    name = storageFile.name,
                    size = storageFile.size,
                    crc = crc,
                    serial = serial,
                    path = storageFile.path,
                    systemDbName = storageFile.systemID?.dbname,
                    byCrc =
                        if (crc != null &&
                            NativeLibraryScan.needsCrcLookup(crc)
                        ) {
                            dao.findByCRC(crc)?.toRom()
                        } else {
                            null
                        },
                    bySerial = serial?.let { dao.findBySerial(it) }?.toRom(),
                    byFileName = dao.findByFileName(storageFile.name)?.toRom(),
                    arcade = arcade.map { it.toRom() },
                )
            }.getOrElse {
                Timber.e("Error in retrieving $storageFile metadata: $it... Skipping.")
                null
            }

        metadata?.let { Timber.d("Metadata retrieved for item: $it") }

        return metadata
    }

    private fun LibretroRom.toRom() =
        NativeLibraryScan.Rom(
            name = name,
            system = system,
            romName = romName,
            developer = developer,
            title = title,
            score = score,
        )
}
