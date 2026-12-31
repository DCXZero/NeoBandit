package com.swordfish.lemuroid.lib.storage

import android.content.Context
import java.io.File

class DirectoriesManager(
    private val appContext: Context,
) {
    fun getCoresDirectory(): File =
        File(appContext.filesDir, "cores").apply {
            mkdirs()
        }

    /**
     * NeoBandit: app storage on shared storage. When it's unavailable, getExternalFilesDir returns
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
     * The app's own ROMs folder (Android/data/.../ROMS), for devices without a folder picker. NeoBandit:
     * not created here, so phones don't get an empty "ROMS" folder; see [createInternalRomsDirectory].
     */
    fun getInternalRomsDirectory(): File = File(appContext.getExternalFilesDir(null), MainFolder.ROMS)

    /** [getInternalRomsDirectory], created: where the user is told to copy games (TVs without a folder picker). */
    fun createInternalRomsDirectory(): File = getInternalRomsDirectory().apply { mkdirs() }
}
