package com.swordfish.lemuroid.lib.bios

import com.swordfish.lemuroid.lib.library.SystemID

data class Bios(
    val libretroFileName: String,
    val md5: String,
    val description: String,
    val systemID: SystemID,
    val externalCRC32: String? = null,
    val externalName: String? = null,
    /** NeoBandit: other names the same file goes by (other emulators' names for it). */
    val aliases: List<String> = emptyList(),
    /**
     * NeoBandit: the sizes a good dump has, when known. A file matched by name only (its checksum
     * unknown) must have one of them, so an unrelated file with a common name ("firmware.bin") isn't taken.
     */
    val sizes: Set<Long>? = null,
    val need: Need = Need.Required,
) {
    /** NeoBandit: as in native/shared/src/bios/bios.h. */
    enum class Need {
        /** Its games don't start without it. */
        Required,

        /** The core has a stand-in that runs fewer games. */
        Recommended,

        /** Only for the console's own start-up screen. */
        Optional,
    }

    fun displayName() = externalName ?: libretroFileName
}
