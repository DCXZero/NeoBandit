package com.swordfish.lemuroid.metadata.libretrodb

import com.swordfish.lemuroid.common.kotlin.filterNullable
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.SystemID
import com.swordfish.lemuroid.lib.library.metadata.GameMetadata
import com.swordfish.lemuroid.lib.library.metadata.GameMetadataProvider
import com.swordfish.lemuroid.lib.library.metadata.GameScore
import com.swordfish.lemuroid.lib.storage.MainFolder
import com.swordfish.lemuroid.lib.storage.StorageFile
import com.swordfish.lemuroid.metadata.libretrodb.db.LibretroDBManager
import com.swordfish.lemuroid.metadata.libretrodb.db.LibretroDatabase
import com.swordfish.lemuroid.metadata.libretrodb.db.entity.LibretroRom
import timber.log.Timber
import java.util.Locale

class LibretroDBMetadataProvider(
    private val ovgdbManager: LibretroDBManager,
) : GameMetadataProvider {
    companion object {
        private val THUMB_REPLACE = Regex("[&*/:`<>?\\\\|]")

        /** Arcade systems in order of preference: FBNeo first, MAME 2003-Plus as fallback. */
        private val ARCADE_SYSTEMS = listOf(SystemID.FBNEO.dbname, SystemID.MAME2003PLUS.dbname)

        /** BIOS and support ROM sets (FBNeo's dat and MAME 2003-Plus), never listed as games. */
        private val ARCADE_BIOS =
            setOf(
                "atarisy1",
                "bubsys",
                "cchip",
                "decocass",
                "isgsm",
                "midssio",
                "namcoc69",
                "namcoc70",
                "namcoc75",
                "neocdz",
                "neogeo",
                "nmk004",
                "pgm",
                "skns",
                "ym2608",
                "cvs",
                "playch10",
                "stvbios",
                "konamigx",
                "cpzn1",
                "cpzn2",
                "tps",
                "taitofx1",
                "taitogn",
                "qsound",
                "nss",
                "megatech",
                "megaplay",
                "acpsx",
            )

        /**
         * Folder names that mark arcade ROMs (ES-DE names plus Lemuroid's). Arcade ROMs are short
         * names like "sf2.zip", so they're only matched inside one of these folders.
         */
        private val ARCADE_FOLDERS = setOf("arcade", "fbneo", "mame", "mame2003plus", "mame2003-plus", "fba")
    }

    private val sortedSystemIds: List<String> by lazy {
        SystemID
            .values()
            .map { it.dbname }
            .sortedByDescending { it.length }
    }

    override suspend fun gameScores(): List<GameScore> =
        ovgdbManager.dbInstance.gameDao().selectScores().flatMap { row ->
            val system = row.system ?: return@flatMap emptyList()
            // The library stores FBNeo's title for arcade games and the No-Intro name otherwise.
            listOfNotNull(row.title, row.name).distinct().map { name ->
                GameScore(system = system, romName = row.romName, name = name, score = row.score)
            }
        }

    override suspend fun retrieveMetadata(storageFile: StorageFile): GameMetadata? {
        val db = ovgdbManager.dbInstance

        Timber.d("Looking metadata for file: $storageFile")

        // Lemuroid-S: BIOS and support files next to arcade games aren't games.
        if (isArcadeBios(storageFile)) return null

        val metadata =
            runCatching {
                findByCRC(storageFile, db)
                    ?: findBySerial(storageFile, db)
                    ?: findArcadeGame(db, storageFile)
                    ?: findByFilename(db, storageFile)
                    ?: findByPathAndFilename(db, storageFile)
                    ?: findByUniqueExtension(storageFile)
                    ?: findByKnownSystem(storageFile)
                    ?: findByPathAndSupportedExtension(storageFile)
            }.getOrElse {
                Timber.e("Error in retrieving $storageFile metadata: $it... Skipping.")
                null
            }

        // Lemuroid-S: PS2 discs have the same "PLAYSTATION" header (and serials like SLUS/SLES) as
        // PS1 discs, so they'd be listed as PS1 games. A "PS1" disc bigger than any CD is a DVD:
        // a PS2 game, which isn't supported.
        // Multi-disc .pbp/.m3u sets can be larger, and a .cue is only a track list, so only single
        // disc images are checked (a CHD is compressed: a PS1 one is always well under 1 GB).
        if (metadata?.system == SystemID.PSX.dbname &&
            storageFile.extensionLowercase() in PSX_SINGLE_DISC_EXTENSIONS &&
            storageFile.size > PSX_MAX_DISC_SIZE
        ) {
            Timber.d("Skipping $storageFile: too big for a PS1 disc (likely PS2)")
            return null
        }

        metadata?.let { Timber.d("Metadata retrieved for item: $it") }

        return metadata
    }

    private fun StorageFile.extensionLowercase() = name.substringAfterLast('.', "").lowercase()

    private fun convertToGameMetadata(rom: LibretroRom): GameMetadata {
        val system = GameSystem.findById(rom.system!!)
        return GameMetadata(
            // Lemuroid-S: arcade games show FBNeo's own titles; covers still use libretro's names.
            name = rom.title ?: rom.name,
            romName = rom.romName,
            thumbnail = computeCoverUrl(system, rom.name),
            system = rom.system,
            developer = rom.developer,
            score = rom.score,
        )
    }

    /**
     * Lemuroid-S: arcade ROMs in an arcade folder use FBNeo when FBNeo supports them, and
     * MAME 2003-Plus only for games FBNeo doesn't have.
     */
    private suspend fun findArcadeGame(
        db: LibretroDatabase,
        file: StorageFile,
    ): GameMetadata? {
        if (file.extension.lowercase(Locale.US) != "zip" || !isInArcadeFolder(file.path)) return null
        val matches = db.gameDao().findByFileNameInSystems(file.name, ARCADE_SYSTEMS)
        val preferred = ARCADE_SYSTEMS.firstNotNullOfOrNull { system -> matches.firstOrNull { it.system == system } }
        return preferred?.let { convertToGameMetadata(it) }
    }

    private fun isArcadeBios(file: StorageFile): Boolean =
        file.extension.lowercase(Locale.US) == "zip" &&
            file.extensionlessName.lowercase(Locale.US) in ARCADE_BIOS &&
            isInArcadeFolder(file.path)

    private fun isInArcadeFolder(path: String?): Boolean {
        val segments = path?.lowercase(Locale.US)?.split('/', ':') ?: return false
        return segments.dropLast(1).any { it in ARCADE_FOLDERS }
    }

    private suspend fun findByFilename(
        db: LibretroDatabase,
        file: StorageFile,
    ): GameMetadata? =
        db
            .gameDao()
            .findByFileName(file.name)
            .filterNullable { extractGameSystem(it).scanOptions.scanByFilename }
            ?.let { convertToGameMetadata(it) }

    private suspend fun findByPathAndFilename(
        db: LibretroDatabase,
        file: StorageFile,
    ): GameMetadata? =
        db
            .gameDao()
            .findByFileName(file.name)
            .filterNullable { extractGameSystem(it).scanOptions.scanByPathAndFilename }
            .filterNullable { parentContainsSystem(file.path, extractGameSystem(it).id.dbname) }
            ?.let { convertToGameMetadata(it) }

    private fun findByPathAndSupportedExtension(file: StorageFile): GameMetadata? {
        val system =
            sortedSystemIds
                .filter { parentContainsSystem(file.path, it) }
                .map { GameSystem.findById(it) }
                .filter { it.scanOptions.scanByPathAndSupportedExtensions }
                .firstOrNull { it.supportedExtensions.contains(file.extension) }

        return system?.let {
            GameMetadata(
                name = file.extensionlessName,
                romName = file.name,
                thumbnail = null,
                system = it.id.dbname,
                developer = null,
            )
        }
    }

    /**
     * True if [parent] mentions the system: its database name anywhere in the path, or (Lemuroid-S)
     * its ES-DE folder name ("dreamcast", "sg-1000"...) as one of the folders.
     */
    private fun parentContainsSystem(
        parent: String?,
        dbname: String,
    ): Boolean {
        val path = parent?.lowercase(Locale.US) ?: return false
        if (path.contains(dbname)) return true
        val systemId = SystemID.values().firstOrNull { it.dbname == dbname } ?: return false
        val folderName = MainFolder.SYSTEM_FOLDERS[systemId] ?: return false
        return path.split('/', ':').dropLast(1).any { it == folderName }
    }

    private suspend fun findByCRC(
        file: StorageFile,
        db: LibretroDatabase,
    ): GameMetadata? {
        if (file.crc == null || file.crc == "0") return null
        return file.crc
            ?.let { crc32 -> db.gameDao().findByCRC(crc32) }
            ?.let { convertToGameMetadata(it) }
    }

    private suspend fun findBySerial(
        file: StorageFile,
        db: LibretroDatabase,
    ): GameMetadata? {
        if (file.serial == null) return null
        return db
            .gameDao()
            .findBySerial(file.serial!!)
            ?.let { convertToGameMetadata(it) }
    }

    private fun findByKnownSystem(file: StorageFile): GameMetadata? {
        if (file.systemID == null) return null

        return GameMetadata(
            name = file.extensionlessName,
            romName = file.name,
            thumbnail = null,
            system = file.systemID!!.dbname,
            developer = null,
        )
    }

    private fun findByUniqueExtension(file: StorageFile): GameMetadata? {
        val system = GameSystem.findByUniqueFileExtension(file.extension)

        if (system?.scanOptions?.scanByUniqueExtension == false) {
            return null
        }

        val result =
            system?.let {
                GameMetadata(
                    name = file.extensionlessName,
                    romName = file.name,
                    thumbnail = null,
                    system = it.id.dbname,
                    developer = null,
                )
            }

        return result
    }

    private fun extractGameSystem(rom: LibretroRom): GameSystem = GameSystem.findById(rom.system!!)

    private fun computeCoverUrl(
        system: GameSystem,
        name: String?,
    ): String? {
        var systemName = system.libretroFullName

        // Specific mame version don't have any thumbnails in Libretro database
        if (system.id == SystemID.MAME2003PLUS) {
            systemName = "MAME"
        }

        if (name == null) {
            return null
        }

        val imageType = "Named_Boxarts"

        val thumbGameName = name.replace(THUMB_REPLACE, "_")

        return "https://thumbnails.libretro.com/$systemName/$imageType/$thumbGameName.png"
    }
}

/** Lemuroid-S: a full 80-minute CD as a raw image is ~847 MB; anything above 1 GB is a DVD. */
private const val PSX_MAX_DISC_SIZE = 1_000_000_000L
private val PSX_SINGLE_DISC_EXTENSIONS = setOf("iso", "bin", "img", "chd")
