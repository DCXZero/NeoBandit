package com.swordfish.lemuroid.lib.bios

import com.swordfish.lemuroid.common.kotlin.writeToFile
import com.swordfish.lemuroid.lib.library.SystemCoreConfig
import com.swordfish.lemuroid.lib.library.SystemID
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.nativelib.SharedNative
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import com.swordfish.lemuroid.lib.storage.StorageFile
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import kotlinx.serialization.Serializable
import kotlinx.serialization.json.Json
import timber.log.Timber
import java.io.File
import java.io.InputStream

/**
 * The BIOS files the cores need. NeoBandit: the list and the matching are shared C++
 * (native/shared/src/bios); this copies the files the scan finds.
 */
class BiosManager(
    private val directoriesManager: DirectoriesManager,
) {
    private fun systemDirectory() = directoriesManager.getSystemDirectory().absolutePath

    fun getMissingBiosFiles(
        coreConfig: SystemCoreConfig,
        game: Game,
    ): List<String> =
        nativeMissingBiosFiles(game.systemId, coreConfig.coreID.name, game.title, systemDirectory()).toList()

    fun deleteBiosBefore(timestampMs: Long) {
        Timber.i("Pruning old bios files")
        nativeDeleteBiosBefore(systemDirectory(), timestampMs)
    }

    @Deprecated("Use the suspend variant")
    fun getBiosInfo(): BiosInfo {
        val listed = nativeListed(systemDirectory()).toList().chunked(2)
        val (present, missing) = listed.partition { (_, found) -> found == 1 }
        return BiosInfo(
            present.map { (index) -> SUPPORTED_BIOS[index] },
            missing.map { (index) -> SUPPORTED_BIOS[index] },
        )
    }

    suspend fun getBiosInfoAsync(): BiosInfo =
        withContext(Dispatchers.IO) {
            @Suppress("DEPRECATION")
            getBiosInfo()
        }

    fun tryAddBiosAfter(
        storageFile: StorageFile,
        inputStream: InputStream,
        timestampMs: Long,
    ): Boolean {
        val match = find(storageFile) ?: return false
        val bios = SUPPORTED_BIOS[match[0]]

        Timber.i("Importing bios file: $bios")

        val path = nativePlanImport(systemDirectory(), match[0], match[1] == 1, timestampMs)
        if (path == null) {
            Timber.d("Bios file already present. Updated last modification date.")
            return true
        }

        Timber.d("Bios file not available. Copying new file.")
        val biosFile = File(path)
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
        return true
    }

    private fun find(storageFile: StorageFile): IntArray? =
        nativeFind(storageFile.name, storageFile.size, storageFile.crc)

    /**
     * NeoBandit: whether [storageFile] is a BIOS NeoBandit knows, by CRC or by its standard name.
     * Such a file in the ROMs folder is imported as a BIOS and not listed as a game.
     */
    fun isKnownBios(storageFile: StorageFile): Boolean = find(storageFile) != null

    /**
     * NeoBandit: whether a file named [name] of [size] bytes is a BIOS by its name, without reading it
     * (for files already in the library, checked on every scan).
     */
    fun isKnownBiosName(
        name: String,
        size: Long,
    ): Boolean = nativeIsKnownBiosName(name, size)

    data class BiosInfo(
        val detected: List<Bios>,
        val notDetected: List<Bios>,
    )

    @Serializable
    private class BiosData(
        val libretroFileName: String,
        val md5: String,
        val description: String,
        val systemId: String,
        val externalCRC32: String?,
        val externalName: String?,
        val aliases: List<String>,
        val sizes: List<Long>?,
    )

    companion object {
        init {
            SharedNative.load()
        }

        private val SUPPORTED_BIOS: List<Bios> by lazy {
            Json.decodeFromString<List<BiosData>>(nativeBiosJson()).map {
                Bios(
                    libretroFileName = it.libretroFileName,
                    md5 = it.md5,
                    description = it.description,
                    systemID = SystemID.valueOf(it.systemId),
                    externalCRC32 = it.externalCRC32,
                    externalName = it.externalName,
                    aliases = it.aliases,
                    sizes = it.sizes?.toSet(),
                )
            }
        }

        @JvmStatic private external fun nativeBiosJson(): String

        @JvmStatic private external fun nativeFind(
            name: String,
            size: Long,
            crc: String?,
        ): IntArray?

        @JvmStatic private external fun nativeIsKnownBiosName(
            name: String,
            size: Long,
        ): Boolean

        @JvmStatic private external fun nativeMissingBiosFiles(
            systemDbName: String,
            coreId: String,
            gameTitle: String,
            systemDirectory: String,
        ): Array<String>

        @JvmStatic private external fun nativeListed(systemDirectory: String): IntArray

        @JvmStatic private external fun nativeDeleteBiosBefore(
            systemDirectory: String,
            timestampMs: Long,
        )

        @JvmStatic private external fun nativePlanImport(
            systemDirectory: String,
            index: Int,
            byCrc: Boolean,
            timestampMs: Long,
        ): String?
    }
}
