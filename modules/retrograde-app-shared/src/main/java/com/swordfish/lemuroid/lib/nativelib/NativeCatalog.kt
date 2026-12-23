package com.swordfish.lemuroid.lib.nativelib

import com.swordfish.lemuroid.lib.R
import com.swordfish.lemuroid.lib.controller.ControllerConfig
import com.swordfish.lemuroid.lib.core.CoreVariable
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.ExposedSetting
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.SystemCoreConfig
import com.swordfish.lemuroid.lib.library.SystemID
import com.swordfish.touchinput.radial.sensors.TILT_CONFIGURATION_ANALOG_LEFT
import com.swordfish.touchinput.radial.sensors.TILT_CONFIGURATION_ANALOG_RIGHT
import com.swordfish.touchinput.radial.sensors.TILT_CONFIGURATION_CROSS
import com.swordfish.touchinput.radial.sensors.TILT_CONFIGURATION_DISABLED
import com.swordfish.touchinput.radial.sensors.TILT_CONFIGURATION_L1_R1
import com.swordfish.touchinput.radial.sensors.TILT_CONFIGURATION_L2_R2
import com.swordfish.touchinput.radial.sensors.TILT_CONFIGURATION_L_R
import com.swordfish.touchinput.radial.settings.TouchControllerID
import kotlinx.serialization.Serializable
import kotlinx.serialization.json.Json

/**
 * NeoBandit: the systems and cores catalog, defined once in shared C++
 * (native/shared/src/catalog/systems.cpp) and read here as data. Its texts are string resource
 * names, turned into this module's resource ids.
 */
internal object NativeCatalog {
    @Serializable
    private class CatalogData(
        val systems: List<SystemData>,
        val cores: List<CoreData>,
        val hidden: List<String>,
    )

    @Serializable
    class CoreData(
        val id: String,
        val coreName: String,
        val displayName: String,
        val libretroFileName: String,
    )

    @Serializable
    private class SystemData(
        val id: String,
        val dbName: String,
        val folder: String,
        val romFolder: String,
        val libretroFullName: String,
        val title: String,
        val shortTitle: String,
        val uniqueExtensions: List<String>,
        val supportedExtensions: List<String>,
        val hasMultiDiskSupport: Boolean,
        val fastForwardSupport: Boolean,
        val hasTouchScreen: Boolean,
        val scanOptions: ScanOptionsData,
        val cores: List<CoreConfigData>,
    )

    @Serializable
    private class ScanOptionsData(
        val scanByFilename: Boolean,
        val scanByUniqueExtension: Boolean,
        val scanByPathAndFilename: Boolean,
        val scanByPathAndSupportedExtensions: Boolean,
        val scanBySimilarSerial: Boolean,
    )

    @Serializable
    private class CoreConfigData(
        val coreID: String,
        val controllers: List<PortData>,
        val exposedSettings: List<SettingData>,
        val exposedAdvancedSettings: List<SettingData>,
        val defaultSettings: List<VariableData>,
        val linkedSettings: List<LinkedData>,
        val statesSupported: Boolean,
        val heavyStates: Boolean,
        val rumbleSupported: Boolean,
        val requiredBIOSFiles: List<String>,
        val regionalBIOSFiles: List<RegionalBiosData>,
        val statesVersion: Int,
        val supportsLibretroVFS: Boolean,
        val skipDuplicateFrames: Boolean,
        val supportedOnlyArchitectures: List<String>?,
        val supportsMicrophone: Boolean,
    )

    @Serializable
    private class PortData(
        val port: Int,
        val configs: List<ControllerData>,
    )

    @Serializable
    private class ControllerData(
        val name: String,
        val displayName: String,
        val touchControllerID: String,
        val allowTouchRotation: Boolean,
        val allowTouchOverlay: Boolean,
        val landscapeSideMaxFraction: Float?,
        val mergeDPADAndLeftStickEvents: Boolean,
        val mergeIntoDPADOnly: Boolean,
        val libretroDescriptor: String?,
        val libretroId: Int?,
        val tilt: List<String>,
    )

    @Serializable
    private class SettingData(
        val key: String,
        val title: String,
        val values: List<ValueData>,
        val section: Int,
        val description: String?,
        val offeredValues: List<String>?,
        val raisesResolution: Boolean,
        val appValues: List<String>,
        val needsRestart: Boolean,
    )

    @Serializable
    private class ValueData(
        val key: String,
        val title: String,
    )

    @Serializable
    private class VariableData(
        val key: String,
        val value: String,
    )

    @Serializable
    private class LinkedData(
        val `when`: VariableData,
        val set: List<VariableData>,
    )

    @Serializable
    private class RegionalBiosData(
        val region: String,
        val file: String,
    )

    private val data: CatalogData by lazy {
        SharedNative.load()
        parse(nativeCatalogJson())
    }

    private fun parse(json: String): CatalogData = Json.decodeFromString(CatalogData.serializer(), json)

    /** Every system, hidden ones included, in the catalog's order. */
    val systems: List<GameSystem> by lazy { data.systems.map { it.toGameSystem() } }

    /** ES-DE folder names (saves, states, covers, cheats), in catalog order. */
    val systemFolders: Map<SystemID, String> by lazy { data.systems.associate { SystemID.valueOf(it.id) to it.folder } }

    /** Folder names created in the ROMs folder, in catalog order. */
    val romFolders: Map<SystemID, String> by lazy { data.systems.associate { SystemID.valueOf(it.id) to it.romFolder } }

