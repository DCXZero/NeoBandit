package com.swordfish.lemuroid.lib.library

import com.swordfish.lemuroid.lib.nativelib.NativeLibraryScan
import com.swordfish.lemuroid.lib.storage.BaseStorageFile
import com.swordfish.lemuroid.lib.storage.GroupedStorageFiles
import com.swordfish.lemuroid.lib.storage.StorageProvider

/**
 * Merges files which belong to the same game: bin/cue and gdi files and m3u playlists. The rules
 * are in shared C++ (native/shared/src/library/filegroups.cpp); this reads the list files.
 */
object StorageFilesMerger {
    fun mergeDataFiles(
        storageProvider: StorageProvider,
        files: List<BaseStorageFile>,
    ): List<GroupedStorageFiles> {
        val contents =
            files.map { file ->
                if (!NativeLibraryScan.isListFile(file.name) || file.size > MAX_LIST_SIZE) return@map null
                runCatching {
                    storageProvider.getInputStream(file.uri)?.use { it.readBytes().toString(Charsets.UTF_8) }
                }.getOrNull()
            }
        return NativeLibraryScan
            .mergeFiles(files.map { it.name }, contents)
            .map { (primary, data) -> GroupedStorageFiles(files[primary], data.map { files[it] }) }
    }

    /** Track lists and playlists are a few KB; anything this big isn't one. */
    private const val MAX_LIST_SIZE = 4L * 1024 * 1024
}
