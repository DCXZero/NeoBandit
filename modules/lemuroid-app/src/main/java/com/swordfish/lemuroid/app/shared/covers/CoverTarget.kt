package com.swordfish.lemuroid.app.shared.covers

/**
 * A game's artwork: `covers/<system>/<boxarts|screenshots|titles>/<name>.png` in NeoBandit
 * (downloaded from the libretro server, which uses RetroArch's `Named_*` folder names).
 * [systemFolder] is RetroArch's/libretro's console name (used online and in RetroArch's folder),
 * [mainFolderSystem] is the ES-DE name used in the NeoBandit folder (e.g. "gba").
 * [systemDbName] and [databaseName] (libretro's name for the game, when known) are for finding the closest artwork.
 * [names] are already sanitized; the first is the exact name, the others are fallbacks without tags.
 */
data class CoverTarget(
    val systemFolder: String,
    val mainFolderSystem: String,
    val artworkType: ArtworkType,
    val names: List<String>,
    val systemDbName: String,
    val databaseName: String? = null,
) {
    val exactName: String get() = names.first()

    /** Names a file on the device may have: imported artwork can have libretro's. */
    val storedNames: List<String> get() = (names + listOfNotNull(databaseName)).distinct()
}
