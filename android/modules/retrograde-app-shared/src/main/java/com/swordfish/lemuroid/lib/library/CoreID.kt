package com.swordfish.lemuroid.lib.library

import android.content.SharedPreferences
import com.swordfish.lemuroid.lib.core.CoreUpdater
import com.swordfish.lemuroid.lib.core.assetsmanager.NoAssetsManager
import com.swordfish.lemuroid.lib.core.assetsmanager.PPSSPPAssetsManager
import com.swordfish.lemuroid.lib.nativelib.NativeCatalog
import com.swordfish.lemuroid.lib.storage.DirectoriesManager

/**
 * The cores. NeoBandit: their details are in the shared C++ catalog
 * (native/shared/src/catalog/systems.cpp); the names here must match its core ids.
 */
enum class CoreID {
    STELLA,
    FCEUMM,
    SNES9X,
    GENESIS_PLUS_GX,
    GAMBATTE,
    MGBA,
    MUPEN64_PLUS_NEXT,
    PCSX_REARMED,
    PPSSPP,
    FBNEO,
    MAME2003PLUS,
    MELONDS,
    HANDY,
    MEDNAFEN_PCE_FAST,
    PROSYSTEM,
    MEDNAFEN_NGP,
    MEDNAFEN_WSWAN,
    CITRA,
    DOSBOX_PURE,
    PICODRIVE,
    A5200,
    FLYCAST,
    NEOCD,
    MEDNAFEN_VB,
    POKEMINI,
    VECX,
    GEARCOLECO,
    FREEINTV,
    ;

    val coreName: String get() = NativeCatalog.core(this).coreName
    val coreDisplayName: String get() = NativeCatalog.core(this).displayName
    val libretroFileName: String get() = NativeCatalog.core(this).libretroFileName

    companion object {
        fun getAssetManager(coreID: CoreID): AssetsManager =
            when (coreID) {
                PPSSPP -> PPSSPPAssetsManager()
                else -> NoAssetsManager()
            }
    }

    interface AssetsManager {
        suspend fun retrieveAssetsIfNeeded(
            coreUpdaterApi: CoreUpdater.CoreManagerApi,
            directoriesManager: DirectoriesManager,
            sharedPreferences: SharedPreferences,
            /** With how many bytes are here. */
            onDownloaded: (Long) -> Unit = {},
        )

        suspend fun clearAssets(directoriesManager: DirectoriesManager)

        /** NeoBandit: whether the core's extra files are in place (a core without them isn't ready). */
        suspend fun assetsReady(
            directoriesManager: DirectoriesManager,
            sharedPreferences: SharedPreferences,
        ): Boolean = true
    }
}

fun findByName(query: String): CoreID? = CoreID.values().firstOrNull { it.coreName == query }
