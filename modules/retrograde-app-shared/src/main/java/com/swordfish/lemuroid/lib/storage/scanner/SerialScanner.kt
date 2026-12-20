package com.swordfish.lemuroid.lib.storage.scanner

import com.swordfish.lemuroid.lib.library.SystemID
import com.swordfish.lemuroid.lib.nativelib.SharedNative
import timber.log.Timber
import java.io.InputStream

/**
 * Reads the serial and system of disc and 3DS games from their first bytes. Lemuroid-S: the parsing
 * is shared C++ (native/shared/src/scanner/serialscanner.cpp); this reads the bytes it needs.
 */
object SerialScanner {
    init {
        SharedNative.load()
    }

    data class DiskInfo(
        val serial: String?,
        val systemID: SystemID?,
    )

    fun extractInfo(
        fileName: String,
        inputStream: InputStream,
    ): DiskInfo {
        Timber.d("Extracting disk info for $fileName")
        return inputStream.use {
            val needed = nativeBytesNeeded(fileName)
            if (needed <= 0) return DiskInfo(null, null)

            val data = ByteArray(needed)
            var size = 0
            while (size < needed) {
                val read = it.read(data, size, needed - size)
                if (read < 0) break
                size += read
            }

            val (serial, systemId) = nativeExtractInfo(fileName, data, size)
            DiskInfo(serial, SystemID.entries.firstOrNull { system -> system.dbname == systemId })
        }
    }

    private external fun nativeBytesNeeded(fileName: String): Int

    /** { serial, system's database name }, each null when unknown. */
    private external fun nativeExtractInfo(
        fileName: String,
        data: ByteArray,
        size: Int,
    ): Array<String?>
}
