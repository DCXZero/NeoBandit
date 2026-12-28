package com.swordfish.lemuroid.lib.saves

import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import com.swordfish.lemuroid.lib.nativelib.NativeSaves
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import timber.log.Timber
import java.io.File

/**
 * Moves battery saves and states left in app storage (Android/data/.../saves and states/<core>)
 * into the SAVES folder, for every game in the library. This empties the copies older versions
 * kept there and anything saved while the folder couldn't be reached. Only Lemuroid's own files
 * are touched: files cores write themselves (PSP, DOS...) stay in app storage.
 */
class SavesFallbackMover(
    private val directoriesManager: DirectoriesManager,
    private val retrogradeDatabase: RetrogradeDatabase,
    private val savesManager: SavesManager,
    private val statesManager: StatesManager,
) {
    suspend fun moveAll() =
        withContext(Dispatchers.IO) {
            val gameDao = retrogradeDatabase.gameDao()

            val saveStems =
                directoriesManager
                    .getSavesDirectory()
                    .listFiles()
                    ?.filter { it.isFile && it.name.endsWith(SRM) }
                    ?.map { it.name.removeSuffix(SRM) }
                    .orEmpty()
            for (stem in saveStems) {
                runCatching {
                    gameDao
                        .selectByFileStem(stem)
                        .filter { it.fileName.substringBeforeLast(".") == stem }
                        // Games of different systems can share a name: whose save it is can't be told,
                        // so it stays until one of them is played (which then takes it).
                        .singleOrNull()
                        ?.let { savesManager.moveFallbackToFolder(it) }
                }.onFailure { Timber.w(it, "Could not move save $stem") }
            }

            val coreFolders =
                directoriesManager
                    .getStatesDirectory()
                    .listFiles()
                    ?.filter { it.isDirectory }
                    .orEmpty()
            for (coreFolder in coreFolders) {
                val stems =
                    coreFolder
                        .listFiles()
                        ?.mapNotNull { stateStem(it) }
                        ?.toSet()
                        .orEmpty()
                for (stem in stems) {
                    runCatching {
                        gameDao
                            .selectByFileStem(stem)
                            .filter { it.fileName.substringBeforeLast(".") == stem }
                            .singleOrNull()
                            ?.let { statesManager.moveFallbackToFolder(it, coreFolder.name) }
                    }.onFailure { Timber.w(it, "Could not move states of $stem") }
                }
            }
        }

    /** "Game.state2.metadata" / "Game.state.auto" -> "Game" (the ROM's name without extension). */
    private fun stateStem(file: File): String? = NativeSaves.stateStem(file.name)

    companion object {
        private const val SRM = ".srm"
    }
}
