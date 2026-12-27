package com.swordfish.lemuroid.app.shared.covers

import android.content.Context
import android.net.Uri
import com.swordfish.lemuroid.app.shared.library.DownloadSettings
import com.swordfish.lemuroid.common.kotlin.writeBytesAtomic
import com.swordfish.lemuroid.lib.storage.DocumentFolder
import com.swordfish.lemuroid.lib.storage.MainFolder
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import okhttp3.OkHttpClient
import okhttp3.Request
import timber.log.Timber
import java.io.File
import java.util.Collections
import java.util.concurrent.ConcurrentHashMap

/**
 * Finds game artwork, in this order (like RetroArch):
 *  1. NeoBandit's covers folder: NeoBandit/covers/<system (ES-DE name)>/boxarts|screenshots|titles in phone
 *     storage once the NeoBandit folder is chosen, otherwise the app's private storage
 *  2. Download from libretro (server, then GitHub backup) and save it into folder 1
 * RetroArch's own covers can be copied in with "Import RetroArch Covers".
 *
 * Both folders use the same layout: covers/<system>/boxarts|screenshots|titles/<game>.png
 */
class CoverStore(
    private val appContext: Context,
) {
    data class Resolved(
        val data: Any,
        val downloaded: Boolean,
    )

    private val httpClient by lazy { OkHttpClient() }

    /** Artwork that couldn't be found or downloaded in this session, so it isn't retried on every scroll. */
    private val missing = Collections.newSetFromMap(ConcurrentHashMap<CoverTarget, Boolean>())

    private val mainFolder = MainFolder(appContext)

    /** NeoBandit/covers folder listings, cached per "<system>/<artwork folder>". */
    private val mainFolderListings = ConcurrentHashMap<String, MainFolderListing>()
    private var mainFolderListingsRoot: String? = null

    private class MainFolderListing(
        val folder: DocumentFolder?,
        val files: MutableMap<String, Uri>,
    )

    val localCoversDirectory: File
        get() = File(appContext.getExternalFilesDir(null), "covers")

    /**
     * Finds [target]'s artwork, downloading it if needed. Unless [userRequested], the download waits
     * for Wi-Fi when "Automatic downloads over Wi-Fi only" is on (asked again later).
     */
    suspend fun resolve(
        target: CoverTarget,
        userRequested: Boolean = false,
    ): Resolved? =
        withContext(Dispatchers.IO) {
            findInMainFolder(target)?.let { return@withContext Resolved(it, false) }
            findInLocalFolder(target)?.let { return@withContext Resolved(it, false) }
            // A download the user asked for tries again (the last try may have hit a network error).
            if (!userRequested && target in missing) return@withContext null
            if (!userRequested && !DownloadSettings.automaticDownloadsAllowed(appContext)) return@withContext null

            val downloaded = download(target)
            if (downloaded == null) missing.add(target)
            downloaded?.let { Resolved(it, true) }
        }

    private fun localFile(
        target: CoverTarget,
        name: String,
    ): File = File(localCoversDirectory, "${target.systemFolder}/${target.artworkType.folderName}/$name.png")

    private fun findInLocalFolder(target: CoverTarget): File? =
        target.storedNames
            .map { localFile(target, it) }
            .firstOrNull { it.exists() && it.length() > 0 }

    /** Forget cached folder listings, e.g. after covers were imported. */
    fun forgetMainFolderListings() {
        mainFolderListings.clear()
        missing.clear()
        // Shown game artwork asks again (see CoverRequest.version).
        versionState.value = versionState.value + 1
    }

    private fun mainFolderListing(target: CoverTarget): MainFolderListing? {
        val root = mainFolder.getRoot() ?: return null
        val rootValue = root.uri.toString()
        if (rootValue != mainFolderListingsRoot) {
            mainFolderListings.clear()
            mainFolderListingsRoot = rootValue
        }
        val key = "${target.mainFolderSystem}/${target.artworkType.folderName}"
        mainFolderListings[key]?.let { return it }
        val folder =
            runCatching {
                mainFolder.folder(MainFolder.COVERS, target.mainFolderSystem, target.artworkType.folderName)
            }.getOrNull()
        val files = runCatching { folder?.children()?.mapValues { it.value.uri } ?: emptyMap() }.getOrNull()
        // A listing that failed (folder briefly unavailable) isn't kept: it's tried again next time.
        if (files == null) return MainFolderListing(null, ConcurrentHashMap())
        val listing = MainFolderListing(folder, ConcurrentHashMap(files))
        return mainFolderListings.putIfAbsent(key, listing) ?: listing
    }

    private fun findInMainFolder(target: CoverTarget): Uri? {
        val listing = mainFolderListing(target) ?: return null
        return target.storedNames.firstNotNullOfOrNull { listing.files["$it.png"] }
    }

    private fun saveToMainFolder(
        target: CoverTarget,
        bytes: ByteArray,
    ): Uri? {
        val listing = mainFolderListing(target) ?: return null
        val folder = listing.folder ?: return null
        val fileName = "${target.exactName}.png"
        // One write at a time per folder: two screens asking for the same cover at once would
        // otherwise both create it ("Game.png" and "Game (1).png").
        synchronized(listing) {
            listing.files[fileName]?.let { return it }
            // Written over a copy the cached listing doesn't know about, instead of a second file.
            val existing = runCatching { folder.children()[fileName] }.getOrNull()
            return runCatching { folder.write(fileName, bytes, existing) }
                .onSuccess { listing.files[fileName] = it }
                .onFailure { Timber.w(it, "Could not store artwork $fileName in the NeoBandit folder") }
                .getOrNull()
        }
    }

    private fun download(target: CoverTarget): Any? {
        for (url in CoverUrls.candidates(appContext, target)) {
            val bytes =
                runCatching {
                    httpClient.newCall(Request.Builder().url(url).build()).execute().use { response ->
                        if (response.isSuccessful) response.body?.bytes() else null
                    }
                }.getOrNull()

            // Only real images: a Wi-Fi login page (public networks) or an error page answered with
            // "OK" would otherwise be stored as the cover for good.
            if (bytes != null && isImage(bytes)) {
                // Saved under the exact game name, as RetroArch would, even if a fallback name matched.
                saveToMainFolder(target, bytes)?.let { return it }

                val file = localFile(target, target.exactName)
                return runCatching {
                    file.parentFile?.mkdirs()
                    file.writeBytesAtomic(bytes)
                    file
                }.onFailure { Timber.w(it, "Could not store artwork $file") }.getOrNull()
            }
        }
        return null
    }

    private fun isImage(bytes: ByteArray): Boolean {
        fun startsWith(vararg prefix: Int) =
            bytes.size > prefix.size && prefix.indices.all { bytes[it] == prefix[it].toByte() }
        return startsWith(0x89, 0x50, 0x4E, 0x47) || startsWith(0xFF, 0xD8, 0xFF) ||
            (startsWith(0x52, 0x49, 0x46, 0x46) && bytes.size > 12 && String(bytes, 8, 4, Charsets.US_ASCII) == "WEBP")
    }

    companion object {
        private val versionState = kotlinx.coroutines.flow.MutableStateFlow(0)

        /** Goes up whenever covers are added in bulk; game images reload when it changes. */
        val version: kotlinx.coroutines.flow.StateFlow<Int> = versionState

        @Volatile
        private var instance: CoverStore? = null

        fun get(context: Context): CoverStore =
            instance ?: synchronized(this) {
                instance ?: CoverStore(context.applicationContext).also { instance = it }
            }
    }
}
