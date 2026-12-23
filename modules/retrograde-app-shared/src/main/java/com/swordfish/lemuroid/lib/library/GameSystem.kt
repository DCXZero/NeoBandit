/*
 * GameSystem.kt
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

package com.swordfish.lemuroid.lib.library

import androidx.annotation.StringRes
import com.swordfish.lemuroid.lib.nativelib.NativeCatalog
import java.util.Locale

data class GameSystem(
    val id: SystemID,
    val libretroFullName: String,
    @StringRes
    val titleResId: Int,
    @StringRes
    val shortTitleResId: Int,
    val systemCoreConfigs: List<SystemCoreConfig>,
    val uniqueExtensions: List<String>,
    val scanOptions: ScanOptions = ScanOptions(),
    val supportedExtensions: List<String> = uniqueExtensions,
    val hasMultiDiskSupport: Boolean = false,
    val fastForwardSupport: Boolean = true,
    val hasTouchScreen: Boolean = false,
) {
    companion object {
        /** NeoBandit: the systems are defined in shared C++ (native/shared/src/catalog/systems.cpp). */
        private val SYSTEMS by lazy { NativeCatalog.systems }

        /**
         * NeoBandit: systems kept in the code but hidden from the app until they work well enough:
         * they aren't scanned, listed or offered anywhere (see hiddenSystems() in the shared catalog).
         */
        val HIDDEN_SYSTEMS: Set<SystemID> by lazy { NativeCatalog.hiddenSystems }

        private val VISIBLE_SYSTEMS by lazy { SYSTEMS.filter { it.id !in HIDDEN_SYSTEMS } }

        fun isHidden(systemId: String): Boolean = HIDDEN_SYSTEMS.any { it.dbname == systemId }

        private val byIdCache by lazy { mapOf(*SYSTEMS.map { it.id.dbname to it }.toTypedArray()) }
        private val byExtensionCache by lazy {
            val mutableMap = mutableMapOf<String, GameSystem>()
            for (system in VISIBLE_SYSTEMS) {
                for (extension in system.uniqueExtensions) {
                    mutableMap[extension.lowercase(Locale.US)] = system
                }
            }
            mutableMap.toMap()
        }

        fun findById(id: String): GameSystem = byIdCache.getValue(id)

        fun all() = VISIBLE_SYSTEMS

        fun getSupportedExtensions(): List<String> = VISIBLE_SYSTEMS.flatMap { it.supportedExtensions }

        /** NeoBandit: cores of the systems shown in the app. */
        fun visibleCores(): List<CoreID> = CoreID.values().filter { findSystemForCore(it).isNotEmpty() }

        /** NeoBandit: the cores whose states can be synced: only the heavy ones, or only the others. */
        fun coresWithStates(heavy: Boolean): List<CoreID> =
            visibleCores().filter { core ->
                val configs = all().flatMap { it.systemCoreConfigs }.filter { it.coreID == core }
                configs.any { it.statesSupported } && configs.any { it.heavyStates } == heavy
            }

        /** NeoBandit: the cores (their names) whose states are synced until the user chooses. */
        fun defaultSyncedStates(): Set<String> = coresWithStates(heavy = false).map { it.coreName }.toSet()

        fun findSystemForCore(coreID: CoreID): List<GameSystem> =
            all().filter { system ->
                system.systemCoreConfigs.any {
                    it.coreID == coreID
                }
            }

        fun findByUniqueFileExtension(fileExtension: String): GameSystem? =
            byExtensionCache[fileExtension.lowercase(Locale.US)]

        data class ScanOptions(
            val scanByFilename: Boolean = true,
            val scanByUniqueExtension: Boolean = true,
            val scanByPathAndFilename: Boolean = false,
            val scanByPathAndSupportedExtensions: Boolean = true,
            val scanBySimilarSerial: Boolean = false,
        )
    }
}
