package com.swordfish.lemuroid.lib.bios

import com.swordfish.lemuroid.common.files.safeDelete
import com.swordfish.lemuroid.common.kotlin.associateByNotNull
import com.swordfish.lemuroid.common.kotlin.writeToFile
import com.swordfish.lemuroid.lib.library.SystemCoreConfig
import com.swordfish.lemuroid.lib.library.SystemID
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import com.swordfish.lemuroid.lib.storage.StorageFile
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import timber.log.Timber
import java.io.File
import java.io.InputStream

class BiosManager(
    private val directoriesManager: DirectoriesManager,
) {
    private val crcLookup = SUPPORTED_BIOS.associateByNotNull { it.externalCRC32 }

    // Lemuroid-S: BIOS filenames are standard, so every BIOS is also found by name (case-insensitive),
    // not only the arcade sets known by name alone. None of these names is a game in the database.
    private val nameLookup =
        SUPPORTED_BIOS
            .flatMap { bios ->
                (listOfNotNull(bios.libretroFileName.substringAfterLast('/'), bios.externalName) + bios.aliases)
                    .map { it.lowercase() to bios }
            }.toMap()

    fun getMissingBiosFiles(
        coreConfig: SystemCoreConfig,
        game: Game,
    ): List<String> {
        val regionalBiosFiles = coreConfig.regionalBIOSFiles

        val gameLabels =
            Regex("\\([A-Za-z]+\\)")
                .findAll(game.title)
                .map { it.value.drop(1).dropLast(1) }
                .filter { it.isNotBlank() }
                .toSet()

        Timber.d("Found game labels: $gameLabels")

        val requiredRegionalFiles =
            gameLabels
                .intersect(regionalBiosFiles.keys)
                .ifEmpty { regionalBiosFiles.keys }
                .mapNotNull { regionalBiosFiles[it] }

        Timber.d("Required regional files for game: $requiredRegionalFiles")

        return (coreConfig.requiredBIOSFiles + requiredRegionalFiles)
            .filter { !File(directoriesManager.getSystemDirectory(), it).exists() }
    }

    fun deleteBiosBefore(timestampMs: Long) {
        Timber.i("Pruning old bios files")
        SUPPORTED_BIOS
            .map { File(directoriesManager.getSystemDirectory(), it.libretroFileName) }
            .filter { it.lastModified() < normalizeTimestamp(timestampMs) }
            .forEach {
                Timber.d("Pruning old bios file: ${it.path}")
                it.safeDelete()
            }
    }

    @Deprecated("Use the suspend variant")
    fun getBiosInfo(): BiosInfo {
        val bios =
            SUPPORTED_BIOS
                .groupBy {
                    File(directoriesManager.getSystemDirectory(), it.libretroFileName).exists()
                }.withDefault { listOf() }

        return BiosInfo(bios.getValue(true), bios.getValue(false))
    }

    suspend fun getBiosInfoAsync(): BiosInfo =
        withContext(Dispatchers.IO) {
            getBiosInfo()
        }

    fun tryAddBiosAfter(
        storageFile: StorageFile,
        inputStream: InputStream,
        timestampMs: Long,
    ): Boolean {
        val byCrc = findByCRC(storageFile)
        val bios = byCrc ?: findByName(storageFile) ?: return false

        Timber.i("Importing bios file: $bios")

        val biosFile = File(directoriesManager.getSystemDirectory(), bios.libretroFileName)
        // A copy taken by name alone gives way to a file whose checksum matches.
        val replaceUnverified = byCrc != null && biosFile.exists() && !hasCrc(biosFile, byCrc.externalCRC32)
        if (!replaceUnverified && biosFile.exists() && biosFile.setLastModified(normalizeTimestamp(timestampMs))) {
            Timber.d("Bios file already present. Updated last modification date.")
        } else {
            Timber.d("Bios file not available. Copying new file.")
            // Some cores keep their BIOS in a subfolder (e.g. neocd/, dc/).
            biosFile.parentFile?.mkdirs()
            // Copied under a temporary name first: an interrupted copy must not leave a broken BIOS
            // that later scans would take as already there.
            val tempFile = File(biosFile.parentFile, biosFile.name + ".tmp")
            inputStream.writeToFile(tempFile)
            if (!tempFile.renameTo(biosFile)) {
                tempFile.delete()
                throw java.io.IOException("Could not save ${biosFile.name}")
            }
        }
        return true
    }

    private fun findByCRC(storageFile: StorageFile): Bios? = crcLookup[storageFile.crc]

    /**
     * Lemuroid-S: whether [storageFile] is a BIOS Lemuroid-S knows, by CRC or by its standard name.
     * Such a file in the ROMs folder is imported as a BIOS and not listed as a game.
     */
    fun isKnownBios(storageFile: StorageFile): Boolean =
        findByCRC(storageFile) != null || findByName(storageFile) != null

    private fun findByName(storageFile: StorageFile): Bios? = findByName(storageFile.name, storageFile.size)

    private fun findByName(
        name: String,
        size: Long,
    ): Bios? = nameLookup[name.lowercase()]?.takeIf { bios -> bios.sizes == null || size in bios.sizes }

    /**
     * Lemuroid-S: whether a file named [name] of [size] bytes is a BIOS by its name, without reading it
     * (for files already in the library, checked on every scan).
     */
    fun isKnownBiosName(
        name: String,
        size: Long,
    ): Boolean = findByName(name, size) != null

    private fun hasCrc(
        file: File,
        crc: String?,
    ): Boolean {
        if (crc == null) return true
        val checksum = java.util.zip.CRC32()
        runCatching {
            file.inputStream().use { input ->
                val buffer = ByteArray(64 * 1024)
                while (true) {
                    val read = input.read(buffer)
                    if (read < 0) break
                    checksum.update(buffer, 0, read)
                }
            }
        }.onFailure { return false }
        return checksum.value
            .toString(16)
            .padStart(8, '0')
            .equals(crc, ignoreCase = true)
    }

    private fun normalizeTimestamp(timestamp: Long) = (timestamp / 1000) * 1000

    data class BiosInfo(
        val detected: List<Bios>,
        val notDetected: List<Bios>,
    )

    companion object {
        private val SUPPORTED_BIOS =
            listOf(
                Bios(
                    "scph101.bin",
                    "6E3735FF4C7DC899EE98981385F6F3D0",
                    "PS One 4.5 NTSC-U/C",
                    SystemID.PSX,
                    "171BDCEC",
                    sizes = setOf(512L * 1024),
                ),
                Bios(
                    "scph7001.bin",
                    "1E68C231D0896B7EADCAD1D7D8E76129",
                    "PS Original 4.1 NTSC-U/C",
                    SystemID.PSX,
                    "502224B6",
                    sizes = setOf(512L * 1024),
                ),
                Bios(
                    "scph5501.bin",
                    "490F666E1AFB15B7362B406ED1CEA246",
                    "PS Original 3.0 NTSC-U/C",
                    SystemID.PSX,
                    "8D8CB7E4",
                    sizes = setOf(512L * 1024),
                ),
                Bios(
                    "scph1001.bin",
                    "924E392ED05558FFDB115408C263DCCF",
                    "PS Original 2.2 NTSC-U/C",
                    SystemID.PSX,
                    "37157331",
                    sizes = setOf(512L * 1024),
                ),
                Bios(
                    "lynxboot.img",
                    "FCD403DB69F54290B51035D82F835E7B",
                    "Lynx Boot Image",
                    SystemID.LYNX,
                    "0D973C9D",
                    sizes = setOf(512L),
                ),
                Bios(
                    "bios_CD_E.bin",
                    "E66FA1DC5820D254611FDCDBA0662372",
                    "Sega CD E",
                    SystemID.SEGACD,
                    "529AC15A",
                    sizes = setOf(128L * 1024),
                ),
                Bios(
                    "bios_CD_J.bin",
                    "278A9397D192149E84E820AC621A8EDD",
                    "Sega CD J",
                    SystemID.SEGACD,
                    "9D2DA8F2",
                    sizes = setOf(128L * 1024),
                ),
                Bios(
                    "bios_CD_U.bin",
                    "2EFD74E3232FF260E371B99F84024F7F",
                    "Sega CD U",
                    SystemID.SEGACD,
                    "C6D10268",
                    sizes = setOf(128L * 1024),
                ),
                Bios(
                    "bios7.bin",
                    "DF692A80A5B1BC90728BC3DFC76CD948",
                    "Nintendo DS ARM7",
                    SystemID.NDS,
                    "1280F0D5",
                    aliases = listOf("nds7.bin", "biosnds7.rom", "nds_bios_arm7.bin", "drastic_bios_arm7.bin"),
                    sizes = setOf(16L * 1024),
                ),
                Bios(
                    "bios9.bin",
                    "A392174EB3E572FED6447E956BDE4B25",
                    "Nintendo DS ARM9",
                    SystemID.NDS,
                    "2AB23573",
                    aliases = listOf("nds9.bin", "biosnds9.rom", "nds_bios_arm9.bin", "drastic_bios_arm9.bin"),
                    sizes = setOf(4L * 1024),
                ),
                Bios(
                    "firmware.bin",
                    "E45033D9B0FA6B0DE071292BBA7C9D13",
                    "Nintendo DS Firmware",
                    SystemID.NDS,
                    "945F9DC9",
                    "nds_firmware.bin",
                    aliases = listOf("firmware.bin", "nds_firmware.rom", "firmware.nds"),
                    sizes = setOf(128L * 1024, 256L * 1024, 512L * 1024),
                ),
                // Arcade BIOS sets: FBNeo also looks in system/fbneo/, which works however the game
                // itself is loaded. Matched by name (zip checksums depend on how the set was packed).
                Bios(
                    "fbneo/neogeo.zip",
                    "",
                    "Neo Geo (FBNeo)",
                    SystemID.FBNEO,
                    null,
                    "neogeo.zip",
                ),
                Bios(
                    "fbneo/pgm.zip",
                    "",
                    "PGM (FBNeo)",
                    SystemID.FBNEO,
                    null,
                    "pgm.zip",
                ),
                Bios(
                    "5200.rom",
                    "281F20EA4320404EC820FB7EC0693B38",
                    "Atari 5200",
                    SystemID.ATARI5200,
                    "4248D3E3",
                    "5200.rom",
                    sizes = setOf(2L * 1024),
                ),
                Bios(
                    "colecovision.rom",
                    "2C66F5911E5B42B8EBE113403548EEE7",
                    "ColecoVision",
                    SystemID.COLECOVISION,
                    "3AA93EF3",
                    "colecovision.rom",
                    sizes = setOf(8L * 1024),
                ),
                Bios(
                    "exec.bin",
                    "62E761035CB657903761800F4437B8AF",
                    "Intellivision Executive",
                    SystemID.INTELLIVISION,
                    "CBCE86F7",
                    "exec.bin",
                    sizes = setOf(8L * 1024),
                ),
                Bios(
                    "grom.bin",
                    "0CD5946C6473E42E8E4C2137785E427F",
                    "Intellivision GROM",
                    SystemID.INTELLIVISION,
                    "683A4158",
                    "grom.bin",
                    sizes = setOf(2L * 1024),
                ),
                Bios(
                    "bios.min",
                    "1E4FB124A3A886865ACB574F388C803D",
                    "Pokémon Mini",
                    SystemID.POKEMINI,
                    "AED3C14D",
                    "bios.min",
                    sizes = setOf(4L * 1024),
                ),
                Bios(
                    "dc/dc_boot.bin",
                    "E10C53C2F8B90BAB96EAD2D368858623",
                    "Dreamcast",
                    SystemID.DREAMCAST,
                    "89F2B1A1",
                    "dc_boot.bin",
                    sizes = setOf(2L * 1024 * 1024),
                ),
                Bios(
                    "neocd/000-lo.lo",
                    "FC7599F3F871578FE9A0453662D1C966",
                    "Neo Geo CD Y-Zoom",
                    SystemID.NEOGEOCD,
                    "5A86CFF2",
                    "000-lo.lo",
                ),
                Bios(
                    "neocd/ng-lo.rom",
                    "E255264D85D5765013B1B2FA8109DD53",
                    "Neo Geo CD Y-Zoom",
                    SystemID.NEOGEOCD,
                    "E09E253C",
                    "ng-lo.rom",
                ),
                Bios(
                    "neocd/neocd_f.rom",
                    "8834880C33164CCBE6476B559F3E37DE",
                    "Neo Geo CD Front Loader",
                    SystemID.NEOGEOCD,
                    "6FD2A520",
                    "neocd_f.rom",
                ),
                Bios(
                    "neocd/neocd_sf.rom",
                    "043D76D5F0EF836500700C34FAEF774D",
                    "Neo Geo CD Front Loader (SMKDAN)",
                    SystemID.NEOGEOCD,
                    "1101F313",
                    "neocd_sf.rom",
                ),
                Bios(
                    "neocd/front-sp1.bin",
                    "5C2366F25FF92D71788468CA492EBECA",
                    "Neo Geo CD Front Loader (MAME)",
                    SystemID.NEOGEOCD,
                    "CAC62307",
                    "front-sp1.bin",
                ),
                Bios(
                    "neocd/neocd_t.rom",
                    "DE3CF45D227AD44645B22AA83B49F450",
                    "Neo Geo CD Top Loader",
                    SystemID.NEOGEOCD,
                    "56C9ECBA",
                    "neocd_t.rom",
                ),
                Bios(
                    "neocd/neocd_st.rom",
                    "F6325A33C6D63EA4B9162A3FA8C32727",
                    "Neo Geo CD Top Loader (SMKDAN)",
                    SystemID.NEOGEOCD,
                    "01C299CC",
                    "neocd_st.rom",
                ),
                Bios(
                    "neocd/top-sp1.bin",
                    "122AEE210324C72E8A11116E6EF9C0D0",
                    "Neo Geo CD Top Loader (MAME)",
                    SystemID.NEOGEOCD,
                    "C36A47C0",
                    "top-sp1.bin",
                ),
                Bios(
                    "neocd/neocd_z.rom",
                    "11526D58D4C524DAEF7D5D677DC6B004",
                    "Neo Geo CDZ",
                    SystemID.NEOGEOCD,
                    "33697892",
                    "neocd_z.rom",
                ),
                Bios(
                    "neocd/neocd_sz.rom",
                    "971EE8A36FB72DA57AED01758F0A37F5",
                    "Neo Geo CDZ (SMKDAN)",
                    SystemID.NEOGEOCD,
                    "42F6B6C4",
                    "neocd_sz.rom",
                ),
                Bios(
                    "neocd/neocd.bin",
                    "F39572AF7584CB5B3F70AE8CC848ABA2",
                    "Neo Geo CDZ (MAME)",
                    SystemID.NEOGEOCD,
                    "DF9DE490",
                    "neocd.bin",
                ),
                Bios(
                    "neocd/uni-bioscd.rom",
                    "08CA8B2DBA6662E8024F9E789711C6FC",
                    "Neo Geo CD Universe BIOS",
                    SystemID.NEOGEOCD,
                    "FF3ABC59",
                    "uni-bioscd.rom",
                ),
            )
    }
}
