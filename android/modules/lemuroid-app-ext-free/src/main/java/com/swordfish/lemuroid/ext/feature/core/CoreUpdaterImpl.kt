/*
 * CoreManager.kt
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

package com.swordfish.lemuroid.ext.feature.core

import android.content.Context
import android.content.SharedPreferences
import com.swordfish.lemuroid.common.files.safeDelete
import com.swordfish.lemuroid.lib.core.CoreUpdater
import com.swordfish.lemuroid.lib.core.CoresRelease
import com.swordfish.lemuroid.lib.core.NativeLibraries
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.flow.asFlow
import kotlinx.coroutines.flow.collect
import kotlinx.coroutines.flow.onEach
import kotlinx.coroutines.withContext
import retrofit2.Retrofit
import timber.log.Timber
import java.io.File
import java.io.IOException

class CoreUpdaterImpl(
    private val directoriesManager: DirectoriesManager,
    retrofit: Retrofit,
) : CoreUpdater {
    private val coresVersion = CoresRelease.VERSION

    private val api = retrofit.create(CoreUpdater.CoreManagerApi::class.java)

    override suspend fun downloadCores(
        context: Context,
        coreIDs: List<CoreID>,
        onProgress: (done: Long, all: Long) -> Unit,
    ) {
        val sharedPreferences = SharedPreferencesHelper.getSharedPreferences(context.applicationContext)
        // NeoBandit: one core failing doesn't stop the others; the first error is reported at the end.
        var error: Throwable? = null
        val missing = coreStatus(context, coreIDs).filterValues { !it.installed }
        val sizes = missing.mapValues { it.value.sizeBytes ?: 0L }
        // Without all the sizes, it isn't known.
        val all = if (sizes.values.all { it > 0 }) sizes.values.sum() else 0L
        var before = 0L
        coreIDs.forEach { coreID ->
            runCatching {
                var assets = 0L
                val size = sizes[coreID] ?: 0L
                retrieveAssets(coreID, sharedPreferences) {
                    assets = it
                    onProgress(before + it.coerceAtMost(size), all)
                }
                retrieveFile(context, coreID) { onProgress(before + (assets + it).coerceAtMost(size), all) }
            }.onFailure { if (error == null) error = it }
            before += sizes[coreID] ?: 0L
        }
        error?.let { throw it }
    }

    override suspend fun coreStatus(
        context: Context,
        coreIDs: List<CoreID>,
    ): Map<CoreID, CoreUpdater.CoreStatus> =
        withContext(Dispatchers.IO) {
            val bundled = NativeLibraries.names(context)
            val coresDirectory = File(directoriesManager.getCoresDirectory(), coresVersion)
            val abi = NativeLibraries.runtimeAbi(context)
            val sharedPreferences = SharedPreferencesHelper.getSharedPreferences(context.applicationContext)
            coreIDs.associateWith { coreID ->
                val fileName = coreID.libretroFileName
                val isBundled = fileName in bundled
                val assetsReady = CoreID.getAssetManager(coreID).assetsReady(directoriesManager, sharedPreferences)
                val installed = (isBundled || File(coresDirectory, fileName).exists()) && assetsReady
                CoreUpdater.CoreStatus(installed, CoresRelease.downloadSize(abi, fileName), isBundled)
            }
        }

    private suspend fun retrieveFile(
        context: Context,
        coreID: CoreID,
        onDownloaded: (Long) -> Unit,
    ) {
        findBundledLibrary(context, coreID)
            ?: File(File(directoriesManager.getCoresDirectory(), coresVersion), coreID.libretroFileName)
                .takeIf { it.exists() }
            ?: downloadCore(context, coreID, onDownloaded)
    }

    private suspend fun retrieveAssets(
        coreID: CoreID,
        sharedPreferences: SharedPreferences,
        onDownloaded: (Long) -> Unit,
    ) {
        CoreID
            .getAssetManager(coreID)
            .retrieveAssetsIfNeeded(api, directoriesManager, sharedPreferences, onDownloaded)
    }

    private suspend fun downloadCore(
        context: Context,
        coreID: CoreID,
        onDownloaded: (Long) -> Unit,
    ): File {
        Timber.i("Downloading core $coreID")

        val mainCoresDirectory = directoriesManager.getCoresDirectory()
        val coresDirectory =
            File(mainCoresDirectory, coresVersion).apply {
                mkdirs()
            }

        val libFileName = coreID.libretroFileName
        val destFile = File(coresDirectory, libFileName)

        if (destFile.exists()) {
            return destFile
        }

        runCatching {
            deleteOutdatedCores(mainCoresDirectory, coresVersion)
        }
        // NeoBandit: downloads cut short by the app being closed leave their temporary file behind.
        runCatching { deleteStaleDownloads(coresDirectory) }

        val abi = NativeLibraries.runtimeAbi(context)
        // NeoBandit: a core is about twice its download once unzipped. Without room for it, fail
        // right away as out of storage, instead of filling the storage up and failing then.
        val downloadSize = CoresRelease.downloadSize(abi, libFileName)
        if (downloadSize != null && coresDirectory.usableSpace < downloadSize * 2 + MIN_FREE_BYTES) {
            throw IOException("No space left on device for $libFileName")
        }

        val url = CoresRelease.coreUrl(abi, libFileName)
        // NeoBandit: its own temporary name, as a game start and the core update may download it at once.
        val tempFile = File(coresDirectory, "$libFileName.${System.nanoTime()}.download")
        try {
            downloadZippedLibrary(url, tempFile, onDownloaded)
            if (!tempFile.renameTo(destFile)) throw IllegalStateException("Could not save $libFileName")
            return destFile
        } catch (e: Throwable) {
            // Only this download's own file: destFile may be a good copy another download just saved.
            tempFile.safeDelete()
            throw e
        }
    }

    /** Downloads a zipped core and writes the library inside it to [destFile]. */
    private suspend fun downloadZippedLibrary(
        url: String,
        destFile: File,
        onDownloaded: (Long) -> Unit,
    ) {
        val response = api.downloadZip(url)

        if (!response.isSuccessful) {
            Timber.e("Download core response was unsuccessful")
            throw Exception(response.errorBody()?.string() ?: "Download error")
        }

        withContext(Dispatchers.IO) {
            val zip = response.body() ?: throw Exception("Empty download")
            zip.use {
                while (true) {
                    val entry = it.nextEntry ?: throw Exception("No library in $url")
                    if (entry.isDirectory || !entry.name.endsWith(".so")) continue
                    destFile.outputStream().use { output ->
                        val buffer = ByteArray(64 * 1024)
                        while (true) {
                            // It can be cancelled.
                            ensureActive()
                            val count = it.read(buffer)
                            if (count < 0) break
                            output.write(buffer, 0, count)
                            onDownloaded(it.downloaded)
                        }
                    }
                    return@withContext
                }
            }
        }
    }

    private suspend fun findBundledLibrary(
        context: Context,
        coreID: CoreID,
    ): String? =
        withContext(Dispatchers.IO) {
            NativeLibraries.find(context, coreID.libretroFileName)
        }

    /** Temporary download files old enough that no download is still writing them. */
    private fun deleteStaleDownloads(coresDirectory: File) {
        val limit = System.currentTimeMillis() - STALE_DOWNLOAD_MS
        coresDirectory
            .listFiles()
            ?.filter { it.name.endsWith(".download") && it.lastModified() < limit }
            ?.forEach { it.safeDelete() }
    }

    private companion object {
        const val MIN_FREE_BYTES = 20L * 1024 * 1024
        const val STALE_DOWNLOAD_MS = 60L * 60 * 1000
    }

    private fun deleteOutdatedCores(
        mainCoresDirectory: File,
        applicationVersion: String,
    ) {
        mainCoresDirectory
            .listFiles()
            ?.filter { it.name != applicationVersion }
            ?.forEach { it.deleteRecursively() }
    }
}
