package com.swordfish.lemuroid.lib.storage

import android.content.Context
import android.net.Uri
import android.provider.DocumentsContract
import com.swordfish.lemuroid.lib.R
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.SystemID
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper

/**
 * Lemuroid-S's main folder in phone storage ("Lemuroid-S"), laid out like RetroArch's:
 *
 *   Lemuroid-S/ROMS/<system>/      ROMs, one folder per system (ES-DE names), if chosen
 *   Lemuroid-S/saves/<system>/     in-game (battery) saves, <rom name>.srm
 *   Lemuroid-S/states/<system>/    save states
 *   Lemuroid-S/covers/<system>/boxarts|screenshots|titles/
 *   Lemuroid-S/cheats/<system>/    cheat files, <game>.cht
 *
 * The user picks it once with Android's folder picker; without full file access Android doesn't let
 * apps create folders in storage root on their own.
 */
class MainFolder(
    private val appContext: Context,
) {
    private fun preferences() = SharedPreferencesHelper.getSharedPreferences(appContext)

    fun isSet(): Boolean = getRoot() != null

    enum class Access {
        /** Never chosen: the first-run setup asks for it. */
        NOT_SET,
        OK,

        /** Chosen before but Android no longer lets Lemuroid-S in (revoked, moved, renamed, deleted...). */
        LOST,
    }

    /** Whether the Lemuroid-S folder can be used right now. Quick (one small query), but not for the UI thread loop. */
    fun checkAccess(): Access {
        val root = getRoot() ?: return Access.NOT_SET
        val tree = getTreeUri()?.let { Uri.parse(it) }
        val hasPermission =
            appContext.contentResolver.persistedUriPermissions.any {
                (tree == null || it.uri == tree) && it.isReadPermission && it.isWritePermission
            }
        if (!hasPermission) return Access.LOST
        val exists =
            runCatching {
                appContext.contentResolver
                    .query(
                        root.uri,
                        arrayOf(DocumentsContract.Document.COLUMN_MIME_TYPE),
                        null,
                        null,
                        null,
                    )?.use { it.moveToFirst() && it.getString(0) == DocumentsContract.Document.MIME_TYPE_DIR } == true
            }.getOrDefault(false)
        return if (exists) Access.OK else Access.LOST
    }

    fun getRoot(): DocumentFolder? {
        val value = preferences().getString(appContext.getString(R.string.pref_key_main_folder), null) ?: return null
        return DocumentFolder(appContext.contentResolver, Uri.parse(value))
    }

    /** The tree uri Android granted permission for (kept when other folder permissions are released). */
    fun getTreeUri(): String? = preferences().getString(appContext.getString(R.string.pref_key_main_folder_tree), null)

    /**
     * Uses the folder picked by the user. If it isn't called "Lemuroid-S", a "Lemuroid-S" folder is
     * found or created inside it. Returns false if the folder can't be used.
     */
    fun setFromPickedTree(treeUri: Uri): Boolean {
        val pickedUri =
            DocumentsContract.buildDocumentUriUsingTree(
                treeUri,
                DocumentsContract.getTreeDocumentId(treeUri),
            )
        val picked = DocumentFolder(appContext.contentResolver, pickedUri)
        val pickedName = displayName(appContext, pickedUri)

        val root =
            if (pickedName == FOLDER_NAME) {
                picked
            } else {
                runCatching { picked.subFolder(FOLDER_NAME) }.getOrNull()
            } ?: return false

        DocumentFolder.clearKnownFolders()
        preferences()
            .edit()
            .putString(appContext.getString(R.string.pref_key_main_folder), root.uri.toString())
            .putString(appContext.getString(R.string.pref_key_main_folder_tree), treeUri.toString())
            .apply()
        ensureNoMedia()
        return true
    }

    /**
     * Lemuroid-S: puts an empty ".nomedia" file in the Lemuroid-S folder, so covers, screenshots and
     * game files inside it (and in all its subfolders) don't show up in Gallery or music apps. One
     * file is enough: Android applies it to every folder below. Done once per folder: some storage
     * providers hide dot files from listings, and creating it again would leave ".nomedia (1)" copies.
     */
    fun ensureNoMedia() {
        val root = getRoot() ?: return
        ensureNoMedia(appContext, root, PREF_NOMEDIA_DONE)
    }

    /**
     * Older test builds could create duplicate folders like "gba (1)". Moves their files into the
     * original folder and removes the duplicate. Only for folders Lemuroid-S manages (thumbnails,
     * saves, states), never ROMs.
     */
    fun mergeDuplicateFolders() {
        val root = getRoot() ?: return
        for (name in listOf(COVERS, SAVES, STATES)) {
            val folder = runCatching { root.subFolder(name, create = false) }.getOrNull() ?: continue
            runCatching { mergeDuplicates(folder, depth = 0) }
        }
    }

    private fun mergeDuplicates(
        folder: DocumentFolder,
        depth: Int,
    ) {
        val children = folder.children()
        for (duplicate in children.values.filter { it.isDirectory }) {
            val baseName = DUPLICATE_NAME.matchEntire(duplicate.name)?.groupValues?.get(1) ?: continue
            val original = children[baseName]?.takeIf { it.isDirectory } ?: continue
            val complete =
                copyMissing(
                    DocumentFolder(appContext.contentResolver, duplicate.uri),
                    DocumentFolder(appContext.contentResolver, original.uri),
                )
            // Only once everything in it is safe in the original folder.
            if (complete) folder.delete(duplicate)
        }
        if (depth >= MAX_MERGE_DEPTH) return
        folder
            .children()
            .values
            .filter { it.isDirectory }
            .forEach { mergeDuplicates(DocumentFolder(appContext.contentResolver, it.uri), depth + 1) }
    }

    /**
     * Copies [from]'s files into [to]: missing ones, and newer ones (the older copy is kept as a
     * backup). Returns false if anything couldn't be copied, so the duplicate isn't deleted.
     */
    private fun copyMissing(
        from: DocumentFolder,
        to: DocumentFolder,
    ): Boolean {
        var complete = true
        val existing = to.children()
        for (child in from.children().values) {
            val copied =
                runCatching {
                    if (child.isDirectory) {
                        val target = to.subFolder(child.name) ?: return@runCatching false
                        copyMissing(DocumentFolder(appContext.contentResolver, child.uri), target)
                    } else {
                        val current = existing[child.name]
                        if (current != null && current.lastModified >= child.lastModified) return@runCatching true
                        val data = from.read(child) ?: return@runCatching false
                        if (current != null) {
                            val backupName =
                                generateSequence(
                                    1,
                                ) { it + 1 }.map { "${child.name}.backup$it" }.first { it !in existing }
                            if (!to.rename(current, backupName)) return@runCatching false
                        }
                        // Lemuroid-S: if the rename fell back to a copy, the old file is still there and
                        // is overwritten in place (creating it again gave "name (1)").
                        to.write(child.name, data, if (current != null) to.children()[child.name] else null)
                        true
                    }
                }.getOrDefault(false)
            if (!copied) complete = false
        }
        return complete
    }

    fun folder(
        vararg path: String,
        create: Boolean = true,
    ): DocumentFolder? {
        val root = getRoot() ?: return null
        return runCatching { root.subFolder(path.toList(), create) }.getOrNull()
    }

    companion object {
        const val FOLDER_NAME = "Lemuroid-S"
        private const val NOMEDIA = ".nomedia"
        private const val PREF_NOMEDIA_DONE = "main_folder_nomedia_done"
        private val DUPLICATE_NAME = Regex("""^(.+) \(\d+\)$""")
        private const val MAX_MERGE_DEPTH = 2

        /**
         * Lemuroid-S: in capitals since 1.1.3. A "roms" folder made by earlier versions keeps being
         * used as it is (folders are found ignoring case): renaming it would change every game's
         * address, and the library would see them as new games (favorites and recents lost).
         */
        const val ROMS = "ROMS"
        const val BIOS = "bios"
        const val SAVES = "saves"
        const val STATES = "states"
        const val COVERS = "covers"
        const val CHEATS = "cheats"

        /** ROM folder names per system, following ES-DE's naming. */
        val SYSTEM_FOLDERS: Map<SystemID, String> =
            mapOf(
                SystemID.ATARI2600 to "atari2600",
                SystemID.ATARI7800 to "atari7800",
                SystemID.LYNX to "atarilynx",
                SystemID.NES to "nes",
                SystemID.SNES to "snes",
                SystemID.GB to "gb",
                SystemID.GBC to "gbc",
                SystemID.GBA to "gba",
                SystemID.GENESIS to "genesis",
                SystemID.SEGACD to "segacd",
                SystemID.SMS to "mastersystem",
                SystemID.GG to "gamegear",
                SystemID.N64 to "n64",
                SystemID.PSX to "psx",
                SystemID.PSP to "psp",
                SystemID.FBNEO to "fbneo",
                SystemID.MAME2003PLUS to "mame",
                SystemID.NDS to "nds",
                SystemID.PC_ENGINE to "pcengine",
                SystemID.NGP to "ngp",
                SystemID.NGC to "ngpc",
                SystemID.WS to "wonderswan",
                SystemID.WSC to "wonderswancolor",
                SystemID.DOS to "dos",
                SystemID.NINTENDO_3DS to "n3ds",
                SystemID.SG1000 to "sg-1000",
                SystemID.SEGA32X to "sega32x",
                SystemID.ATARI5200 to "atari5200",
                SystemID.DREAMCAST to "dreamcast",
                SystemID.NEOGEOCD to "neogeocd",
                SystemID.VIRTUALBOY to "virtualboy",
                SystemID.POKEMINI to "pokemini",
                SystemID.VECTREX to "vectrex",
                SystemID.COLECOVISION to "colecovision",
                SystemID.INTELLIVISION to "intellivision",
            )

        /**
         * Lemuroid-S: names of the system folders created inside the ROMs folder (Lemuroid-S/ROMS or a
         * custom one): ES-DE's names, capitalized for reading ("GBA", "FBNeo", "MasterSystem").
         * Folders made by earlier versions in lowercase keep working as they are: system folders are
         * recognized ignoring case. Saves, states, covers and cheats keep [SYSTEM_FOLDERS] (lowercase),
         * so existing files and Google Drive save sync aren't affected.
         */
        val ROM_FOLDERS: Map<SystemID, String> =
            mapOf(
                SystemID.ATARI2600 to "Atari2600",
                SystemID.ATARI7800 to "Atari7800",
                SystemID.LYNX to "AtariLynx",
                SystemID.NES to "NES",
                SystemID.SNES to "SNES",
                SystemID.GB to "GB",
                SystemID.GBC to "GBC",
                SystemID.GBA to "GBA",
                SystemID.GENESIS to "Genesis",
                SystemID.SEGACD to "SegaCD",
                SystemID.SMS to "MasterSystem",
                SystemID.GG to "GameGear",
                SystemID.N64 to "N64",
                SystemID.PSX to "PSX",
                SystemID.PSP to "PSP",
                SystemID.FBNEO to "FBNeo",
                SystemID.MAME2003PLUS to "MAME",
                SystemID.NDS to "NDS",
                SystemID.PC_ENGINE to "PCEngine",
                SystemID.NGP to "NGP",
                SystemID.NGC to "NGPC",
                SystemID.WS to "WonderSwan",
                SystemID.WSC to "WonderSwanColor",
                SystemID.DOS to "DOS",
                SystemID.NINTENDO_3DS to "N3DS",
                SystemID.SG1000 to "SG-1000",
                SystemID.SEGA32X to "Sega32X",
                SystemID.ATARI5200 to "Atari5200",
                SystemID.DREAMCAST to "Dreamcast",
                SystemID.NEOGEOCD to "NeoGeoCD",
                SystemID.VIRTUALBOY to "VirtualBoy",
                SystemID.POKEMINI to "PokeMini",
                SystemID.VECTREX to "Vectrex",
                SystemID.COLECOVISION to "ColecoVision",
                SystemID.INTELLIVISION to "Intellivision",
            )

        /**
         * Lemuroid-S: puts an empty ".nomedia" file in [folder] once (remembered under [prefKey] for
         * that folder), so media apps skip it and everything below it.
         */
        fun ensureNoMedia(
            context: Context,
            folder: DocumentFolder,
            prefKey: String,
        ) {
            val preferences = SharedPreferencesHelper.getSharedPreferences(context)
            if (preferences.getString(prefKey, null) == folder.uri.toString()) return
            runCatching {
                if (NOMEDIA !in folder.children()) folder.write(NOMEDIA, ByteArray(0), null)
                preferences.edit().putString(prefKey, folder.uri.toString()).apply()
            }
        }

        /** ES-DE folder name for a system id (as stored in games), e.g. "md" -> "genesis". */
        fun systemFolderName(systemDbName: String): String {
            val systemId = SystemID.values().firstOrNull { it.dbname == systemDbName }
            return systemId?.let { SYSTEM_FOLDERS[it] } ?: systemDbName
        }

        /** Lemuroid-S: ROM folders of the systems shown in the app (hidden ones get no folder). */
        fun visibleRomFolders(): List<String> =
            ROM_FOLDERS.filterKeys { it !in GameSystem.HIDDEN_SYSTEMS }.values.toList()

        /**
         * Creates the system subfolders that are missing in [romsFolder] (never touches existing files),
         * so systems added in new versions get their folder too. With [onlyIfOrganized], a folder that
         * has files but no system folders yet (e.g. a user's own flat ROMs folder) is left alone.
         */
        fun createMissingSystemFolders(
            romsFolder: DocumentFolder,
            onlyIfOrganized: Boolean = false,
        ) {
            val existing = romsFolder.children()
            // Lemuroid-S: ignoring case, so lowercase folders from earlier versions count.
            val existingNames =
                existing.values
                    .filter { it.isDirectory }
                    .map { it.name.lowercase() }
                    .toSet()
            val hasSystemFolders = ROM_FOLDERS.values.any { it.lowercase() in existingNames }
            if (onlyIfOrganized && existing.isNotEmpty() && !hasSystemFolders) return
            visibleRomFolders()
                .filter { it.lowercase() !in existingNames }
                .sorted()
                .forEach { runCatching { romsFolder.subFolder(it) } }
        }

        /** Display name of a folder, for both picked trees and subfolders inside them. */
        fun displayName(
            context: Context,
            uri: Uri,
        ): String? {
            val documentUri =
                if (DocumentsContract.isDocumentUri(context, uri)) {
                    uri
                } else {
                    DocumentsContract.buildDocumentUriUsingTree(uri, DocumentsContract.getTreeDocumentId(uri))
                }
            val projection = arrayOf(DocumentsContract.Document.COLUMN_DISPLAY_NAME)
            return runCatching {
                context.contentResolver.query(documentUri, projection, null, null, null)?.use { cursor ->
                    if (cursor.moveToFirst()) cursor.getString(0) else null
                }
            }.getOrNull()
        }
    }
}
