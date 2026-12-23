package com.swordfish.lemuroid.lib.library

import com.swordfish.lemuroid.lib.controller.ControllerConfig
import com.swordfish.lemuroid.lib.core.CoreVariable
import java.io.Serializable

data class SystemCoreConfig(
    /** NeoBandit: the system this config belongs to (its SystemID name, e.g. "NES"). */
    val systemID: String,
    val coreID: CoreID,
    val controllerConfigs: HashMap<Int, ArrayList<ControllerConfig>>,
    val exposedSettings: List<ExposedSetting> = listOf(),
    val exposedAdvancedSettings: List<ExposedSetting> = listOf(),
    val defaultSettings: List<CoreVariable> = listOf(),
    /** NeoBandit: when a setting has this value, these other core options are set too. */
    val linkedSettings: Map<CoreVariable, List<CoreVariable>> = mapOf(),
    val statesSupported: Boolean = true,
    /** NeoBandit: about 10 MB or more each, compressed: not synced unless asked for. */
    val heavyStates: Boolean = false,
    val rumbleSupported: Boolean = false,
    val requiredBIOSFiles: List<String> = listOf(),
    val regionalBIOSFiles: Map<String, String> = mapOf(),
    val statesVersion: Int = 0,
    val supportsLibretroVFS: Boolean = false,
    val skipDuplicateFrames: Boolean = true,
    val supportedOnlyArchitectures: Set<String>? = null,
    val supportsMicrophone: Boolean = false,
) : Serializable
