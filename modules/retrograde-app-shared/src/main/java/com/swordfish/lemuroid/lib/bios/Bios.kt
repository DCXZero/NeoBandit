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
) {
    fun displayName() = externalName ?: libretroFileName
}
