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
import com.swordfish.lemuroid.lib.R
import com.swordfish.lemuroid.lib.core.CoreVariable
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
        private val SYSTEMS =
            listOf(
                GameSystem(
                    SystemID.ATARI2600,
                    "Atari - 2600",
                    R.string.game_system_title_atari2600,
                    R.string.game_system_abbr_atari2600,
                    listOf(
                        SystemCoreConfig(
                            coreID = CoreID.STELLA,
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "stella_filter",
                                        R.string.setting_stella_filter,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                "disabled",
                                                R.string.value_stella_filter_disabled,
                                            ),
                                            ExposedSetting.Value(
                                                "composite",
                                                R.string.value_stella_filter_composite,
                                            ),
                                            ExposedSetting.Value(
                                                "s-video",
                                                R.string.value_stella_filter_svideo,
                                            ),
                                            ExposedSetting.Value("rgb", R.string.value_stella_filter_rgb),
                                            ExposedSetting.Value(
                                                "badly adjusted",
                                                R.string.value_stella_filter_badlyadjusted,
                                            ),
                                        ),
                                    ),
                                    ExposedSetting(
                                        "stella_crop_hoverscan",
                                        R.string.setting_stella_crop_hoverscan,
                                    ),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.ATARI_2600),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("a26"),
                ),
                GameSystem(
                    SystemID.NES,
                    "Nintendo - Nintendo Entertainment System",
                    R.string.game_system_title_nes,
                    R.string.game_system_abbr_nes,
                    listOf(
                        SystemCoreConfig(
                            CoreID.FCEUMM,
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "fceumm_palette",
                                        R.string.setting_fceumm_palette,
                                        arrayListOf(
                                            ExposedSetting.Value("default", R.string.value_fceumm_palette_default),
                                            ExposedSetting.Value("rgb", R.string.value_fceumm_palette_rgb),
                                            ExposedSetting.Value(
                                                "smooth-fbx",
                                                R.string.value_fceumm_palette_smooth_fbx,
                                            ),
                                            ExposedSetting.Value(
                                                "sony-cxa2025as-us",
                                                R.string.value_fceumm_palette_sony,
                                            ),
                                            ExposedSetting.Value("wii-vc", R.string.value_fceumm_palette_wii_vc),
                                        ),
                                    ),
                                    ExposedSetting(
                                        "fceumm_sndquality",
                                        R.string.setting_fceumm_sndquality,
                                        arrayListOf(
                                            ExposedSetting.Value("Low", R.string.value_quality_low),
                                            ExposedSetting.Value("High", R.string.value_quality_high),
                                            ExposedSetting.Value("Very High", R.string.value_quality_very_high),
                                        ),
                                        section = 1,
                                    ),
                                    ExposedSetting(
                                        "fceumm_sndlowpass",
                                        R.string.setting_fceumm_sndlowpass,
                                        section = 1,
                                    ),
                                ),
                            exposedAdvancedSettings =
                                listOf(
                                    ExposedSetting(
                                        "fceumm_nospritelimit",
                                        R.string.setting_fceumm_nospritelimit,
                                        section = 2,
                                    ),
                                ),
                            defaultSettings =
                                listOf(
                                    CoreVariable("fceumm_ntsc_filter", "disabled"),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.NES),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("nes"),
                ),
                GameSystem(
                    SystemID.SNES,
                    "Nintendo - Super Nintendo Entertainment System",
                    R.string.game_system_title_snes,
                    R.string.game_system_abbr_snes,
                    listOf(
                        SystemCoreConfig(
                            CoreID.SNES9X,
                            // Lemuroid-S: the same TV effect setting as Genesis.
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "snes9x_blargg",
                                        R.string.setting_genesis_plus_gx_blargg_ntsc_filter,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                "disabled",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_disabled,
                                            ),
                                            ExposedSetting.Value(
                                                "monochrome",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_monochrome,
                                            ),
                                            ExposedSetting.Value(
                                                "composite",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_composite,
                                            ),
                                            ExposedSetting.Value(
                                                "s-video",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_svideo,
                                            ),
                                            ExposedSetting.Value(
                                                "rgb",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_rgb,
                                            ),
                                        ),
                                    ),
                                    ExposedSetting(
                                        "snes9x_overclock_superfx",
                                        R.string.setting_snes9x_overclock_superfx,
                                        section = 1,
                                        offeredValues =
                                            arrayListOf(
                                                "50%",
                                                "60%",
                                                "70%",
                                                "80%",
                                                "90%",
                                                "100%",
                                                "150%",
                                                "200%",
                                            ),
                                    ),
                                ),
                            defaultSettings =
                                listOf(
                                    CoreVariable("snes9x_reduce_sprite_flicker", "enabled"),
                                    CoreVariable("snes9x_blargg", "disabled"),
                                    CoreVariable("snes9x_overscan", "enabled"),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.SNES),
                                    1 to arrayListOf(ControllerConfigs.SNES),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("smc", "sfc"),
                ),
                GameSystem(
                    SystemID.SMS,
                    "Sega - Master System - Mark III",
                    R.string.game_system_title_sms,
                    R.string.game_system_abbr_sms,
                    listOf(
                        SystemCoreConfig(
                            CoreID.GENESIS_PLUS_GX,
                            // Lemuroid-S: the low-pass filter of the original consoles, on by default.
                            defaultSettings = listOf(CoreVariable("genesis_plus_gx_audio_filter", "low-pass")),
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "genesis_plus_gx_blargg_ntsc_filter",
                                        R.string.setting_genesis_plus_gx_blargg_ntsc_filter,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                "disabled",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_disabled,
                                            ),
                                            ExposedSetting.Value(
                                                "monochrome",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_monochrome,
                                            ),
                                            ExposedSetting.Value(
                                                "composite",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_composite,
                                            ),
                                            ExposedSetting.Value(
                                                "svideo",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_svideo,
                                            ),
                                            ExposedSetting.Value(
                                                "rgb",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_rgb,
                                            ),
                                        ),
                                    ),
                                    ExposedSetting(
                                        "genesis_plus_gx_audio_filter",
                                        R.string.setting_mgba_audio_low_pass_filter,
                                        arrayListOf(
                                            ExposedSetting.Value("disabled", R.string.value_disabled),
                                            ExposedSetting.Value("low-pass", R.string.value_enabled),
                                        ),
                                        section = 1,
                                    ),
                                    ExposedSetting(
                                        "genesis_plus_gx_lowpass_range",
                                        R.string.setting_mgba_audio_low_pass_range,
                                        section = 1,
                                        offeredValues =
                                            arrayListOf(
                                                "10",
                                                "20",
                                                "30",
                                                "40",
                                                "50",
                                                "60",
                                                "70",
                                                "80",
                                                "90",
                                            ),
                                    ),
                                ),
                            exposedAdvancedSettings =
                                listOf(
                                    ExposedSetting(
                                        "genesis_plus_gx_no_sprite_limit",
                                        R.string.setting_genesis_plus_gx_no_sprite_limit,
                                    ),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.SMS),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("sms"),
                ),
                GameSystem(
                    SystemID.GENESIS,
                    "Sega - Mega Drive - Genesis",
                    R.string.game_system_title_genesis,
                    R.string.game_system_abbr_genesis,
                    listOf(
                        SystemCoreConfig(
                            CoreID.GENESIS_PLUS_GX,
                            // Lemuroid-S: the low-pass filter of the original consoles, on by default.
                            defaultSettings = listOf(CoreVariable("genesis_plus_gx_audio_filter", "low-pass")),
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "genesis_plus_gx_blargg_ntsc_filter",
                                        R.string.setting_genesis_plus_gx_blargg_ntsc_filter,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                "disabled",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_disabled,
                                            ),
                                            ExposedSetting.Value(
                                                "monochrome",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_monochrome,
                                            ),
                                            ExposedSetting.Value(
                                                "composite",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_composite,
                                            ),
                                            ExposedSetting.Value(
                                                "svideo",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_svideo,
                                            ),
                                            ExposedSetting.Value(
                                                "rgb",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_rgb,
                                            ),
                                        ),
                                    ),
                                    ExposedSetting(
                                        "genesis_plus_gx_audio_filter",
                                        R.string.setting_mgba_audio_low_pass_filter,
                                        arrayListOf(
                                            ExposedSetting.Value("disabled", R.string.value_disabled),
                                            ExposedSetting.Value("low-pass", R.string.value_enabled),
                                        ),
                                        section = 1,
                                    ),
                                    ExposedSetting(
                                        "genesis_plus_gx_lowpass_range",
                                        R.string.setting_mgba_audio_low_pass_range,
                                        section = 1,
                                        offeredValues =
                                            arrayListOf(
                                                "10",
                                                "20",
                                                "30",
                                                "40",
                                                "50",
                                                "60",
                                                "70",
                                                "80",
                                                "90",
                                            ),
                                    ),
                                ),
                            exposedAdvancedSettings =
                                listOf(
                                    ExposedSetting(
                                        "genesis_plus_gx_no_sprite_limit",
                                        R.string.setting_genesis_plus_gx_no_sprite_limit,
                                    ),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to
                                        arrayListOf(
                                            ControllerConfigs.GENESIS_3,
                                            ControllerConfigs.GENESIS_6,
                                        ),
                                    1 to
                                        arrayListOf(
                                            ControllerConfigs.GENESIS_3,
                                            ControllerConfigs.GENESIS_6,
                                        ),
                                    2 to
                                        arrayListOf(
                                            ControllerConfigs.GENESIS_3,
                                            ControllerConfigs.GENESIS_6,
                                        ),
                                    3 to
                                        arrayListOf(
                                            ControllerConfigs.GENESIS_3,
                                            ControllerConfigs.GENESIS_6,
                                        ),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("gen", "smd", "md"),
                ),
                GameSystem(
                    SystemID.SEGACD,
                    "Sega - Mega-CD - Sega CD",
                    R.string.game_system_title_scd,
                    R.string.game_system_abbr_scd,
                    listOf(
                        SystemCoreConfig(
                            CoreID.GENESIS_PLUS_GX,
                            // Lemuroid-S: the low-pass filter of the original consoles, on by default.
                            defaultSettings = listOf(CoreVariable("genesis_plus_gx_audio_filter", "low-pass")),
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "genesis_plus_gx_blargg_ntsc_filter",
                                        R.string.setting_genesis_plus_gx_blargg_ntsc_filter,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                "disabled",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_disabled,
                                            ),
                                            ExposedSetting.Value(
                                                "monochrome",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_monochrome,
                                            ),
                                            ExposedSetting.Value(
                                                "composite",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_composite,
                                            ),
                                            ExposedSetting.Value(
                                                "svideo",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_svideo,
                                            ),
                                            ExposedSetting.Value(
                                                "rgb",
                                                R.string.value_genesis_plus_gx_blargg_ntsc_filter_rgb,
                                            ),
                                        ),
                                    ),
                                    ExposedSetting(
                                        "genesis_plus_gx_audio_filter",
                                        R.string.setting_mgba_audio_low_pass_filter,
                                        arrayListOf(
                                            ExposedSetting.Value("disabled", R.string.value_disabled),
                                            ExposedSetting.Value("low-pass", R.string.value_enabled),
                                        ),
                                        section = 1,
                                    ),
                                    ExposedSetting(
                                        "genesis_plus_gx_lowpass_range",
                                        R.string.setting_mgba_audio_low_pass_range,
                                        section = 1,
                                        offeredValues =
                                            arrayListOf(
                                                "10",
                                                "20",
                                                "30",
                                                "40",
                                                "50",
                                                "60",
                                                "70",
                                                "80",
                                                "90",
                                            ),
                                    ),
                                ),
                            exposedAdvancedSettings =
                                listOf(
                                    ExposedSetting(
                                        "genesis_plus_gx_no_sprite_limit",
                                        R.string.setting_genesis_plus_gx_no_sprite_limit,
                                    ),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to
                                        arrayListOf(
                                            ControllerConfigs.GENESIS_3,
                                            ControllerConfigs.GENESIS_6,
                                        ),
                                    1 to
                                        arrayListOf(
                                            ControllerConfigs.GENESIS_3,
                                            ControllerConfigs.GENESIS_6,
                                        ),
                                    2 to
                                        arrayListOf(
                                            ControllerConfigs.GENESIS_3,
                                            ControllerConfigs.GENESIS_6,
                                        ),
                                    3 to
                                        arrayListOf(
                                            ControllerConfigs.GENESIS_3,
                                            ControllerConfigs.GENESIS_6,
                                        ),
                                ),
                            regionalBIOSFiles =
                                mapOf(
                                    "Europe" to "bios_CD_E.bin",
                                    "Japan" to "bios_CD_J.bin",
                                    "USA" to "bios_CD_U.bin",
                                ),
                        ),
                    ),
                    scanOptions =
                        ScanOptions(
                            scanByFilename = false,
                            scanByUniqueExtension = false,
                            scanByPathAndSupportedExtensions = true,
                            scanBySimilarSerial = true,
                        ),
                    uniqueExtensions = listOf(),
                    supportedExtensions = listOf("cue", "iso", "chd"),
                ),
                GameSystem(
                    SystemID.GG,
                    "Sega - Game Gear",
                    R.string.game_system_title_gg,
                    R.string.game_system_abbr_gg,
                    listOf(
                        SystemCoreConfig(
                            CoreID.GENESIS_PLUS_GX,
                            // Lemuroid-S: the low-pass filter of the original consoles, on by default.
                            defaultSettings = listOf(CoreVariable("genesis_plus_gx_audio_filter", "low-pass")),
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "genesis_plus_gx_lcd_filter",
                                        R.string.setting_genesis_plus_gx_lcd_filter,
                                    ),
                                    ExposedSetting(
                                        "genesis_plus_gx_audio_filter",
                                        R.string.setting_mgba_audio_low_pass_filter,
                                        arrayListOf(
                                            ExposedSetting.Value("disabled", R.string.value_disabled),
                                            ExposedSetting.Value("low-pass", R.string.value_enabled),
                                        ),
                                        section = 1,
                                    ),
                                    ExposedSetting(
                                        "genesis_plus_gx_lowpass_range",
                                        R.string.setting_mgba_audio_low_pass_range,
                                        section = 1,
                                        offeredValues =
                                            arrayListOf(
                                                "10",
                                                "20",
                                                "30",
                                                "40",
                                                "50",
                                                "60",
                                                "70",
                                                "80",
                                                "90",
                                            ),
                                    ),
                                ),
                            exposedAdvancedSettings =
                                listOf(
                                    ExposedSetting(
                                        "genesis_plus_gx_no_sprite_limit",
                                        R.string.setting_genesis_plus_gx_no_sprite_limit,
                                    ),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.GG),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("gg"),
                ),
                GameSystem(
                    SystemID.GB,
                    "Nintendo - Game Boy",
                    R.string.game_system_title_gb,
                    R.string.game_system_abbr_gb,
                    listOf(
                        SystemCoreConfig(
                            CoreID.GAMBATTE,
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "gambatte_gb_colorization",
                                        R.string.setting_gambatte_gb_colorization,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                "disabled",
                                                R.string.value_gambatte_colorization_disabled,
                                            ),
                                            ExposedSetting.Value("auto", R.string.value_gambatte_colorization_auto),
                                            ExposedSetting.Value("GBC", R.string.value_gambatte_colorization_gbc),
                                            ExposedSetting.Value("SGB", R.string.value_gambatte_colorization_sgb),
                                            ExposedSetting.Value(
                                                "internal",
                                                R.string.value_gambatte_colorization_internal,
                                            ),
                                        ),
                                    ),
                                    ExposedSetting(
                                        "gambatte_gb_internal_palette",
                                        R.string.setting_gambatte_gb_internal_palette,
                                    ),
                                    ExposedSetting(
                                        "gambatte_gbc_color_correction",
                                        R.string.setting_gambatte_gbc_color_correction,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                "GBC only",
                                                R.string.value_gambatte_gbc_color_correction_gbc_only,
                                            ),
                                            ExposedSetting.Value(
                                                "always",
                                                R.string.value_gambatte_gbc_color_correction_always,
                                            ),
                                            ExposedSetting.Value(
                                                "disabled",
                                                R.string.value_gambatte_gbc_color_correction_disabled,
                                            ),
                                        ),
                                    ),
                                    ExposedSetting(
                                        "gambatte_mix_frames",
                                        R.string.setting_gambatte_mix_frames,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                "disabled",
                                                R.string.value_gambatte_mix_frames_disabled,
                                            ),
                                            ExposedSetting.Value(
                                                "mix",
                                                R.string.value_gambatte_mix_frames_mix,
                                            ),
                                            ExposedSetting.Value(
                                                "lcd_ghosting",
                                                R.string.value_gambatte_mix_frames_lcd_ghosting,
                                            ),
                                            ExposedSetting.Value(
                                                "lcd_ghosting_fast",
                                                R.string.value_gambatte_mix_frames_lcd_ghosting_fast,
                                            ),
                                        ),
                                        section = 1,
                                    ),
                                    ExposedSetting(
                                        "gambatte_dark_filter_level",
                                        R.string.setting_gambatte_dark_filter_level,
                                        section = 1,
                                        offeredValues = arrayListOf("0", "10", "20", "30", "40", "50"),
                                    ),
                                    ExposedSetting(
                                        "gambatte_gb_bootloader",
                                        R.string.setting_gambatte_gb_bootloader,
                                        section = 2,
                                    ),
                                ),
                            defaultSettings =
                                listOf(
                                    CoreVariable("gambatte_gb_colorization", "auto"),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.GB),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("gb"),
                ),
                GameSystem(
                    SystemID.GBC,
                    "Nintendo - Game Boy Color",
                    R.string.game_system_title_gbc,
                    R.string.game_system_abbr_gbc,
                    listOf(
                        SystemCoreConfig(
                            CoreID.GAMBATTE,
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "gambatte_gbc_color_correction",
                                        R.string.setting_gambatte_gbc_color_correction,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                "GBC only",
                                                R.string.value_gambatte_gbc_color_correction_gbc_only,
                                            ),
                                            ExposedSetting.Value(
                                                "always",
                                                R.string.value_gambatte_gbc_color_correction_always,
                                            ),
                                            ExposedSetting.Value(
                                                "disabled",
                                                R.string.value_gambatte_gbc_color_correction_disabled,
                                            ),
                                        ),
                                    ),
                                    ExposedSetting(
                                        "gambatte_mix_frames",
                                        R.string.setting_gambatte_mix_frames,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                "disabled",
                                                R.string.value_gambatte_mix_frames_disabled,
                                            ),
                                            ExposedSetting.Value(
                                                "mix",
                                                R.string.value_gambatte_mix_frames_mix,
                                            ),
                                            ExposedSetting.Value(
                                                "lcd_ghosting",
                                                R.string.value_gambatte_mix_frames_lcd_ghosting,
                                            ),
                                            ExposedSetting.Value(
                                                "lcd_ghosting_fast",
                                                R.string.value_gambatte_mix_frames_lcd_ghosting_fast,
                                            ),
                                        ),
                                        section = 1,
                                    ),
                                    ExposedSetting(
                                        "gambatte_dark_filter_level",
                                        R.string.setting_gambatte_dark_filter_level,
                                        section = 1,
                                        offeredValues = arrayListOf("0", "10", "20", "30", "40", "50"),
                                    ),
                                    ExposedSetting(
                                        "gambatte_gb_bootloader",
                                        R.string.setting_gambatte_gb_bootloader,
                                        section = 2,
                                    ),
                                ),
                            rumbleSupported = true,
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.GB),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("gbc"),
                ),
                GameSystem(
                    SystemID.GBA,
                    "Nintendo - Game Boy Advance",
                    R.string.game_system_title_gba,
                    R.string.game_system_abbr_gba,
                    listOf(
                        SystemCoreConfig(
                            CoreID.MGBA,
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "mgba_skip_bios",
                                        R.string.setting_mgba_skip_bios,
                                        arrayListOf(
                                            ExposedSetting.Value("OFF", R.string.value_disabled),
                                            ExposedSetting.Value("ON", R.string.value_enabled),
                                        ),
                                    ),
                                    ExposedSetting(
                                        "mgba_color_correction",
                                        R.string.setting_mgba_color_correction,
                                        arrayListOf(
                                            ExposedSetting.Value("OFF", R.string.value_mgba_color_correction_off),
                                            ExposedSetting.Value("GBA", R.string.value_mgba_color_correction_gba),
                                            ExposedSetting.Value("GBC", R.string.value_mgba_color_correction_gbc),
                                            ExposedSetting.Value("Auto", R.string.value_mgba_color_correction_auto),
                                        ),
                                        section = 1,
                                    ),
                                    ExposedSetting(
                                        "mgba_interframe_blending",
                                        R.string.setting_mgba_interframe_blending,
                                        arrayListOf(
                                            ExposedSetting.Value("OFF", R.string.value_mgba_interframe_blending_off),
                                            ExposedSetting.Value("mix", R.string.value_mgba_interframe_blending_mix),
                                            ExposedSetting.Value(
                                                "mix_smart",
                                                R.string.value_mgba_interframe_blending_mix_smart,
                                            ),
                                            ExposedSetting.Value(
                                                "lcd_ghosting",
                                                R.string.value_mgba_interframe_blending_lcd_ghosting,
                                            ),
                                            ExposedSetting.Value(
                                                "lcd_ghosting_fast",
                                                R.string.value_mgba_interframe_blending_lcd_ghosting_fast,
                                            ),
                                        ),
                                        section = 1,
                                    ),
                                    ExposedSetting(
                                        "mgba_audio_low_pass_filter",
                                        R.string.setting_mgba_audio_low_pass_filter,
                                        section = 2,
                                    ),
                                    ExposedSetting(
                                        "mgba_audio_low_pass_range",
                                        R.string.setting_mgba_audio_low_pass_range,
                                        section = 2,
                                        offeredValues =
                                            arrayListOf(
                                                "10",
                                                "20",
                                                "30",
                                                "40",
                                                "50",
                                                "60",
                                                "70",
                                                "80",
                                                "90",
                                            ),
                                    ),
                                    ExposedSetting(
                                        "mgba_solar_sensor_level",
                                        R.string.setting_mgba_solar_sensor_level,
                                        section = 3,
                                        offeredValues =
                                            arrayListOf(
                                                "0",
                                                "1",
                                                "2",
                                                "3",
                                                "4",
                                                "5",
                                                "6",
                                                "7",
                                                "8",
                                                "9",
                                                "10",
                                            ),
                                    ),
                                ),
                            rumbleSupported = true,
                            defaultSettings =
                                listOf(
                                    CoreVariable("mgba_frameskip", "disabled"),
                                    CoreVariable("mgba_skip_bios", "ON"),
                                    CoreVariable("mgba_audio_low_pass_filter", "enabled"),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.GBA),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("gba"),
                ),
                GameSystem(
                    SystemID.N64,
                    "Nintendo - Nintendo 64",
                    R.string.game_system_title_n64,
                    R.string.game_system_abbr_n64,
                    listOf(
                        SystemCoreConfig(
                            CoreID.MUPEN64_PLUS_NEXT,
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "mupen64plus-aspect",
                                        R.string.setting_mupen64plus_aspect,
                                        arrayListOf(
                                            ExposedSetting.Value("4:3", R.string.value_mupen64plus_aspect_original),
                                            ExposedSetting.Value(
                                                "16:9 adjusted",
                                                R.string.value_mupen64plus_aspect_wide,
                                            ),
                                        ),
                                    ),
                                    ExposedSetting(
                                        "mupen64plus-BilinearMode",
                                        R.string.setting_mupen64plus_BilinearMode,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                "standard",
                                                R.string.value_mupen64plus_bilinearmode_standard,
                                            ),
                                            ExposedSetting.Value(
                                                "3point",
                                                R.string.value_mupen64plus_bilinearmode_3point,
                                            ),
                                        ),
                                    ),
                                    ExposedSetting(
                                        "mupen64plus-43screensize",
                                        R.string.setting_ppsspp_internal_resolution,
                                        descriptionId = R.string.setting_description_internal_resolution_reopen,
                                        values =
                                            arrayListOf(
                                                ExposedSetting.Value("320x240", R.string.value_resolution_native_240p),
                                                ExposedSetting.Value("640x480", R.string.value_scale_2x_480p),
                                                ExposedSetting.Value("960x720", R.string.value_scale_3x_720p),
                                            ),
                                        raisesResolution = true,
                                    ),
                                    ExposedSetting(
                                        "mupen64plus-MultiSampling",
                                        R.string.setting_mupen64plus_msaa,
                                        arrayListOf(
                                            ExposedSetting.Value("0", R.string.value_disabled),
                                            ExposedSetting.Value("2", R.string.value_scale_2x),
                                            ExposedSetting.Value("4", R.string.value_scale_4x),
                                        ),
                                        descriptionId = R.string.setting_description_demanding_reopen,
                                    ),
                                    ExposedSetting(
                                        "mupen64plus-pak1",
                                        R.string.setting_mupen64plus_pak1,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                "memory",
                                                R.string.value_mupen64plus_mupen64plus_pak1_memory,
                                            ),
                                            ExposedSetting.Value(
                                                "rumble",
                                                R.string.value_mupen64plus_mupen64plus_pak1_rumble,
                                            ),
                                            ExposedSetting.Value(
                                                "none",
                                                R.string.value_mupen64plus_mupen64plus_pak1_none,
                                            ),
                                        ),
                                        section = 1,
                                    ),
                                    ExposedSetting(
                                        "mupen64plus-pak2",
                                        R.string.setting_mupen64plus_pak2,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                "none",
                                                R.string.value_mupen64plus_mupen64plus_pak2_none,
                                            ),
                                            ExposedSetting.Value(
                                                "rumble",
                                                R.string.value_mupen64plus_mupen64plus_pak2_rumble,
                                            ),
                                        ),
                                        section = 1,
                                    ),
                                ),
                            defaultSettings =
                                listOf(
                                    CoreVariable("mupen64plus-43screensize", "320x240"),
                                    // Lemuroid-S: always the fastest CPU emulation (no longer a setting).
                                    CoreVariable("mupen64plus-cpucore", "dynamic_recompiler"),
                                    // Widescreen uses its own resolution: the lowest, like 4:3.
                                    CoreVariable("mupen64plus-169screensize", "640x360"),
                                    CoreVariable("mupen64plus-FrameDuping", "True"),
                                ),
                            // Lemuroid-S: widescreen follows the resolution chosen (for 4:3).
                            linkedSettings =
                                mapOf(
                                    CoreVariable("mupen64plus-43screensize", "640x480") to
                                        listOf(CoreVariable("mupen64plus-169screensize", "960x540")),
                                    CoreVariable("mupen64plus-43screensize", "960x720") to
                                        listOf(CoreVariable("mupen64plus-169screensize", "1280x720")),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.N64),
                                ),
                            rumbleSupported = true,
                            skipDuplicateFrames = false,
                        ),
                    ),
                    uniqueExtensions = listOf("n64", "z64"),
                ),
                GameSystem(
                    SystemID.PSX,
                    "Sony - PlayStation",
                    R.string.game_system_title_psx,
                    R.string.game_system_abbr_psx,
                    listOf(
                        SystemCoreConfig(
                            CoreID.PCSX_REARMED,
                            controllerConfigs =
                                hashMapOf(
                                    0 to
                                        arrayListOf(
                                            ControllerConfigs.PSX_STANDARD,
                                            ControllerConfigs.PSX_DUALSHOCK,
                                        ),
                                    1 to
                                        arrayListOf(
                                            ControllerConfigs.PSX_STANDARD,
                                            ControllerConfigs.PSX_DUALSHOCK,
                                        ),
                                    2 to
                                        arrayListOf(
                                            ControllerConfigs.PSX_STANDARD,
                                            ControllerConfigs.PSX_DUALSHOCK,
                                        ),
                                    3 to
                                        arrayListOf(
                                            ControllerConfigs.PSX_STANDARD,
                                            ControllerConfigs.PSX_DUALSHOCK,
                                        ),
                                ),
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "pcsx_rearmed_dithering",
                                        R.string.setting_pcsx_rearmed_dithering,
                                        arrayListOf(
                                            ExposedSetting.Value("disabled", R.string.value_disabled),
                                            ExposedSetting.Value("enabled", R.string.value_enabled),
                                        ),
                                    ),
                                    ExposedSetting(
                                        "pcsx_rearmed_neon_enhancement_enable",
                                        R.string.setting_pcsx_rearmed_neon_enhancement_enable,
                                        descriptionId = R.string.setting_description_internal_resolution,
                                        values =
                                            arrayListOf(
                                                ExposedSetting.Value("disabled", R.string.value_resolution_native_240p),
                                                ExposedSetting.Value("enabled", R.string.value_scale_2x_480p),
                                            ),
                                        raisesResolution = true,
                                    ),
                                    ExposedSetting(
                                        "pcsx_rearmed_show_bios_bootlogo",
                                        R.string.setting_pcsx_rearmed_show_bios_bootlogo,
                                        arrayListOf(
                                            ExposedSetting.Value("disabled", R.string.value_disabled),
                                            ExposedSetting.Value("enabled", R.string.value_enabled),
                                        ),
                                        section = 1,
                                    ),
                                ),
                            // Lemuroid-S: the fast CPU mode (dynamic recompiler) on, frame skipping off.
                            defaultSettings =
                                listOf(
                                    CoreVariable("pcsx_rearmed_drc", "enabled"),
                                    CoreVariable("pcsx_rearmed_frameskip_type", "disabled"),
                                ),
                            rumbleSupported = true,
                            supportsLibretroVFS = true,
                            skipDuplicateFrames = false,
                        ),
                    ),
                    uniqueExtensions = listOf(),
                    supportedExtensions = listOf("iso", "pbp", "chd", "cue", "m3u"),
                    scanOptions =
                        ScanOptions(
                            scanByFilename = false,
                            scanByUniqueExtension = false,
                            scanByPathAndSupportedExtensions = true,
                        ),
                    hasMultiDiskSupport = true,
                ),
                GameSystem(
                    SystemID.PSP,
                    "Sony - PlayStation Portable",
                    R.string.game_system_title_psp,
                    R.string.game_system_abbr_psp,
                    listOf(
                        SystemCoreConfig(
                            CoreID.PPSSPP,
                            defaultSettings =
                                listOf(
                                    CoreVariable("ppsspp_auto_frameskip", "disabled"),
                                    CoreVariable("ppsspp_frameskip", "0"),
                                    CoreVariable("ppsspp_frame_duplication", "enabled"),
                                    // Lemuroid-S: fastest CPU emulation and the PSP's own resolution.
                                    CoreVariable("ppsspp_cpu_core", "JIT"),
                                    CoreVariable("ppsspp_internal_resolution", "480x272"),
                                ),
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "ppsspp_internal_resolution",
                                        R.string.setting_ppsspp_internal_resolution,
                                        descriptionId = R.string.setting_description_internal_resolution,
                                        values =
                                            arrayListOf(
                                                ExposedSetting.Value("480x272", R.string.value_resolution_native_272p),
                                                ExposedSetting.Value("960x544", R.string.value_scale_2x_544p),
                                            ),
                                        raisesResolution = true,
                                    ),
                                    ExposedSetting(
                                        "ppsspp_button_preference",
                                        R.string.setting_ppsspp_button_preference,
                                        arrayListOf(
                                            ExposedSetting.Value("Cross", R.string.value_psp_button_cross),
                                            ExposedSetting.Value("Circle", R.string.value_psp_button_circle),
                                        ),
                                        section = 1,
                                    ),
                                ),
                            exposedAdvancedSettings =
                                listOf(
                                    ExposedSetting(
                                        "ppsspp_texture_scaling_level",
                                        R.string.setting_ppsspp_texture_scaling_level,
                                        arrayListOf(
                                            ExposedSetting.Value("disabled", R.string.value_disabled),
                                            ExposedSetting.Value("2x", R.string.value_scale_2x),
                                            ExposedSetting.Value("3x", R.string.value_scale_3x),
                                        ),
                                        descriptionId = R.string.setting_description_demanding,
                                    ),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.PSP),
                                ),
                            supportsLibretroVFS = true,
                        ),
                    ),
                    uniqueExtensions = listOf(),
                    supportedExtensions = listOf("iso", "cso", "pbp"),
                    scanOptions =
                        ScanOptions(
                            scanByFilename = false,
                            scanByUniqueExtension = false,
                            scanByPathAndSupportedExtensions = true,
                        ),
                ),
                GameSystem(
                    SystemID.FBNEO,
                    "FBNeo - Arcade Games",
                    R.string.game_system_title_arcade_fbneo,
                    R.string.game_system_abbr_arcade_fbneo,
                    listOf(
                        SystemCoreConfig(
                            CoreID.FBNEO,
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "fbneo-cpu-speed-adjust",
                                        R.string.setting_fbneo_cpu_speed_adjust,
                                        offeredValues =
                                            arrayListOf(
                                                "50%",
                                                "60%",
                                                "70%",
                                                "80%",
                                                "90%",
                                                "100%",
                                                "110%",
                                                "120%",
                                                "130%",
                                                "140%",
                                                "150%",
                                                "160%",
                                                "170%",
                                                "180%",
                                                "190%",
                                                "200%",
                                            ),
                                    ),
                                    // Neo Geo games' DIP switches: FBNeo names them after the game.
                                    ExposedSetting(
                                        "fbneo-dipswitch-{game}-BIOS",
                                        R.string.setting_fbneo_neogeo_bios,
                                        section = 1,
                                    ),
                                    ExposedSetting(
                                        "fbneo-dipswitch-{game}-Unibios_mode",
                                        R.string.setting_fbneo_unibios_mode,
                                        section = 1,
                                    ),
                                    ExposedSetting(
                                        "fbneo-lowpass-filter",
                                        R.string.setting_mgba_audio_low_pass_filter,
                                        section = 2,
                                    ),
                                ),
                            defaultSettings =
                                listOf(
                                    CoreVariable("fbneo-frameskip-type", "disabled"),
                                    // Lemuroid-S: no service menu from holding Start; a memory card per game.
                                    CoreVariable("fbneo-diagnostic-input", "None"),
                                    CoreVariable("fbneo-memcard-mode", "per-game"),
                                    CoreVariable("fbneo-dipswitch-{game}-Unibios_mode", "MVS"),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.FB_NEO_4, ControllerConfigs.FB_NEO_6),
                                ),
                            // FBNeo reads romset zips through the libretro VFS: loaded in place.
                            supportsLibretroVFS = true,
                        ),
                    ),
                    uniqueExtensions = listOf(),
                    supportedExtensions = listOf("zip"),
                    scanOptions =
                        ScanOptions(
                            scanByFilename = false,
                            scanByUniqueExtension = false,
                            scanByPathAndFilename = true,
                            scanByPathAndSupportedExtensions = false,
                        ),
                ),
                GameSystem(
                    SystemID.MAME2003PLUS,
                    "MAME 2003-Plus",
                    R.string.game_system_title_arcade_mame2003_plus,
                    R.string.game_system_abbr_arcade_mame2003_plus,
                    listOf(
                        SystemCoreConfig(
                            CoreID.MAME2003PLUS,
                            statesSupported = false,
                            // Lemuroid-S: its save files go straight in Lemuroid-S/saves/mame (see
                            // CoreSaveFolders): hi/, nvram/... there, not in another subfolder.
                            defaultSettings = listOf(CoreVariable("mame2003-plus_core_save_subfolder", "disabled")),
                            controllerConfigs =
                                hashMapOf(
                                    0 to
                                        arrayListOf(
                                            ControllerConfigs.MAME_2003_4,
                                            ControllerConfigs.MAME_2003_6,
                                        ),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf(),
                    supportedExtensions = listOf("zip"),
                    scanOptions =
                        ScanOptions(
                            scanByFilename = false,
                            scanByUniqueExtension = false,
                            scanByPathAndFilename = true,
                            scanByPathAndSupportedExtensions = false,
                        ),
                ),
                GameSystem(
                    SystemID.NDS,
                    "Nintendo - Nintendo DS",
                    R.string.game_system_title_nds,
                    R.string.game_system_abbr_nds,
                    listOf(
                        SystemCoreConfig(
                            CoreID.MELONDS,
                            // melonDS DS has no 32-bit x86 build.
                            supportedOnlyArchitectures = setOf("arm64-v8a", "armeabi-v7a", "x86_64"),
                            // Lemuroid-S: on "Automatic" the screens are top-bottom in portrait and
                            // left-right in landscape, switched by the app (see GameViewModelRetroGameView).
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "melonds_screen_layout1",
                                        R.string.setting_citra_layout_option,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                ExposedSetting.SCREENS_LAYOUT_AUTO,
                                                R.string.value_citra_layout_option_auto,
                                            ),
                                            ExposedSetting.Value(
                                                "top-bottom",
                                                R.string.value_citra_layout_option_topbottom,
                                            ),
                                            ExposedSetting.Value(
                                                "left-right",
                                                R.string.value_citra_layout_option_sidebyside,
                                            ),
                                            ExposedSetting.Value(
                                                "largescreen-top",
                                                R.string.value_screens_layout_large_top,
                                            ),
                                            ExposedSetting.Value("top", R.string.value_screens_layout_top_only),
                                        ),
                                        appValues = setOf(ExposedSetting.SCREENS_LAYOUT_AUTO),
                                    ),
                                    ExposedSetting(
                                        "melonds_mic_input",
                                        R.string.setting_melonds_mic_input,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                "microphone",
                                                R.string.value_melonds_mic_input_microphone,
                                            ),
                                            ExposedSetting.Value("blow", R.string.value_melonds_mic_input_blow),
                                            ExposedSetting.Value("noise", R.string.value_melonds_mic_input_noise),
                                            ExposedSetting.Value("silence", R.string.value_melonds_mic_input_silence),
                                        ),
                                    ),
                                    ExposedSetting(
                                        "melonds_mic_input_active",
                                        R.string.setting_melonds_mic_input_active,
                                        arrayListOf(
                                            ExposedSetting.Value("hold", R.string.value_melonds_mic_button_hold),
                                            ExposedSetting.Value("toggle", R.string.value_melonds_mic_button_toggle),
                                            ExposedSetting.Value("always", R.string.value_melonds_mic_button_always),
                                        ),
                                    ),
                                    ExposedSetting(
                                        "melonds_firmware_favorite_color",
                                        R.string.setting_melonds_favorite_color,
                                        arrayListOf(
                                            ExposedSetting.Value("0", R.string.value_ds_color_0),
                                            ExposedSetting.Value("2", R.string.value_ds_color_2),
                                            ExposedSetting.Value("4", R.string.value_ds_color_4),
                                            ExposedSetting.Value("5", R.string.value_ds_color_5),
                                            ExposedSetting.Value("6", R.string.value_ds_color_6),
                                            ExposedSetting.Value("7", R.string.value_ds_color_7),
                                            ExposedSetting.Value("8", R.string.value_ds_color_8),
                                            ExposedSetting.Value("9", R.string.value_ds_color_9),
                                            ExposedSetting.Value("10", R.string.value_ds_color_10),
                                            ExposedSetting.Value("11", R.string.value_ds_color_11),
                                            ExposedSetting.Value("12", R.string.value_ds_color_12),
                                            ExposedSetting.Value("13", R.string.value_ds_color_13),
                                            ExposedSetting.Value("14", R.string.value_ds_color_14),
                                            ExposedSetting.Value("3", R.string.value_ds_color_3),
                                            ExposedSetting.Value("15", R.string.value_ds_color_15),
                                            ExposedSetting.Value("1", R.string.value_ds_color_1),
                                        ),
                                        section = 1,
                                    ),
                                ),
                            exposedAdvancedSettings =
                                listOf(
                                    ExposedSetting(
                                        "melonds_threaded_renderer",
                                        R.string.setting_melonds_threaded_renderer,
                                        section = 2,
                                    ),
                                ),
                            defaultSettings =
                                listOf(
                                    CoreVariable("melonds_number_of_screen_layouts", "2"),
                                    CoreVariable("melonds_screen_layout1", ExposedSetting.SCREENS_LAYOUT_AUTO),
                                    CoreVariable("melonds_screen_layout2", "left-right"),
                                    CoreVariable("melonds_battery_update_interval", "60"),
                                    // The DS username set in Lemuroid-S (Core settings), else "melonDS DS".
                                    CoreVariable("melonds_firmware_username", "guess_username"),
                                    CoreVariable("melonds_touch_mode", "touch"),
                                    CoreVariable("melonds_threaded_renderer", "enabled"),
                                    // Lemuroid-S: always the fastest CPU emulation (no longer a setting).
                                    CoreVariable("melonds_jit_enable", "enabled"),
                                    // melonDS DS: software rendering (its OpenGL renderer needs desktop
                                    // OpenGL); real BIOS/firmware from the bios folder when present,
                                    // otherwise its built-in replacements.
                                    CoreVariable("melonds_render_mode", "software"),
                                    CoreVariable("melonds_sysfile_mode", "native"),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.MELONDS),
                                ),
                            statesVersion = 3,
                            supportsMicrophone = true,
                        ),
                    ),
                    uniqueExtensions = listOf("nds"),
                    hasTouchScreen = true,
                ),
                GameSystem(
                    SystemID.ATARI7800,
                    "Atari - 7800",
                    R.string.game_system_title_atari7800,
                    R.string.game_system_abbr_atari7800,
                    listOf(
                        SystemCoreConfig(
                            CoreID.PROSYSTEM,
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.ATARI7800),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("a78"),
                    supportedExtensions = listOf("bin"),
                ),
                GameSystem(
                    SystemID.LYNX,
                    "Atari - Lynx",
                    R.string.game_system_title_lynx,
                    R.string.game_system_abbr_lynx,
                    listOf(
                        SystemCoreConfig(
                            CoreID.HANDY,
                            requiredBIOSFiles =
                                listOf(
                                    "lynxboot.img",
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.LYNX),
                                ),
                            defaultSettings =
                                listOf(
                                    CoreVariable("handy_rot", "Auto"),
                                    CoreVariable("handy_refresh_rate", "60"),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("lnx"),
                ),
                GameSystem(
                    SystemID.PC_ENGINE,
                    "NEC - PC Engine - TurboGrafx 16",
                    R.string.game_system_title_pce,
                    R.string.game_system_abbr_pce,
                    listOf(
                        SystemCoreConfig(
                            CoreID.MEDNAFEN_PCE_FAST,
                            exposedAdvancedSettings =
                                listOf(
                                    ExposedSetting("pce_fast_nospritelimit", R.string.setting_fceumm_nospritelimit),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.PCE),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("pce"),
                    supportedExtensions = listOf("bin"),
                ),
                GameSystem(
                    SystemID.NGP,
                    "SNK - Neo Geo Pocket",
                    R.string.game_system_title_ngp,
                    R.string.game_system_abbr_ngp,
                    listOf(
                        SystemCoreConfig(
                            CoreID.MEDNAFEN_NGP,
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "ngp_language",
                                        R.string.setting_ngp_language,
                                        arrayListOf(
                                            ExposedSetting.Value("english", R.string.value_language_english),
                                            ExposedSetting.Value("japanese", R.string.value_language_japanese),
                                        ),
                                    ),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.NGP),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("ngp"),
                ),
                GameSystem(
                    SystemID.NGC,
                    "SNK - Neo Geo Pocket Color",
                    R.string.game_system_title_ngc,
                    R.string.game_system_abbr_ngc,
                    listOf(
                        SystemCoreConfig(
                            CoreID.MEDNAFEN_NGP,
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "ngp_language",
                                        R.string.setting_ngp_language,
                                        arrayListOf(
                                            ExposedSetting.Value("english", R.string.value_language_english),
                                            ExposedSetting.Value("japanese", R.string.value_language_japanese),
                                        ),
                                    ),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.NGP),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("ngc"),
                ),
                GameSystem(
                    SystemID.WS,
                    "Bandai - WonderSwan",
                    R.string.game_system_title_ws,
                    R.string.game_system_abbr_ws,
                    listOf(
                        SystemCoreConfig(
                            CoreID.MEDNAFEN_WSWAN,
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.WS_LANDSCAPE, ControllerConfigs.WS_PORTRAIT),
                                ),
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "wswan_rotate_display",
                                        R.string.setting_wswan_rotate_display,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                "landscape",
                                                R.string.value_wswan_rotate_display_landscape,
                                            ),
                                            ExposedSetting.Value(
                                                "portrait",
                                                R.string.value_wswan_rotate_display_portrait,
                                            ),
                                        ),
                                    ),
                                    ExposedSetting(
                                        "wswan_mono_palette",
                                        R.string.setting_wswan_mono_palette,
                                    ),
                                ),
                            defaultSettings =
                                listOf(
                                    CoreVariable("wswan_rotate_display", "landscape"),
                                    CoreVariable("wswan_mono_palette", "wonderswan"),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("ws"),
                ),
                GameSystem(
                    SystemID.WSC,
                    "Bandai - WonderSwan Color",
                    R.string.game_system_title_wsc,
                    R.string.game_system_abbr_wsc,
                    listOf(
                        SystemCoreConfig(
                            CoreID.MEDNAFEN_WSWAN,
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.WS_LANDSCAPE, ControllerConfigs.WS_PORTRAIT),
                                ),
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "wswan_rotate_display",
                                        R.string.setting_wswan_rotate_display,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                "landscape",
                                                R.string.value_wswan_rotate_display_landscape,
                                            ),
                                            ExposedSetting.Value(
                                                "portrait",
                                                R.string.value_wswan_rotate_display_portrait,
                                            ),
                                        ),
                                    ),
                                ),
                            defaultSettings =
                                listOf(
                                    CoreVariable("wswan_rotate_display", "landscape"),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("wsc"),
                ),
                GameSystem(
                    SystemID.DOS,
                    "DOS",
                    R.string.game_system_title_dos,
                    R.string.game_system_abbr_dos,
                    listOf(
                        SystemCoreConfig(
                            CoreID.DOSBOX_PURE,
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "dosbox_pure_cycles",
                                        R.string.setting_dosbox_pure_cycles,
                                        arrayListOf(
                                            ExposedSetting.Value("auto", R.string.value_dosbox_cycles_auto),
                                            ExposedSetting.Value("max", R.string.value_dosbox_cycles_max),
                                            ExposedSetting.Value("315", R.string.value_dosbox_cycles_315),
                                            ExposedSetting.Value("1320", R.string.value_dosbox_cycles_1320),
                                            ExposedSetting.Value("2750", R.string.value_dosbox_cycles_2750),
                                            ExposedSetting.Value("4720", R.string.value_dosbox_cycles_4720),
                                            ExposedSetting.Value("7800", R.string.value_dosbox_cycles_7800),
                                            ExposedSetting.Value("13400", R.string.value_dosbox_cycles_13400),
                                            ExposedSetting.Value("26800", R.string.value_dosbox_cycles_26800),
                                            ExposedSetting.Value("77000", R.string.value_dosbox_cycles_77000),
                                            ExposedSetting.Value("200000", R.string.value_dosbox_cycles_200000),
                                            ExposedSetting.Value("500000", R.string.value_dosbox_cycles_500000),
                                            ExposedSetting.Value("1000000", R.string.value_dosbox_cycles_1000000),
                                        ),
                                    ),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.DOS_AUTO),
                                ),
                            statesSupported = false,
                        ),
                    ),
                    fastForwardSupport = false,
                    uniqueExtensions = listOf("dosz"),
                    scanOptions =
                        ScanOptions(
                            scanByFilename = false,
                            scanByUniqueExtension = true,
                            scanByPathAndFilename = false,
                            scanByPathAndSupportedExtensions = true,
                        ),
                ),
                GameSystem(
                    SystemID.SG1000,
                    "Sega - SG-1000",
                    R.string.game_system_title_sg1000,
                    R.string.game_system_abbr_sg1000,
                    listOf(
                        SystemCoreConfig(
                            CoreID.GENESIS_PLUS_GX,
                            // Lemuroid-S: the low-pass filter of the original consoles, on by default.
                            defaultSettings = listOf(CoreVariable("genesis_plus_gx_audio_filter", "low-pass")),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.SMS),
                                    1 to arrayListOf(ControllerConfigs.SMS),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("sg"),
                ),
                GameSystem(
                    SystemID.SEGA32X,
                    "Sega - 32X",
                    R.string.game_system_title_sega32x,
                    R.string.game_system_abbr_sega32x,
                    listOf(
                        SystemCoreConfig(
                            CoreID.PICODRIVE,
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.GENESIS_6, ControllerConfigs.GENESIS_3),
                                    1 to arrayListOf(ControllerConfigs.GENESIS_6, ControllerConfigs.GENESIS_3),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("32x"),
                ),
                GameSystem(
                    SystemID.ATARI5200,
                    "Atari - 5200",
                    R.string.game_system_title_atari5200,
                    R.string.game_system_abbr_atari5200,
                    listOf(
                        SystemCoreConfig(
                            CoreID.A5200,
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.SNES),
                                    1 to arrayListOf(ControllerConfigs.SNES),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("a52"),
                    supportedExtensions = listOf("a52", "bin"),
                    scanOptions =
                        ScanOptions(
                            scanByPathAndSupportedExtensions = true,
                        ),
                ),
                GameSystem(
                    SystemID.DREAMCAST,
                    "Sega - Dreamcast",
                    R.string.game_system_title_dreamcast,
                    R.string.game_system_abbr_dreamcast,
                    listOf(
                        SystemCoreConfig(
                            CoreID.FLYCAST,
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "reicast_widescreen_cheats",
                                        R.string.setting_reicast_widescreen_cheats,
                                    ),
                                    ExposedSetting(
                                        "reicast_internal_resolution",
                                        R.string.setting_ppsspp_internal_resolution,
                                        descriptionId = R.string.setting_description_internal_resolution,
                                        values =
                                            arrayListOf(
                                                ExposedSetting.Value("640x480", R.string.value_resolution_native_480p),
                                                ExposedSetting.Value("960x720", R.string.value_scale_1_5x_720p),
                                                ExposedSetting.Value("1280x960", R.string.value_scale_2x_960p),
                                            ),
                                        raisesResolution = true,
                                    ),
                                ),
                            defaultSettings =
                                listOf(
                                    CoreVariable("reicast_frame_skipping", "disabled"),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.PSX_DUALSHOCK),
                                    1 to arrayListOf(ControllerConfigs.PSX_DUALSHOCK),
                                ),
                            rumbleSupported = true,
                            supportsLibretroVFS = true,
                        ),
                    ),
                    uniqueExtensions = listOf("gdi", "cdi"),
                    supportedExtensions = listOf("gdi", "cdi", "chd", "m3u"),
                    scanOptions =
                        ScanOptions(
                            scanByPathAndSupportedExtensions = true,
                        ),
                ),
                GameSystem(
                    SystemID.NEOGEOCD,
                    "SNK - Neo Geo CD",
                    R.string.game_system_title_neogeocd,
                    R.string.game_system_abbr_neogeocd,
                    listOf(
                        SystemCoreConfig(
                            CoreID.NEOCD,
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.FB_NEO_4),
                                    1 to arrayListOf(ControllerConfigs.FB_NEO_4),
                                ),
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "neocd_loadskip",
                                        R.string.setting_neocd_loadskip,
                                        arrayListOf(
                                            ExposedSetting.Value("Off", R.string.value_disabled),
                                            ExposedSetting.Value("On", R.string.value_enabled),
                                        ),
                                    ),
                                ),
                            // Lemuroid-S: the CD loading screens are skipped (the core's default).
                            defaultSettings = listOf(CoreVariable("neocd_loadskip", "On")),
                            supportsLibretroVFS = true,
                        ),
                    ),
                    uniqueExtensions = listOf(),
                    supportedExtensions = listOf("cue", "chd"),
                    scanOptions =
                        ScanOptions(
                            scanByFilename = false,
                            scanByUniqueExtension = false,
                            scanByPathAndSupportedExtensions = true,
                        ),
                ),
                GameSystem(
                    SystemID.VIRTUALBOY,
                    "Nintendo - Virtual Boy",
                    R.string.game_system_title_virtualboy,
                    R.string.game_system_abbr_virtualboy,
                    listOf(
                        SystemCoreConfig(
                            CoreID.MEDNAFEN_VB,
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.SNES),
                                    1 to arrayListOf(ControllerConfigs.SNES),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("vb", "vboy"),
                ),
                GameSystem(
                    SystemID.POKEMINI,
                    "Nintendo - Pokemon Mini",
                    R.string.game_system_title_pokemini,
                    R.string.game_system_abbr_pokemini,
                    listOf(
                        SystemCoreConfig(
                            CoreID.POKEMINI,
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "pokemini_palette",
                                        R.string.setting_pokemini_palette,
                                        arrayListOf(
                                            ExposedSetting.Value("Default", R.string.value_pokemini_palette_default),
                                            ExposedSetting.Value("Old", R.string.value_pokemini_palette_old),
                                            ExposedSetting.Value(
                                                "Monochrome",
                                                R.string.value_pokemini_palette_monochrome,
                                            ),
                                            ExposedSetting.Value(
                                                "Monochrome Vector",
                                                R.string.value_pokemini_palette_monochrome_inverted,
                                            ),
                                            ExposedSetting.Value("Green", R.string.value_pokemini_palette_green),
                                            ExposedSetting.Value(
                                                "Green Vector",
                                                R.string.value_pokemini_palette_green_inverted,
                                            ),
                                            ExposedSetting.Value("Red", R.string.value_pokemini_palette_red),
                                            ExposedSetting.Value(
                                                "Red Vector",
                                                R.string.value_pokemini_palette_red_inverted,
                                            ),
                                            ExposedSetting.Value("Blue", R.string.value_pokemini_palette_blue),
                                            ExposedSetting.Value(
                                                "Blue Vector",
                                                R.string.value_pokemini_palette_blue_inverted,
                                            ),
                                            ExposedSetting.Value("Blue LCD", R.string.value_pokemini_palette_blue_lcd),
                                            ExposedSetting.Value("LEDBacklight", R.string.value_pokemini_palette_led),
                                            ExposedSetting.Value("Sepia", R.string.value_pokemini_palette_sepia),
                                            ExposedSetting.Value(
                                                "Girl Power",
                                                R.string.value_pokemini_palette_girl_power,
                                            ),
                                        ),
                                    ),
                                ),
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.GBA),
                                    1 to arrayListOf(ControllerConfigs.GBA),
                                ),
                            rumbleSupported = true,
                        ),
                    ),
                    uniqueExtensions = listOf("min"),
                ),
                GameSystem(
                    SystemID.VECTREX,
                    "GCE - Vectrex",
                    R.string.game_system_title_vectrex,
                    R.string.game_system_abbr_vectrex,
                    listOf(
                        SystemCoreConfig(
                            CoreID.VECX,
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.SNES),
                                    1 to arrayListOf(ControllerConfigs.SNES),
                                ),
                        ),
                    ),
                    uniqueExtensions = listOf("vec"),
                    supportedExtensions = listOf("vec", "gam", "bin"),
                    scanOptions =
                        ScanOptions(
                            scanByPathAndSupportedExtensions = true,
                        ),
                ),
                GameSystem(
                    SystemID.COLECOVISION,
                    "Coleco - ColecoVision",
                    R.string.game_system_title_colecovision,
                    R.string.game_system_abbr_colecovision,
                    listOf(
                        SystemCoreConfig(
                            CoreID.GEARCOLECO,
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.COLECOVISION),
                                    1 to arrayListOf(ControllerConfigs.COLECOVISION),
                                ),
                            requiredBIOSFiles = listOf("colecovision.rom"),
                        ),
                    ),
                    uniqueExtensions = listOf("col", "cv"),
                    supportedExtensions = listOf("col", "cv", "rom", "bin"),
                    scanOptions =
                        ScanOptions(
                            scanByPathAndSupportedExtensions = true,
                        ),
                ),
                GameSystem(
                    SystemID.INTELLIVISION,
                    "Mattel - Intellivision",
                    R.string.game_system_title_intellivision,
                    R.string.game_system_abbr_intellivision,
                    listOf(
                        SystemCoreConfig(
                            CoreID.FREEINTV,
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.SNES),
                                    1 to arrayListOf(ControllerConfigs.SNES),
                                ),
                            requiredBIOSFiles = listOf("exec.bin", "grom.bin"),
                        ),
                    ),
                    uniqueExtensions = listOf("int"),
                    supportedExtensions = listOf("int", "rom", "bin"),
                    scanOptions =
                        ScanOptions(
                            scanByPathAndSupportedExtensions = true,
                        ),
                ),
                GameSystem(
                    SystemID.NINTENDO_3DS,
                    "Nintendo - Nintendo 3DS",
                    R.string.game_system_title_3ds,
                    R.string.game_system_abbr_3ds,
                    listOf(
                        SystemCoreConfig(
                            CoreID.CITRA,
                            controllerConfigs =
                                hashMapOf(
                                    0 to arrayListOf(ControllerConfigs.NINTENDO_3DS),
                                ),
                            // Azahar (Citra's successor). It picks Vulkan on Android by default;
                            // LibretroDroid renders with OpenGL ES, so ask for OpenGL.
                            defaultSettings =
                                listOf(
                                    CoreVariable("citra_graphics_api", "OpenGL"),
                                    // Lemuroid-S: screens top-bottom in portrait, left-right in landscape
                                    // (the app swaps in the core's value, like the DS).
                                    CoreVariable("citra_layout_option", ExposedSetting.SCREENS_LAYOUT_AUTO),
                                    // Lemuroid-S: the 3DS's own resolution and the fastest CPU emulation.
                                    CoreVariable("citra_resolution_factor", "1"),
                                    CoreVariable("citra_use_cpu_jit", "enabled"),
                                    CoreVariable("citra_shaders_accurate_mul", "disabled"),
                                    CoreVariable("citra_enable_touch_touchscreen", "enabled"),
                                    CoreVariable("citra_enable_mouse_touchscreen", "disabled"),
                                    // Lemuroid-S: compiled shaders are kept, so games stutter less next time.
                                    CoreVariable("citra_use_disk_shader_cache", "enabled"),
                                ),
                            exposedSettings =
                                listOf(
                                    ExposedSetting(
                                        "citra_layout_option",
                                        R.string.setting_citra_layout_option,
                                        arrayListOf(
                                            ExposedSetting.Value(
                                                ExposedSetting.SCREENS_LAYOUT_AUTO,
                                                R.string.value_citra_layout_option_auto,
                                            ),
                                            ExposedSetting.Value(
                                                "default",
                                                R.string.value_citra_layout_option_topbottom,
                                            ),
                                            ExposedSetting.Value(
                                                "side_by_side",
                                                R.string.value_citra_layout_option_sidebyside,
                                            ),
                                            ExposedSetting.Value(
                                                "large_screen",
                                                R.string.value_screens_layout_large_top,
                                            ),
                                            ExposedSetting.Value(
                                                "single_screen",
                                                R.string.value_screens_layout_top_only,
                                            ),
                                        ),
                                        appValues = setOf(ExposedSetting.SCREENS_LAYOUT_AUTO),
                                    ),
                                    ExposedSetting(
                                        "citra_shaders_accurate_mul",
                                        R.string.setting_citra_use_acc_mul,
                                    ),
                                    ExposedSetting(
                                        "citra_use_disk_shader_cache",
                                        R.string.setting_citra_shader_cache,
                                    ),
                                    ExposedSetting(
                                        "citra_resolution_factor",
                                        R.string.setting_ppsspp_internal_resolution,
                                        descriptionId = R.string.setting_description_internal_resolution,
                                        values =
                                            arrayListOf(
                                                ExposedSetting.Value("1", R.string.value_resolution_native_240p),
                                                ExposedSetting.Value("2", R.string.value_scale_2x_480p),
                                            ),
                                        raisesResolution = true,
                                    ),
                                ),
                            statesSupported = true,
                            supportsLibretroVFS = true,
                            supportedOnlyArchitectures = setOf("arm64-v8a"),
                        ),
                    ),
                    uniqueExtensions = listOf("3ds"),
                    hasTouchScreen = true,
                ),
            )

        /**
         * Lemuroid-S: systems kept in the code but hidden from the app until they work well enough:
         * they aren't scanned, listed or offered anywhere. None at the moment (3DS shown since 1.1.4).
         */
        val HIDDEN_SYSTEMS: Set<SystemID> = emptySet()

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

        /** Lemuroid-S: cores of the systems shown in the app. */
        fun visibleCores(): List<CoreID> = CoreID.values().filter { findSystemForCore(it).isNotEmpty() }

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
