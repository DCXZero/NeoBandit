package com.swordfish.lemuroid.lib.storage

import android.content.Context
import java.io.File

class DirectoriesManager(
    private val appContext: Context,
) {
    /** Lemuroid-S: a file packed in the app's assets (the "full" APK includes core support files), or null. */
    fun openBundledAsset(name: String): java.io.InputStream? = runCatching { appContext.assets.open(name) }.getOrNull()

    @Deprecated("Use the external states directory")
    fun getInternalStatesDirectory(): File =
        File(appContext.filesDir, "states").apply {
            mkdirs()
        }

    fun getCoresDirectory(): File =
        File(appContext.filesDir, "cores").apply {
            mkdirs()
        }

    /**
     * Lemuroid-S: app storage on shared storage. When it's unavailable, getExternalFilesDir returns
     * null and File(null, "saves") became the relative path "saves": fail instead.
     */
    private fun externalFilesDir(): File =
        appContext.getExternalFilesDir(null) ?: throw java.io.IOException("App storage is unavailable")

    fun getSystemDirectory(): File =
        File(appContext.filesDir, "system").apply {
            mkdirs()
        }

    fun getStatesDirectory(): File =
        File(externalFilesDir(), "states").apply {
            mkdirs()
        }

    fun getStatesPreviewDirectory(): File =
        File(externalFilesDir(), "state-previews").apply {
            mkdirs()
        }

    fun getSavesDirectory(): File =
        File(externalFilesDir(), "saves").apply {
            mkdirs()
        }

    /**
     * The app's own ROMs folder (Android/data/.../roms), for devices without a folder picker. Lemuroid-S:
     * not created here, so phones don't get an empty "roms" folder; see [createInternalRomsDirectory].
     */
    fun getInternalRomsDirectory(): File = File(appContext.getExternalFilesDir(null), "roms")

    /** [getInternalRomsDirectory], created: where the user is told to copy games (TVs without a folder picker). */
    fun createInternalRomsDirectory(): File = getInternalRomsDirectory().apply { mkdirs() }
}
