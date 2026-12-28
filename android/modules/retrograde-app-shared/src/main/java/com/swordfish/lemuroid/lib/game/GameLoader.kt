/*
 * GameLoader.kt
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

package com.swordfish.lemuroid.lib.game

import android.content.Context
import android.os.Build
import com.swordfish.lemuroid.lib.bios.BiosManager
import com.swordfish.lemuroid.lib.core.CoreVariable
import com.swordfish.lemuroid.lib.core.CoreVariablesManager
import com.swordfish.lemuroid.lib.core.NativeLibraries
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.LemuroidLibrary
import com.swordfish.lemuroid.lib.library.SystemCoreConfig
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.saves.AutoSaveStartGuard
import com.swordfish.lemuroid.lib.saves.CoreSaveFolders
import com.swordfish.lemuroid.lib.saves.CoreSavesBackup
import com.swordfish.lemuroid.lib.saves.CorruptStateException
import com.swordfish.lemuroid.lib.saves.SaveState
import com.swordfish.lemuroid.lib.saves.SavesCoherencyEngine
import com.swordfish.lemuroid.lib.saves.SavesManager
import com.swordfish.lemuroid.lib.saves.ShaderCaches
import com.swordfish.lemuroid.lib.saves.StatesManager
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import com.swordfish.lemuroid.lib.storage.RomFiles
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.flow
import timber.log.Timber
import java.io.File

class GameLoader(
    private val lemuroidLibrary: LemuroidLibrary,
    private val statesManager: StatesManager,
    private val savesManager: SavesManager,
    private val coreVariablesManager: CoreVariablesManager,
    private val retrogradeDatabase: RetrogradeDatabase,
    private val savesCoherencyEngine: SavesCoherencyEngine,
    private val directoriesManager: DirectoriesManager,
    private val biosManager: BiosManager,
    /** NeoBandit: backup of the saves cores write themselves in app storage, in the NeoBandit folder. */
    val coreSavesBackup: CoreSavesBackup,
) {
    sealed class LoadingState {
        object LoadingCore : LoadingState()

        object LoadingGame : LoadingState()

        class Ready(
            val gameData: GameData,
        ) : LoadingState()
    }

    fun load(
        appContext: Context,
        game: Game,
        loadSave: Boolean,
        systemCoreConfig: SystemCoreConfig,
    ): Flow<LoadingState> =
        flow {
            try {
                emit(LoadingState.LoadingCore)

                if (!isArchitectureSupported(systemCoreConfig)) {
                    throw GameLoaderException(GameLoaderError.UnsupportedArchitecture)
                }

                val coreLibrary =
                    NativeLibraries.find(appContext, systemCoreConfig.coreID.libretroFileName)
                        ?: throw GameLoaderException(GameLoaderError.LoadCore)

                emit(LoadingState.LoadingGame)

                val missingBiosFiles = biosManager.getMissingBiosFiles(systemCoreConfig, game)
                if (missingBiosFiles.isNotEmpty()) {
                    throw GameLoaderException(GameLoaderError.MissingBiosFiles(missingBiosFiles))
                }

                val dataFiles = retrogradeDatabase.dataFileDao().selectDataFilesForGame(game.id)
                val patches = GamePatches(appContext).apply(game, lemuroidLibrary.getGameFiles(game, dataFiles))
                val gameFiles = patches.files

                // NeoBandit: the game's files are open from here: close them if loading stops.
                val prepared =
                    try {
                        prepare(appContext, game, loadSave, systemCoreConfig)
                    } catch (e: Throwable) {
                        (gameFiles as? RomFiles.Virtual)?.files?.forEach { runCatching { it.fd.close() } }
                        throw e
                    }

                emit(
                    LoadingState.Ready(
                        GameData(
                            game,
                            coreLibrary,
                            gameFiles,
                            prepared.quickSaveData,
                            prepared.saveRAMData,
                            prepared.coreVariables,
                            prepared.systemDirectory,
                            prepared.savesDirectory,
                            prepared.autoSaveUnreadable,
                            prepared.autoSaveFromBackup,
                            prepared.autoSaveCrashed,
                            patches.unusable,
                        ),
                    ),
                )
            } catch (e: GameLoaderException) {
                Timber.e(e, "Error while preparing game")
                throw e
            } catch (e: CancellationException) {
                throw e
            } catch (e: Exception) {
                Timber.e(e, "Error while preparing game")
                throw GameLoaderException(GameLoaderError.Generic)
            }
        }

    private class Prepared(
        val saveRAMData: ByteArray?,
        val quickSaveData: SaveState?,
        val autoSaveUnreadable: Boolean,
        val autoSaveFromBackup: Boolean,
        val autoSaveCrashed: Boolean,
        val coreVariables: Array<CoreVariable>,
        val systemDirectory: File,
        val savesDirectory: String,
    )

    private suspend fun prepare(
        appContext: Context,
        game: Game,
        loadSave: Boolean,
        systemCoreConfig: SystemCoreConfig,
    ): Prepared {
        // NeoBandit: the backup of the saves cores write in app storage (and, on a fresh install,
        // those saves brought back from it).
        coreSavesBackup.update(systemCoreConfig.coreID, restore = true)
        if (systemCoreConfig.coreID == CoreID.FBNEO) installFbneoHiscores(appContext)

        // A battery save that can't be read stops the game: starting without it would later
        // overwrite the real one.
        val saveRAMData =
            runCatching { savesManager.getSaveRAM(game, systemCoreConfig) }
                .getOrElse { throw GameLoaderException(GameLoaderError.Saves) }

        // NeoBandit: an autosave (and its backup) that can't be read doesn't stop the game: it
        // starts from the beginning and the game screen keeps the autosave from being replaced.
        var autoSaveUnreadable = false
        var autoSaveFromBackup = false
        var autoSaveCrashed = false
        val quickSaveData =
            runCatching {
                val shouldLoad =
                    !savesCoherencyEngine.shouldDiscardAutoSaveState(game, systemCoreConfig.coreID, saveRAMData)
                if (systemCoreConfig.statesSupported && loadSave && shouldLoad) {
                    // NeoBandit: after starts that crashed while loading the autosave, its backups
                    // are used (the autosave itself is kept: it becomes a backup when replaced).
                    val backup = AutoSaveStartGuard.backupToUse(appContext, game.id)
                    AutoSaveStartGuard.onStarting(appContext, game.id)
                    when (backup) {
                        null -> {
                            val read = statesManager.readAutoSave(game, systemCoreConfig.coreID)
                            if (read.backupIndex != null) {
                                autoSaveFromBackup = true
                                // Couldn't be read (not damaged): it's kept from being replaced.
                                autoSaveUnreadable =
                                    read.mainError != null && read.mainError !is CorruptStateException
                            }
                            read.state
                        }

                        else -> {
                            // 0: every backup crashed too.
                            val state =
                                (if (backup == 0) IntRange.EMPTY else backup..StatesManager.MAX_AUTOSAVE_BACKUPS)
                                    .firstNotNullOfOrNull { index ->
                                        runCatching {
                                            statesManager.getAutoSaveBackup(game, systemCoreConfig.coreID, index)
                                        }.getOrNull()
                                    }
                            // With none left, the game starts from the beginning. This session's
                            // autosave then replaces the one that crashes, or it would crash the next
                            // starts again.
                            if (state == null) autoSaveCrashed = true else autoSaveFromBackup = true
                            state
                        }
                    }
                } else {
                    null
                }
            }.getOrElse {
                Timber.e(it, "Could not read the autosave")
                // A damaged one (with no usable backup) may be replaced; one that couldn't be read
                // (storage briefly unavailable) may be fine and is kept.
                autoSaveUnreadable = it !is CorruptStateException
                null
            }

        val coreVariables =
            coreVariablesManager
                .getOptionsForCore(systemCoreConfig, game.fileName)
                .toTypedArray()
        ShaderCaches.deleteIfOff(directoriesManager, systemCoreConfig.coreID, coreVariables)

        return Prepared(
            saveRAMData,
            quickSaveData,
            autoSaveUnreadable,
            autoSaveFromBackup && quickSaveData != null,
            autoSaveCrashed,
            coreVariables,
            directoriesManager.getSystemDirectory(),
            CoreSaveFolders(appContext, directoriesManager).savesDirectoryFor(systemCoreConfig.coreID),
        )
    }

    /**
     * NeoBandit: FBNeo keeps high scores (its "Hiscores" option, on by default) only with
     * system/fbneo/hiscore.dat, which RetroArch users download themselves. It ships in the app.
     */
    private fun installFbneoHiscores(appContext: Context) {
        runCatching {
            val data = appContext.assets.open(HISCORE_ASSET).use { it.readBytes() }
            val target = File(directoriesManager.getSystemDirectory(), "fbneo/hiscore.dat")
            if (target.length() == data.size.toLong()) return
            target.parentFile?.mkdirs()
            val temp = File(target.parentFile, target.name + ".tmp")
            temp.writeBytes(data)
            if (!temp.renameTo(target)) temp.delete()
        }.onFailure { Timber.w(it, "Could not install hiscore.dat") }
    }

    private fun isArchitectureSupported(systemCoreConfig: SystemCoreConfig): Boolean {
        val supportedOnlyArchitectures = systemCoreConfig.supportedOnlyArchitectures ?: return true
        return Build.SUPPORTED_ABIS
            .toSet()
            .intersect(supportedOnlyArchitectures)
            .isNotEmpty()
    }

    @Suppress("ArrayInDataClass")
    data class GameData(
        val game: Game,
        val coreLibrary: String,
        val gameFiles: RomFiles,
        val quickSaveData: SaveState?,
        val saveRAMData: ByteArray?,
        val coreVariables: Array<CoreVariable>,
        val systemDirectory: File,
        /** NeoBandit: a path, or a "saf://" one in the NeoBandit folder (see CoreSaveFolders). */
        val savesDirectory: String,
        /** NeoBandit: the autosave exists but couldn't be read: it mustn't be replaced this time. */
        val autoSaveUnreadable: Boolean = false,
        /** NeoBandit: the autosave kept crashing the game, so a backup of it was loaded instead. */
        val autoSaveFromBackup: Boolean = false,
        /** NeoBandit: it kept crashing the game and no backup is left: the game starts without it. */
        val autoSaveCrashed: Boolean = false,
        /** NeoBandit: the name of a patch next to the game that can't be used: the game starts without it. */
        val unusablePatch: String? = null,
    )

    companion object {
        private const val HISCORE_ASSET = "fbneo/hiscore.dat"
    }
}
