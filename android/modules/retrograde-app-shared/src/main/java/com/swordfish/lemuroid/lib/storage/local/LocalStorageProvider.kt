/*
 * LocalGameLibraryProvider.kt
 *
 * Copyright (C) 2017 Retrograde Project
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

package com.swordfish.lemuroid.lib.storage.local

import android.content.Context
import android.net.Uri
import android.os.ParcelFileDescriptor
import androidx.core.net.toUri
import com.swordfish.lemuroid.common.kotlin.isZipped
import com.swordfish.lemuroid.lib.R
import com.swordfish.lemuroid.lib.library.db.entity.DataFile
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.lemuroid.lib.storage.BaseStorageFile
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import com.swordfish.lemuroid.lib.storage.RomFiles
import com.swordfish.lemuroid.lib.storage.StorageFile
import com.swordfish.lemuroid.lib.storage.StorageProvider
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.flow
import kotlinx.coroutines.flow.flowOf
import java.io.File
import java.io.InputStream

class LocalStorageProvider(
    private val context: Context,
    private val directoriesManager: DirectoriesManager,
) : StorageProvider {
    override val id: String = "local"

    override val name: String = context.getString(R.string.local_storage)

    override val uriSchemes = listOf("file")

    override val enabledByDefault = true

    override fun listBaseStorageFiles(): Flow<List<BaseStorageFile>> {
        val externalFolder = getExternalFolder()
        val root = externalFolder ?: directoriesManager.getInternalRomsDirectory()
        // NeoBandit: the app's own roms folder only exists where the user was told to copy games into
        // it (TVs without a folder picker): missing, it simply holds no games. A missing external
        // folder still stops the scan (see walkDirectory).
        if (externalFolder == null && !root.exists()) return flowOf(emptyList())
        return walkDirectory(root)
    }

    override fun getStorageFile(baseStorageFile: BaseStorageFile): StorageFile? =
        DocumentFileParser.parseDocumentFile(context, baseStorageFile)

    private fun getExternalFolder(): File? {
        val prefString = context.getString(R.string.pref_key_legacy_external_folder)
        val preferenceManager = SharedPreferencesHelper.getLegacySharedPreferences(context)
        return preferenceManager.getString(prefString, null)?.let { File(it) }
    }

    private fun walkDirectory(rootDirectory: File): Flow<List<BaseStorageFile>> =
        flow {
            val directories = mutableListOf(rootDirectory)

            while (directories.isNotEmpty()) {
                val directory = directories.removeAt(0)
                // NeoBandit: an unreadable folder (unmounted storage, folder removed) must stop the
                // scan rather than look empty, or the library would be emptied.
                val listed =
                    directory.listFiles()
                        ?: throw java.io.IOException("Could not list ${directory.path}")
                val groups =
                    listed
                        .filterNot { it.name.startsWith(".") }
                        .groupBy { it.isDirectory }

                val newDirectories = groups[true] ?: listOf()
                val newFiles = groups[false] ?: listOf()

                directories.addAll(newDirectories)
                emit((newFiles.map { BaseStorageFile(it.name, it.length(), it.toUri(), it.path) }))
            }
        }

    // There is no need to handle anything. Data file have to be in the same directory for detection we expect them
    // to still be there.
    private fun getDataFile(dataFile: DataFile): File {
        val dataFilePath = Uri.parse(dataFile.fileUri).path
        return File(dataFilePath)
    }

    override fun getGameRomFiles(
        game: Game,
        dataFiles: List<DataFile>,
    ): RomFiles {
        val gameFile = File(Uri.parse(game.fileUri).path!!)
        // A ROM inside a zip: pass the zip and the ROM's name; LibretroDroid unzips it in memory.
        val archiveEntry = game.fileName.takeIf { gameFile.isZipped() && gameFile.name != it }
        val files = listOf(gameFile) + dataFiles.map { getDataFile(it) }
        return RomFiles.Virtual(
            files.map { file ->
                RomFiles.Virtual.Entry(
                    "${RomFiles.VIRTUAL_FILE_PATH}/${file.name}",
                    ParcelFileDescriptor.open(file, ParcelFileDescriptor.MODE_READ_ONLY),
                )
            } + RomFiles.otherArcadeZips(context, game),
            archiveEntry,
        )
    }

    override fun getInputStream(uri: Uri): InputStream = File(uri.path).inputStream()
}
