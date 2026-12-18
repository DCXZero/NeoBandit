package com.swordfish.lemuroid.lib.bios

import com.swordfish.lemuroid.lib.library.SystemID

data class Bios(
    val libretroFileName: String,
    val md5: String,
    val description: String,
    val systemID: SystemID,
    val externalCRC32: String? = null,
    val externalName: String? = null,
    /** Lemuroid-S: other names the same file goes by (other emulators' names for it). */
    val aliases: List<String> = emptyList(),
    /**
     * Lemuroid-S: the sizes a good dump has, when known. A file matched by name only (its checksum
     * unknown) must have one of them, so an unrelated file with a common name ("firmware.bin") isn't taken.
     */
    val sizes: Set<Long>? = null,
) {
    fun displayName() = externalName ?: libretroFileName
}