    val hiddenSystems: Set<SystemID> by lazy { data.hidden.map { SystemID.valueOf(it) }.toSet() }

    private val coresById: Map<String, CoreData> by lazy { data.cores.associateBy { it.id } }

    fun core(id: CoreID): CoreData = coresById[id.name] ?: error("Core ${id.name} missing from the shared catalog")

    private val stringIds = HashMap<String, Int>()

    /** This module's string resource id for [name] (kept by name, see res/raw/catalog_keep.xml). */
    private fun stringId(name: String): Int =
        stringIds.getOrPut(name) {
            runCatching { R.string::class.java.getField(name).getInt(null) }
                .getOrElse { throw IllegalStateException("String resource $name missing for the shared catalog", it) }
        }

    private fun tilt(name: String) =
        when (name) {
            "TILT_CONFIGURATION_DISABLED" -> TILT_CONFIGURATION_DISABLED
            "TILT_CONFIGURATION_CROSS" -> TILT_CONFIGURATION_CROSS
            "TILT_CONFIGURATION_ANALOG_LEFT" -> TILT_CONFIGURATION_ANALOG_LEFT
            "TILT_CONFIGURATION_ANALOG_RIGHT" -> TILT_CONFIGURATION_ANALOG_RIGHT
            "TILT_CONFIGURATION_L_R" -> TILT_CONFIGURATION_L_R
            "TILT_CONFIGURATION_L1_R1" -> TILT_CONFIGURATION_L1_R1
            "TILT_CONFIGURATION_L2_R2" -> TILT_CONFIGURATION_L2_R2
            else -> error("Unknown tilt configuration $name")
        }

    private fun SystemData.toGameSystem() =
        GameSystem(
            id =
                SystemID
                    .valueOf(
                        id,
                    ).also { check(it.dbname == dbName) { "System $id: database name $dbName differs" } },
            libretroFullName = libretroFullName,
            titleResId = stringId(title),
            shortTitleResId = stringId(shortTitle),
            systemCoreConfigs = cores.map { it.toSystemCoreConfig(id) },
            uniqueExtensions = uniqueExtensions,
            scanOptions =
                GameSystem.Companion.ScanOptions(
                    scanByFilename = scanOptions.scanByFilename,
                    scanByUniqueExtension = scanOptions.scanByUniqueExtension,
                    scanByPathAndFilename = scanOptions.scanByPathAndFilename,
                    scanByPathAndSupportedExtensions = scanOptions.scanByPathAndSupportedExtensions,
                    scanBySimilarSerial = scanOptions.scanBySimilarSerial,
                ),
            supportedExtensions = supportedExtensions,
            hasMultiDiskSupport = hasMultiDiskSupport,
            fastForwardSupport = fastForwardSupport,
            hasTouchScreen = hasTouchScreen,
        )

    private fun CoreConfigData.toSystemCoreConfig(systemId: String) =
        SystemCoreConfig(
            systemID = systemId,
            coreID = CoreID.valueOf(coreID),
            controllerConfigs =
                HashMap(
                    controllers.associate { port ->
                        port.port to
                            ArrayList(port.configs.map { it.toControllerConfig() })
                    },
                ),
            exposedSettings = exposedSettings.map { it.toExposedSetting() },
            exposedAdvancedSettings = exposedAdvancedSettings.map { it.toExposedSetting() },
            defaultSettings = defaultSettings.map { CoreVariable(it.key, it.value) },
            linkedSettings =
                linkedSettings.associate { linked ->
                    CoreVariable(linked.`when`.key, linked.`when`.value) to
                        linked.set.map { CoreVariable(it.key, it.value) }
                },
            statesSupported = statesSupported,
            heavyStates = heavyStates,
            rumbleSupported = rumbleSupported,
            requiredBIOSFiles = requiredBIOSFiles,
            regionalBIOSFiles = regionalBIOSFiles.associate { it.region to it.file },
            statesVersion = statesVersion,
            supportsLibretroVFS = supportsLibretroVFS,
            skipDuplicateFrames = skipDuplicateFrames,
            supportedOnlyArchitectures = supportedOnlyArchitectures?.toSet(),
            supportsMicrophone = supportsMicrophone,
        )

    private fun ControllerData.toControllerConfig() =
        ControllerConfig(
            name = name,
            displayName = stringId(displayName),
            touchControllerID = TouchControllerID.valueOf(touchControllerID),
            allowTouchRotation = allowTouchRotation,
            allowTouchOverlay = allowTouchOverlay,
            landscapeSideMaxFraction = landscapeSideMaxFraction,
            mergeDPADAndLeftStickEvents = mergeDPADAndLeftStickEvents,
            mergeIntoDPADOnly = mergeIntoDPADOnly,
            libretroDescriptor = libretroDescriptor,
            libretroId = libretroId,
            tiltConfigurations = tilt.map { tilt(it) },
        )

    private fun SettingData.toExposedSetting() =
        ExposedSetting(
            key = key,
            titleId = stringId(title),
            values = ArrayList(values.map { ExposedSetting.Value(it.key, stringId(it.title)) }),
            section = section,
            descriptionId = description?.let { stringId(it) },
            offeredValues = offeredValues?.let { ArrayList(it) },
            raisesResolution = raisesResolution,
            appValues = appValues.toSet(),
            needsRestart = needsRestart,
        )

    private external fun nativeCatalogJson(): String
}
