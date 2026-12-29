// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit, based on Retrograde/Lemuroid by Filippo Scognamiglio (GameSystem.kt, ControllerConfigs.kt, CoreID.kt).
//
// The systems and cores data. Texts are string ids (see catalog.h).

#include "catalog.h"

namespace lemuroid::catalog {

namespace {

// Controllers shared by several systems or cores.
const ControllerConfig ATARI_2600 {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "ATARI2600",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig NES {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "NES",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig SNES {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "SNES",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS", "TILT_CONFIGURATION_L_R"},
};

// NeoBandit: a gamepad's d-pad and left stick only move the d-pad: Gearcoleco
// reads the left stick as keypad 9 (up/down) and 0 (left/right).
const ControllerConfig COLECOVISION {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "COLECOVISION",
    .mergeDPADAndLeftStickEvents = true,
    .mergeIntoDPADOnly = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig ATARI_5200 {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "ATARI5200",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig INTELLIVISION {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "INTELLIVISION",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig VECTREX {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "VECTREX",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig VIRTUALBOY {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "VIRTUALBOY",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS", "TILT_CONFIGURATION_L_R"},
};

const ControllerConfig POKEMINI {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "POKEMINI",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig SMS {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "SMS",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig GENESIS_6 {
    .name = "default_6",
    .displayName = "controller_genesis_6",
    .touchControllerId = "GENESIS_6",
    .mergeDPADAndLeftStickEvents = true,
    .libretroDescriptor = "MD Joypad 6 Button",
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig GENESIS_3 {
    .name = "default_3",
    .displayName = "controller_genesis_3",
    .touchControllerId = "GENESIS_3",
    .mergeDPADAndLeftStickEvents = true,
    .libretroDescriptor = "MD Joypad 3 Button",
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig GG {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "GG",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig GB {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "GB",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig GBA {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "GBA",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS", "TILT_CONFIGURATION_L_R"},
};

const ControllerConfig N64 {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "N64",
    .allowTouchRotation = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS", "TILT_CONFIGURATION_ANALOG_LEFT", "TILT_CONFIGURATION_L_R"},
};

const ControllerConfig PSX_STANDARD {
    .name = "standard",
    .displayName = "controller_standard",
    .touchControllerId = "PSX",
    .mergeDPADAndLeftStickEvents = true,
    .libretroDescriptor = "standard",
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS", "TILT_CONFIGURATION_L1_R1", "TILT_CONFIGURATION_L2_R2"},
};

const ControllerConfig PSX_DUALSHOCK {
    .name = "dualshock",
    .displayName = "controller_dualshock",
    .touchControllerId = "PSX_DUALSHOCK",
    .allowTouchRotation = true,
    .libretroDescriptor = "dualshock",
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS", "TILT_CONFIGURATION_ANALOG_LEFT", "TILT_CONFIGURATION_ANALOG_RIGHT", "TILT_CONFIGURATION_L1_R1", "TILT_CONFIGURATION_L2_R2"},
};

const ControllerConfig PSP {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "PSP",
    .allowTouchRotation = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS", "TILT_CONFIGURATION_ANALOG_LEFT", "TILT_CONFIGURATION_L_R"},
};

const ControllerConfig DREAMCAST {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "DREAMCAST",
    .allowTouchRotation = true,
    // Without it Flycast has no controller plugged in, nor the memory cards that go in it.
    .libretroDescriptor = "Controller",
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS", "TILT_CONFIGURATION_ANALOG_LEFT", "TILT_CONFIGURATION_L2_R2"},
};

const ControllerConfig FB_NEO_4 {
    .name = "default_4",
    .displayName = "controller_arcade_4",
    .touchControllerId = "ARCADE_4",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig FB_NEO_6 {
    .name = "default_6",
    .displayName = "controller_arcade_6",
    .touchControllerId = "ARCADE_6",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig MAME_2003_4 {
    .name = "default_4",
    .displayName = "controller_arcade_4",
    .touchControllerId = "ARCADE_4",
    .mergeDPADAndLeftStickEvents = true,
    .libretroDescriptor = "RetroPad",
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig MAME_2003_6 {
    .name = "default_6",
    .displayName = "controller_arcade_6",
    .touchControllerId = "ARCADE_6",
    .mergeDPADAndLeftStickEvents = true,
    // Its two rows of three are the machine's, as in FBNeo. With "RetroPad", punches and kicks are mixed up.
    .libretroDescriptor = "6-Button",
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig MELONDS {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "MELONDS",
    .allowTouchOverlay = false,
    .landscapeSideMaxFraction = 0.2f,
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS", "TILT_CONFIGURATION_L_R"},
};

const ControllerConfig LYNX {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "LYNX",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig ATARI7800 {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "ATARI7800",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig PCE {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "PCE",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS", "TILT_CONFIGURATION_L_R"},
};

const ControllerConfig NGP {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "NGP",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig DOS_AUTO {
    .name = "auto",
    .displayName = "controller_dos_auto",
    .touchControllerId = "DOS",
    .allowTouchRotation = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS", "TILT_CONFIGURATION_ANALOG_LEFT", "TILT_CONFIGURATION_ANALOG_RIGHT", "TILT_CONFIGURATION_L1_R1", "TILT_CONFIGURATION_L2_R2"},
};

const ControllerConfig WS_LANDSCAPE {
    .name = "landscape",
    .displayName = "controller_landscape",
    .touchControllerId = "WS_LANDSCAPE",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig WS_PORTRAIT {
    .name = "portrait",
    .displayName = "controller_portrait",
    .touchControllerId = "WS_PORTRAIT",
    .mergeDPADAndLeftStickEvents = true,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS"},
};

const ControllerConfig NINTENDO_3DS {
    .name = "default",
    .displayName = "controller_default",
    .touchControllerId = "NINTENDO_3DS",
    .allowTouchOverlay = false,
    .tiltConfigurations = {"TILT_CONFIGURATION_DISABLED", "TILT_CONFIGURATION_CROSS", "TILT_CONFIGURATION_ANALOG_LEFT", "TILT_CONFIGURATION_L_R"},
};

} // namespace

const std::vector<Core>& cores() {
    static const std::vector<Core> CORES = {
        {"STELLA", "stella", "Stella", "libstella_libretro_android.so"},
        {"FCEUMM", "fceumm", "FCEUmm", "libfceumm_libretro_android.so"},
        {"SNES9X", "snes9x", "Snes9x", "libsnes9x_libretro_android.so"},
        {"GENESIS_PLUS_GX", "genesis_plus_gx", "Genesis Plus GX", "libgenesis_plus_gx_libretro_android.so"},
        {"GAMBATTE", "gambatte", "Gambatte", "libgambatte_libretro_android.so"},
        {"MGBA", "mgba", "mGBA", "libmgba_libretro_android.so"},
        {"MUPEN64_PLUS_NEXT", "mupen64plus_next_gles3", "Mupen64Plus", "libmupen64plus_next_gles3_libretro_android.so"},
        {"PCSX_REARMED", "pcsx_rearmed", "PCSXReARMed", "libpcsx_rearmed_libretro_android.so"},
        {"PPSSPP", "ppsspp", "PPSSPP", "libppsspp_libretro_android.so"},
        {"FBNEO", "fbneo", "FBNeo", "libfbneo_libretro_android.so"},
        {"MAME2003PLUS", "mame2003_plus", "MAME2003 Plus", "libmame2003_plus_libretro_android.so"},
        {"MELONDS", "melondsds", "melonDS DS", "libmelondsds_libretro_android.so"},
        {"HANDY", "handy", "Handy", "libhandy_libretro_android.so"},
        {"MEDNAFEN_PCE_FAST", "mednafen_pce_fast", "PCEFast", "libmednafen_pce_fast_libretro_android.so"},
        {"PROSYSTEM", "prosystem", "ProSystem", "libprosystem_libretro_android.so"},
        {"MEDNAFEN_NGP", "mednafen_ngp", "Mednafen NGP", "libmednafen_ngp_libretro_android.so"},
        {"MEDNAFEN_WSWAN", "mednafen_wswan", "Beetle Cygne", "libmednafen_wswan_libretro_android.so"},
        {"CITRA", "azahar", "Azahar", "libazahar_libretro_android.so"},
        {"DOSBOX_PURE", "dosbox_pure", "DosBox Pure", "libdosbox_pure_libretro_android.so"},
        {"PICODRIVE", "picodrive", "PicoDrive", "libpicodrive_libretro_android.so"},
        {"A5200", "a5200", "a5200", "liba5200_libretro_android.so"},
        {"FLYCAST", "flycast", "Flycast", "libflycast_libretro_android.so"},
        {"NEOCD", "neocd", "NeoCD", "libneocd_libretro_android.so"},
        {"MEDNAFEN_VB", "mednafen_vb", "Beetle VB", "libmednafen_vb_libretro_android.so"},
        {"POKEMINI", "pokemini", "PokeMini", "libpokemini_libretro_android.so"},
        {"VECX", "vecx", "vecx", "libvecx_libretro_android.so"},
        {"GEARCOLECO", "gearcoleco", "Gearcoleco", "libgearcoleco_libretro_android.so"},
        {"FREEINTV", "freeintv", "FreeIntv", "libfreeintv_libretro_android.so"},
    };
    return CORES;
}

const std::vector<std::string>& hiddenSystems() {
    // None at the moment (3DS shown since 1.1.4).
    static const std::vector<std::string> HIDDEN = {};
    return HIDDEN;
}

const std::vector<GameSystem>& allSystems() {
    static const std::vector<GameSystem> SYSTEMS = {
        {
            .id = "ATARI2600",
            .dbName = "atari2600",
            .folder = "atari2600",
            .romFolder = "Atari2600",
            .libretroFullName = "Atari - 2600",
            .title = "game_system_title_atari2600",
            .shortTitle = "game_system_abbr_atari2600",
            .cores = {
                {
                    .coreId = "STELLA",
                    .controllers = {
                        {0, {ATARI_2600}},
                    },
                    .exposedSettings = {
                        {
                            .key = "stella_filter",
                            .title = "setting_stella_filter",
                            .values = {
                                {"disabled", "value_stella_filter_disabled"},
                                {"composite", "value_stella_filter_composite"},
                                {"s-video", "value_stella_filter_svideo"},
                                {"rgb", "value_stella_filter_rgb"},
                                {"badly adjusted", "value_stella_filter_badlyadjusted"},
                            },
                        },
                        {
                            .key = "stella_crop_hoverscan",
                            .title = "setting_stella_crop_hoverscan",
                        },
                    },
                },
            },
            .uniqueExtensions = {"a26"},
        },
        {
            .id = "NES",
            .dbName = "nes",
            .folder = "nes",
            .romFolder = "NES",
            .libretroFullName = "Nintendo - Nintendo Entertainment System",
            .title = "game_system_title_nes",
            .shortTitle = "game_system_abbr_nes",
            .cores = {
                {
                    .coreId = "FCEUMM",
                    .controllers = {
                        {0, {NES}},
                    },
                    .exposedSettings = {
                        {
                            .key = "fceumm_palette",
                            .title = "setting_fceumm_palette",
                            .values = {
                                {"default", "value_fceumm_palette_default"},
                                {"rgb", "value_fceumm_palette_rgb"},
                                {"smooth-fbx", "value_fceumm_palette_smooth_fbx"},
                                {"sony-cxa2025as-us", "value_fceumm_palette_sony"},
                                {"wii-vc", "value_fceumm_palette_wii_vc"},
                            },
                        },
                        {
                            .key = "fceumm_sndquality",
                            .title = "setting_fceumm_sndquality",
                            .values = {
                                {"Low", "value_quality_low"},
                                {"High", "value_quality_high"},
                                {"Very High", "value_quality_very_high"},
                            },
                            .section = 1,
                        },
                        {
                            .key = "fceumm_sndlowpass",
                            .title = "setting_fceumm_sndlowpass",
                            .section = 1,
                        },
                    },
                    .exposedAdvancedSettings = {
                        {
                            .key = "fceumm_nospritelimit",
                            .title = "setting_fceumm_nospritelimit",
                            .section = 2,
                        },
                    },
                    .defaultSettings = {
                        {"fceumm_ntsc_filter", "disabled"},
                    },
                },
            },
            .uniqueExtensions = {"nes"},
        },
        {
            .id = "SNES",
            .dbName = "snes",
            .folder = "snes",
            .romFolder = "SNES",
            .libretroFullName = "Nintendo - Super Nintendo Entertainment System",
            .title = "game_system_title_snes",
            .shortTitle = "game_system_abbr_snes",
            .cores = {
                {
                    .coreId = "SNES9X",
                    .controllers = {
                        {0, {SNES}},
                        {1, {SNES}},
                    },
                    // NeoBandit: the same TV effect setting as Genesis.
                    .exposedSettings = {
                        {
                            .key = "snes9x_blargg",
                            .title = "setting_genesis_plus_gx_blargg_ntsc_filter",
                            .values = {
                                {"disabled", "value_genesis_plus_gx_blargg_ntsc_filter_disabled"},
                                {"monochrome", "value_genesis_plus_gx_blargg_ntsc_filter_monochrome"},
                                {"composite", "value_genesis_plus_gx_blargg_ntsc_filter_composite"},
                                {"s-video", "value_genesis_plus_gx_blargg_ntsc_filter_svideo"},
                                {"rgb", "value_genesis_plus_gx_blargg_ntsc_filter_rgb"},
                            },
                        },
                        {
                            .key = "snes9x_overclock_superfx",
                            .title = "setting_snes9x_overclock_superfx",
                            .section = 1,
                            .offeredValues = std::vector<std::string>{"50%", "60%", "70%", "80%", "90%", "100%", "150%", "200%"},
                        },
                    },
                    .defaultSettings = {
                        {"snes9x_reduce_sprite_flicker", "enabled"},
                        {"snes9x_blargg", "disabled"},
                        {"snes9x_overscan", "enabled"},
                    },
                },
            },
            .uniqueExtensions = {"smc", "sfc"},
        },
        {
            .id = "SMS",
            .dbName = "sms",
            .folder = "mastersystem",
            .romFolder = "MasterSystem",
            .libretroFullName = "Sega - Master System - Mark III",
            .title = "game_system_title_sms",
            .shortTitle = "game_system_abbr_sms",
            .cores = {
                {
                    .coreId = "GENESIS_PLUS_GX",
                    .controllers = {
                        {0, {SMS}},
                    },
                    .exposedSettings = {
                        {
                            .key = "genesis_plus_gx_blargg_ntsc_filter",
                            .title = "setting_genesis_plus_gx_blargg_ntsc_filter",
                            .values = {
                                {"disabled", "value_genesis_plus_gx_blargg_ntsc_filter_disabled"},
                                {"monochrome", "value_genesis_plus_gx_blargg_ntsc_filter_monochrome"},
                                {"composite", "value_genesis_plus_gx_blargg_ntsc_filter_composite"},
                                {"svideo", "value_genesis_plus_gx_blargg_ntsc_filter_svideo"},
                                {"rgb", "value_genesis_plus_gx_blargg_ntsc_filter_rgb"},
                            },
                        },
                        {
                            .key = "genesis_plus_gx_audio_filter",
                            .title = "setting_mgba_audio_low_pass_filter",
                            .values = {
                                {"disabled", "value_disabled"},
                                {"low-pass", "value_enabled"},
                            },
                            .section = 1,
                        },
                        {
                            .key = "genesis_plus_gx_lowpass_range",
                            .title = "setting_mgba_audio_low_pass_range",
                            .section = 1,
                            .offeredValues = std::vector<std::string>{"10", "20", "30", "40", "50", "60", "70", "80", "90"},
                        },
                    },
                    .exposedAdvancedSettings = {
                        {
                            .key = "genesis_plus_gx_no_sprite_limit",
                            .title = "setting_genesis_plus_gx_no_sprite_limit",
                        },
                    },
                    .defaultSettings = {
                        // NeoBandit: the low-pass filter of the original consoles, on by default.
                        {"genesis_plus_gx_audio_filter", "low-pass"},
                    },
                },
            },
            .uniqueExtensions = {"sms"},
        },
        {
            .id = "GENESIS",
            .dbName = "md",
            .folder = "genesis",
            .romFolder = "Genesis",
            .libretroFullName = "Sega - Mega Drive - Genesis",
            .title = "game_system_title_genesis",
            .shortTitle = "game_system_abbr_genesis",
            .cores = {
                {
                    .coreId = "GENESIS_PLUS_GX",
                    .controllers = {
                        {0, {GENESIS_3, GENESIS_6}},
                        {1, {GENESIS_3, GENESIS_6}},
                        {2, {GENESIS_3, GENESIS_6}},
                        {3, {GENESIS_3, GENESIS_6}},
                    },
                    .exposedSettings = {
                        {
                            .key = "genesis_plus_gx_blargg_ntsc_filter",
                            .title = "setting_genesis_plus_gx_blargg_ntsc_filter",
                            .values = {
                                {"disabled", "value_genesis_plus_gx_blargg_ntsc_filter_disabled"},
                                {"monochrome", "value_genesis_plus_gx_blargg_ntsc_filter_monochrome"},
                                {"composite", "value_genesis_plus_gx_blargg_ntsc_filter_composite"},
                                {"svideo", "value_genesis_plus_gx_blargg_ntsc_filter_svideo"},
                                {"rgb", "value_genesis_plus_gx_blargg_ntsc_filter_rgb"},
                            },
                        },
                        {
                            .key = "genesis_plus_gx_audio_filter",
                            .title = "setting_mgba_audio_low_pass_filter",
                            .values = {
                                {"disabled", "value_disabled"},
                                {"low-pass", "value_enabled"},
                            },
                            .section = 1,
                        },
                        {
                            .key = "genesis_plus_gx_lowpass_range",
                            .title = "setting_mgba_audio_low_pass_range",
                            .section = 1,
                            .offeredValues = std::vector<std::string>{"10", "20", "30", "40", "50", "60", "70", "80", "90"},
                        },
                    },
                    .exposedAdvancedSettings = {
                        {
                            .key = "genesis_plus_gx_no_sprite_limit",
                            .title = "setting_genesis_plus_gx_no_sprite_limit",
                        },
                    },
                    .defaultSettings = {
                        // NeoBandit: the low-pass filter of the original consoles, on by default.
                        {"genesis_plus_gx_audio_filter", "low-pass"},
                    },
                },
            },
            .uniqueExtensions = {"gen", "smd", "md"},
        },
        {
            .id = "SEGACD",
            .dbName = "scd",
            .folder = "segacd",
            .romFolder = "SegaCD",
            .libretroFullName = "Sega - Mega-CD - Sega CD",
            .title = "game_system_title_scd",
            .shortTitle = "game_system_abbr_scd",
            .cores = {
                {
                    .coreId = "GENESIS_PLUS_GX",
                    .controllers = {
                        {0, {GENESIS_3, GENESIS_6}},
                        {1, {GENESIS_3, GENESIS_6}},
                        {2, {GENESIS_3, GENESIS_6}},
                        {3, {GENESIS_3, GENESIS_6}},
                    },
                    .exposedSettings = {
                        {
                            .key = "genesis_plus_gx_blargg_ntsc_filter",
                            .title = "setting_genesis_plus_gx_blargg_ntsc_filter",
                            .values = {
                                {"disabled", "value_genesis_plus_gx_blargg_ntsc_filter_disabled"},
                                {"monochrome", "value_genesis_plus_gx_blargg_ntsc_filter_monochrome"},
                                {"composite", "value_genesis_plus_gx_blargg_ntsc_filter_composite"},
                                {"svideo", "value_genesis_plus_gx_blargg_ntsc_filter_svideo"},
                                {"rgb", "value_genesis_plus_gx_blargg_ntsc_filter_rgb"},
                            },
                        },
                        {
                            .key = "genesis_plus_gx_audio_filter",
                            .title = "setting_mgba_audio_low_pass_filter",
                            .values = {
                                {"disabled", "value_disabled"},
                                {"low-pass", "value_enabled"},
                            },
                            .section = 1,
                        },
                        {
                            .key = "genesis_plus_gx_lowpass_range",
                            .title = "setting_mgba_audio_low_pass_range",
                            .section = 1,
                            .offeredValues = std::vector<std::string>{"10", "20", "30", "40", "50", "60", "70", "80", "90"},
                        },
                    },
                    .exposedAdvancedSettings = {
                        {
                            .key = "genesis_plus_gx_no_sprite_limit",
                            .title = "setting_genesis_plus_gx_no_sprite_limit",
                        },
                    },
                    .defaultSettings = {
                        // NeoBandit: the low-pass filter of the original consoles, on by default.
                        {"genesis_plus_gx_audio_filter", "low-pass"},
                        // Saves per game: the console's memory only holds a few games.
                        {"genesis_plus_gx_system_bram", "per game"},
                        {"genesis_plus_gx_cart_bram", "per game"},
                    },
                    .regionalBIOSFiles = {{"Europe", "bios_CD_E.bin"}, {"Japan", "bios_CD_J.bin"}, {"USA", "bios_CD_U.bin"}},
                },
            },
            .uniqueExtensions = {},
            .scanOptions = {
                .scanByFilename = false,
                .scanByUniqueExtension = false,
            },
            .supportedExtensions = {"cue", "iso", "chd"},
        },
        {
            .id = "GG",
            .dbName = "gg",
            .folder = "gamegear",
            .romFolder = "GameGear",
            .libretroFullName = "Sega - Game Gear",
            .title = "game_system_title_gg",
            .shortTitle = "game_system_abbr_gg",
            .cores = {
                {
                    .coreId = "GENESIS_PLUS_GX",
                    .controllers = {
                        {0, {GG}},
                    },
                    .exposedSettings = {
                        {
                            .key = "genesis_plus_gx_lcd_filter",
                            .title = "setting_genesis_plus_gx_lcd_filter",
                        },
                        {
                            .key = "genesis_plus_gx_audio_filter",
                            .title = "setting_mgba_audio_low_pass_filter",
                            .values = {
                                {"disabled", "value_disabled"},
                                {"low-pass", "value_enabled"},
                            },
                            .section = 1,
                        },
                        {
                            .key = "genesis_plus_gx_lowpass_range",
                            .title = "setting_mgba_audio_low_pass_range",
                            .section = 1,
                            .offeredValues = std::vector<std::string>{"10", "20", "30", "40", "50", "60", "70", "80", "90"},
                        },
                    },
                    .exposedAdvancedSettings = {
                        {
                            .key = "genesis_plus_gx_no_sprite_limit",
                            .title = "setting_genesis_plus_gx_no_sprite_limit",
                        },
                    },
                    .defaultSettings = {
                        // NeoBandit: the low-pass filter of the original consoles, on by default.
                        {"genesis_plus_gx_audio_filter", "low-pass"},
                    },
                },
            },
            .uniqueExtensions = {"gg"},
        },
        {
            .id = "GB",
            .dbName = "gb",
            .folder = "gb",
            .romFolder = "GB",
            .libretroFullName = "Nintendo - Game Boy",
            .title = "game_system_title_gb",
            .shortTitle = "game_system_abbr_gb",
            .cores = {
                {
                    .coreId = "GAMBATTE",
                    .controllers = {
                        {0, {GB}},
                    },
                    .exposedSettings = {
                        {
                            .key = "gambatte_gb_colorization",
                            .title = "setting_gambatte_gb_colorization",
                            .values = {
                                {"disabled", "value_gambatte_colorization_disabled"},
                                {"auto", "value_gambatte_colorization_auto"},
                                {"GBC", "value_gambatte_colorization_gbc"},
                                {"SGB", "value_gambatte_colorization_sgb"},
                                {"internal", "value_gambatte_colorization_internal"},
                            },
                        },
                        {
                            .key = "gambatte_gb_internal_palette",
                            .title = "setting_gambatte_gb_internal_palette",
                        },
                        {
                            .key = "gambatte_gbc_color_correction",
                            .title = "setting_gambatte_gbc_color_correction",
                            .values = {
                                {"GBC only", "value_gambatte_gbc_color_correction_gbc_only"},
                                {"always", "value_gambatte_gbc_color_correction_always"},
                                {"disabled", "value_gambatte_gbc_color_correction_disabled"},
                            },
                        },
                        {
                            .key = "gambatte_mix_frames",
                            .title = "setting_gambatte_mix_frames",
                            .values = {
                                {"disabled", "value_gambatte_mix_frames_disabled"},
                                {"mix", "value_gambatte_mix_frames_mix"},
                                {"lcd_ghosting", "value_gambatte_mix_frames_lcd_ghosting"},
                                {"lcd_ghosting_fast", "value_gambatte_mix_frames_lcd_ghosting_fast"},
                            },
                            .section = 1,
                        },
                        {
                            .key = "gambatte_dark_filter_level",
                            .title = "setting_gambatte_dark_filter_level",
                            .section = 1,
                            .offeredValues = std::vector<std::string>{"0", "10", "20", "30", "40", "50"},
                        },
                        {
                            .key = "gambatte_gb_bootloader",
                            .title = "setting_gambatte_gb_bootloader",
                            .section = 2,
                        },
                    },
                    .defaultSettings = {
                        {"gambatte_gb_colorization", "auto"},
                    },
                },
            },
            .uniqueExtensions = {"gb"},
        },
        {
            .id = "GBC",
            .dbName = "gbc",
            .folder = "gbc",
            .romFolder = "GBC",
            .libretroFullName = "Nintendo - Game Boy Color",
            .title = "game_system_title_gbc",
            .shortTitle = "game_system_abbr_gbc",
            .cores = {
                {
                    .coreId = "GAMBATTE",
                    .controllers = {
                        {0, {GB}},
                    },
                    .exposedSettings = {
                        {
                            .key = "gambatte_gbc_color_correction",
                            .title = "setting_gambatte_gbc_color_correction",
                            .values = {
                                {"GBC only", "value_gambatte_gbc_color_correction_gbc_only"},
                                {"always", "value_gambatte_gbc_color_correction_always"},
                                {"disabled", "value_gambatte_gbc_color_correction_disabled"},
                            },
                        },
                        {
                            .key = "gambatte_mix_frames",
                            .title = "setting_gambatte_mix_frames",
                            .values = {
                                {"disabled", "value_gambatte_mix_frames_disabled"},
                                {"mix", "value_gambatte_mix_frames_mix"},
                                {"lcd_ghosting", "value_gambatte_mix_frames_lcd_ghosting"},
                                {"lcd_ghosting_fast", "value_gambatte_mix_frames_lcd_ghosting_fast"},
                            },
                            .section = 1,
                        },
                        {
                            .key = "gambatte_dark_filter_level",
                            .title = "setting_gambatte_dark_filter_level",
                            .section = 1,
                            .offeredValues = std::vector<std::string>{"0", "10", "20", "30", "40", "50"},
                        },
                        {
                            .key = "gambatte_gb_bootloader",
                            .title = "setting_gambatte_gb_bootloader",
                            .section = 2,
                        },
                    },
                    .rumbleSupported = true,
                },
            },
            .uniqueExtensions = {"gbc"},
        },
        {
            .id = "GBA",
            .dbName = "gba",
            .folder = "gba",
            .romFolder = "GBA",
            .libretroFullName = "Nintendo - Game Boy Advance",
            .title = "game_system_title_gba",
            .shortTitle = "game_system_abbr_gba",
            .cores = {
                {
                    .coreId = "MGBA",
                    .controllers = {
                        {0, {GBA}},
                    },
                    .exposedSettings = {
                        {
                            .key = "mgba_skip_bios",
                            .title = "setting_mgba_skip_bios",
                            .values = {
                                {"OFF", "value_disabled"},
                                {"ON", "value_enabled"},
                            },
                        },
                        {
                            .key = "mgba_color_correction",
                            .title = "setting_mgba_color_correction",
                            .values = {
                                {"OFF", "value_mgba_color_correction_off"},
                                {"GBA", "value_mgba_color_correction_gba"},
                                {"GBC", "value_mgba_color_correction_gbc"},
                                {"Auto", "value_mgba_color_correction_auto"},
                            },
                            .section = 1,
                        },
                        {
                            .key = "mgba_interframe_blending",
                            .title = "setting_mgba_interframe_blending",
                            .values = {
                                {"OFF", "value_mgba_interframe_blending_off"},
                                {"mix", "value_mgba_interframe_blending_mix"},
                                {"mix_smart", "value_mgba_interframe_blending_mix_smart"},
                                {"lcd_ghosting", "value_mgba_interframe_blending_lcd_ghosting"},
                                {"lcd_ghosting_fast", "value_mgba_interframe_blending_lcd_ghosting_fast"},
                            },
                            .section = 1,
                        },
                        {
                            .key = "mgba_audio_low_pass_filter",
                            .title = "setting_mgba_audio_low_pass_filter",
                            .section = 2,
                        },
                        {
                            .key = "mgba_audio_low_pass_range",
                            .title = "setting_mgba_audio_low_pass_range",
                            .section = 2,
                            .offeredValues = std::vector<std::string>{"10", "20", "30", "40", "50", "60", "70", "80", "90"},
                        },
                        {
                            .key = "mgba_solar_sensor_level",
                            .title = "setting_mgba_solar_sensor_level",
                            .section = 3,
                            .offeredValues = std::vector<std::string>{"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10"},
                        },
                    },
                    .defaultSettings = {
                        {"mgba_frameskip", "disabled"},
                        {"mgba_skip_bios", "ON"},
                        {"mgba_audio_low_pass_filter", "enabled"},
                    },
                    .rumbleSupported = true,
                },
            },
            .uniqueExtensions = {"gba"},
        },
        {
            .id = "N64",
            .dbName = "n64",
            .folder = "n64",
            .romFolder = "N64",
            .libretroFullName = "Nintendo - Nintendo 64",
            .title = "game_system_title_n64",
            .shortTitle = "game_system_abbr_n64",
            .cores = {
                {
                    .coreId = "MUPEN64_PLUS_NEXT",
                    .controllers = {
                        {0, {N64}},
                    },
                    .exposedSettings = {
                        {
                            .key = "mupen64plus-aspect",
                            .title = "setting_mupen64plus_aspect",
                            .values = {
                                {"4:3", "value_mupen64plus_aspect_original"},
                                {"16:9 adjusted", "value_mupen64plus_aspect_wide"},
                            },
                            .needsRestart = true,
                        },
                        {
                            .key = "mupen64plus-BilinearMode",
                            .title = "setting_mupen64plus_BilinearMode",
                            .values = {
                                {"standard", "value_mupen64plus_bilinearmode_standard"},
                                {"3point", "value_mupen64plus_bilinearmode_3point"},
                            },
                            .needsRestart = true,
                        },
                        {
                            .key = "mupen64plus-43screensize",
                            .title = "setting_ppsspp_internal_resolution",
                            .values = {
                                {"general", "controller_default"},
                                {"320x240", "value_resolution_native_240p"},
                                {"640x480", "value_scale_2x_480p"},
                                {"960x720", "value_scale_3x_720p"},
                                {"1440x1080", "value_scale_4_5x_1080p"},
                            },
                            .description = "setting_description_internal_resolution",
                            .appValues = {"general"},
                            .resolutions = {"320x240", "640x480", "960x720", "1440x1080"},
                            .needsRestart = true,
                        },
                        {
                            .key = "mupen64plus-MultiSampling",
                            .title = "setting_mupen64plus_msaa",
                            .values = {
                                {"0", "value_disabled"},
                                {"2", "value_scale_2x"},
                                {"4", "value_scale_4x"},
                            },
                            .description = "setting_description_demanding",
                            .needsRestart = true,
                        },
                        {
                            .key = "mupen64plus-pak1",
                            .title = "setting_mupen64plus_pak1",
                            .values = {
                                {"memory", "value_mupen64plus_mupen64plus_pak1_memory"},
                                {"rumble", "value_mupen64plus_mupen64plus_pak1_rumble"},
                                {"none", "value_mupen64plus_mupen64plus_pak1_none"},
                            },
                            .section = 1,
                        },
                        {
                            .key = "mupen64plus-pak2",
                            .title = "setting_mupen64plus_pak2",
                            .values = {
                                {"none", "value_mupen64plus_mupen64plus_pak2_none"},
                                {"rumble", "value_mupen64plus_mupen64plus_pak2_rumble"},
                            },
                            .section = 1,
                        },
                    },
                    .defaultSettings = {
                        {"mupen64plus-43screensize", "general"},
                        // NeoBandit: always the fastest CPU emulation (no longer a setting).
                        {"mupen64plus-cpucore", "dynamic_recompiler"},
                        // Widescreen uses its own resolution: the lowest, like 4:3.
                        {"mupen64plus-169screensize", "640x360"},
                        {"mupen64plus-FrameDuping", "True"},
                    },
                    // NeoBandit: widescreen follows the resolution chosen (for 4:3).
                    .linkedSettings = {
                        {
                            .when = {"mupen64plus-43screensize", "640x480"},
                            .set = {
                                {"mupen64plus-169screensize", "960x540"},
                            },
                        },
                        {
                            .when = {"mupen64plus-43screensize", "960x720"},
                            .set = {
                                {"mupen64plus-169screensize", "1280x720"},
                            },
                        },
                        {
                            .when = {"mupen64plus-43screensize", "1440x1080"},
                            .set = {
                                {"mupen64plus-169screensize", "1920x1080"},
                            },
                        },
                    },
                    .rumbleSupported = true,
                    .skipDuplicateFrames = false,
                },
            },
            .uniqueExtensions = {"n64", "z64"},
        },
        {
            .id = "PSX",
            .dbName = "psx",
            .folder = "psx",
            .romFolder = "PSX",
            .libretroFullName = "Sony - PlayStation",
            .title = "game_system_title_psx",
            .shortTitle = "game_system_abbr_psx",
            .cores = {
                {
                    .coreId = "PCSX_REARMED",
                    .controllers = {
                        {0, {PSX_STANDARD, PSX_DUALSHOCK}},
                        {1, {PSX_STANDARD, PSX_DUALSHOCK}},
                        {2, {PSX_STANDARD, PSX_DUALSHOCK}},
                        {3, {PSX_STANDARD, PSX_DUALSHOCK}},
                    },
                    .exposedSettings = {
                        {
                            .key = "pcsx_rearmed_dithering",
                            .title = "setting_pcsx_rearmed_dithering",
                            .values = {
                                {"disabled", "value_disabled"},
                                {"enabled", "value_enabled"},
                            },
                        },
                        {
                            .key = "pcsx_rearmed_neon_enhancement_enable",
                            .title = "setting_ppsspp_internal_resolution",
                            .values = {
                                {"general", "controller_default"},
                                {"disabled", "value_resolution_native_240p"},
                                {"enabled", "value_scale_2x_480p"},
                            },
                            .description = "setting_description_internal_resolution",
                            .appValues = {"general"},
                            .resolutions = {"disabled", "enabled", "enabled", "enabled"},
                        },
                        {
                            .key = "pcsx_rearmed_show_bios_bootlogo",
                            .title = "setting_pcsx_rearmed_show_bios_bootlogo",
                            .values = {
                                {"disabled", "value_disabled"},
                                {"enabled", "value_enabled"},
                            },
                            .section = 1,
                        },
                    },
                    // NeoBandit: the fast CPU mode (dynamic recompiler) on, frame skipping off.
                    .defaultSettings = {
                        {"pcsx_rearmed_drc", "enabled"},
                        {"pcsx_rearmed_neon_enhancement_enable", "general"},
                        {"pcsx_rearmed_frameskip_type", "disabled"},
                        // The second memory card per game too, like the first.
                        {"pcsx_rearmed_memcard2", "serial"},
                    },
                    .rumbleSupported = true,
                    .supportsLibretroVFS = true,
                    .skipDuplicateFrames = false,
                },
            },
            .uniqueExtensions = {},
            .scanOptions = {
                .scanByFilename = false,
                .scanByUniqueExtension = false,
            },
            .supportedExtensions = {"iso", "pbp", "chd", "cue", "m3u"},
            .hasMultiDiskSupport = true,
        },
        {
            .id = "PSP",
            .dbName = "psp",
            .folder = "psp",
            .romFolder = "PSP",
            .libretroFullName = "Sony - PlayStation Portable",
            .title = "game_system_title_psp",
            .shortTitle = "game_system_abbr_psp",
            .cores = {
                {
                    .coreId = "PPSSPP",
                    .controllers = {
                        {0, {PSP}},
                    },
                    .exposedSettings = {
                        {
                            .key = "ppsspp_internal_resolution",
                            .title = "setting_ppsspp_internal_resolution",
                            .values = {
                                {"general", "controller_default"},
                                {"480x272", "value_resolution_native_272p"},
                                {"960x544", "value_scale_2x_544p"},
                                {"1440x816", "value_scale_3x_816p"},
                                {"1920x1088", "value_scale_4x_1088p"},
                            },
                            .description = "setting_description_internal_resolution",
                            .appValues = {"general"},
                            .resolutions = {"480x272", "960x544", "1440x816", "1920x1088"},
                            // With Vulkan. OpenGL changes it at once.
                            .needsRestart = true,
                        },
                        {
                            .key = "ppsspp_button_preference",
                            .title = "setting_ppsspp_button_preference",
                            .values = {
                                {"Cross", "value_psp_button_cross"},
                                {"Circle", "value_psp_button_circle"},
                            },
                            .section = 1,
                        },
                    },
                    .exposedAdvancedSettings = {
                        {
                            .key = "ppsspp_texture_scaling_level",
                            .title = "setting_ppsspp_texture_scaling_level",
                            .values = {
                                {"disabled", "value_disabled"},
                                {"2x", "value_scale_2x"},
                                {"3x", "value_scale_3x"},
                            },
                            .description = "setting_description_demanding",
                        },
                    },
                    .defaultSettings = {
                        {"ppsspp_auto_frameskip", "disabled"},
                        {"ppsspp_frameskip", "0"},
                        {"ppsspp_frame_duplication", "enabled"},
                        // NeoBandit: fastest CPU emulation.
                        {"ppsspp_cpu_core", "JIT"},
                        {"ppsspp_internal_resolution", "general"},
                    },
                    .heavyStates = true,
                    .supportsLibretroVFS = true,
                },
            },
            .uniqueExtensions = {},
            .scanOptions = {
                .scanByFilename = false,
                .scanByUniqueExtension = false,
            },
            .supportedExtensions = {"iso", "cso", "pbp"},
        },
        {
            .id = "FBNEO",
            .dbName = "fbneo",
            .folder = "fbneo",
            .romFolder = "FBNeo",
            .libretroFullName = "FBNeo - Arcade Games",
            .title = "game_system_title_arcade_fbneo",
            .shortTitle = "game_system_abbr_arcade_fbneo",
            .cores = {
                {
                    .coreId = "FBNEO",
                    .controllers = {
                        {0, {FB_NEO_4, FB_NEO_6}},
                    },
                    .exposedSettings = {
                        {
                            .key = "fbneo-cpu-speed-adjust",
                            .title = "setting_fbneo_cpu_speed_adjust",
                            .offeredValues = std::vector<std::string>{"50%", "60%", "70%", "80%", "90%", "100%", "110%", "120%", "130%", "140%", "150%", "160%", "170%", "180%", "190%", "200%"},
                        },
                        // Neo Geo games' DIP switches: FBNeo names them after the game.
                        {
                            .key = "fbneo-dipswitch-{game}-BIOS",
                            .title = "setting_fbneo_neogeo_bios",
                            .section = 1,
                            .needsRestart = true,
                        },
                        {
                            .key = "fbneo-dipswitch-{game}-Unibios_mode",
                            .title = "setting_fbneo_unibios_mode",
                            .section = 1,
                            .needsRestart = true,
                        },
                        {
                            .key = "fbneo-lowpass-filter",
                            .title = "setting_mgba_audio_low_pass_filter",
                            .section = 2,
                        },
                    },
                    .defaultSettings = {
                        {"fbneo-frameskip-type", "disabled"},
                        // NeoBandit: no service menu from holding Start; a memory card per game.
                        {"fbneo-diagnostic-input", "None"},
                        {"fbneo-memcard-mode", "per-game"},
                        {"fbneo-dipswitch-{game}-Unibios_mode", "MVS"},
                    },
                    // FBNeo reads romset zips through the libretro VFS: loaded in place.
                    .supportsLibretroVFS = true,
                },
            },
            .uniqueExtensions = {},
            .scanOptions = {
                .scanByFilename = false,
                .scanByUniqueExtension = false,
                .scanByPathAndFilename = true,
                .scanByPathAndSupportedExtensions = false,
            },
            .supportedExtensions = {"zip"},
        },
        {
            .id = "MAME2003PLUS",
            .dbName = "mame2003plus",
            .folder = "mame",
            .romFolder = "MAME",
            .libretroFullName = "MAME 2003-Plus",
            .title = "game_system_title_arcade_mame2003_plus",
            .shortTitle = "game_system_abbr_arcade_mame2003_plus",
            .cores = {
                {
                    .coreId = "MAME2003PLUS",
                    .controllers = {
                        {0, {MAME_2003_4, MAME_2003_6}},
                        {1, {MAME_2003_4, MAME_2003_6}},
                        {2, {MAME_2003_4, MAME_2003_6}},
                        {3, {MAME_2003_4, MAME_2003_6}},
                    },
                    .defaultSettings = {
                        // NeoBandit: its save files go straight in NeoBandit/saves/mame (see
                        // CoreSaveFolders): hi/, nvram/... there, not in another subfolder.
                        {"mame2003-plus_core_save_subfolder", "disabled"},
                    },
                    .statesSupported = false,
                },
            },
            .uniqueExtensions = {},
            .scanOptions = {
                .scanByFilename = false,
                .scanByUniqueExtension = false,
                .scanByPathAndFilename = true,
                .scanByPathAndSupportedExtensions = false,
            },
            .supportedExtensions = {"zip"},
        },
        {
            .id = "NDS",
            .dbName = "nds",
            .folder = "nds",
            .romFolder = "NDS",
            .libretroFullName = "Nintendo - Nintendo DS",
            .title = "game_system_title_nds",
            .shortTitle = "game_system_abbr_nds",
            .cores = {
                {
                    .coreId = "MELONDS",
                    .controllers = {
                        {0, {MELONDS}},
                    },
                    // NeoBandit: on "Automatic" the screens are top-bottom in portrait and
                    // left-right in landscape, switched by the app (see GameViewModelRetroGameView).
                    .exposedSettings = {
                        {
                            .key = "melonds_screen_layout1",
                            .title = "setting_citra_layout_option",
                            .values = {
                                {"auto", "value_citra_layout_option_auto"},
                                {"top-bottom", "value_citra_layout_option_topbottom"},
                                {"left-right", "value_citra_layout_option_sidebyside"},
                                {"largescreen-top", "value_screens_layout_large_top"},
                                {"top", "value_screens_layout_top_only"},
                            },
                            .appValues = {"auto"},
                        },
                        {
                            .key = "melonds_mic_input",
                            .title = "setting_melonds_mic_input",
                            .values = {
                                {"microphone", "value_melonds_mic_input_microphone"},
                                {"blow", "value_melonds_mic_input_blow"},
                                {"noise", "value_melonds_mic_input_noise"},
                                {"silence", "value_melonds_mic_input_silence"},
                            },
                        },
                        {
                            .key = "melonds_mic_input_active",
                            .title = "setting_melonds_mic_input_active",
                            .values = {
                                {"hold", "value_melonds_mic_button_hold"},
                                {"toggle", "value_melonds_mic_button_toggle"},
                                {"always", "value_melonds_mic_button_always"},
                            },
                        },
                        {
                            .key = "melonds_firmware_favorite_color",
                            .title = "setting_melonds_favorite_color",
                            .values = {
                                {"0", "value_ds_color_0"},
                                {"2", "value_ds_color_2"},
                                {"4", "value_ds_color_4"},
                                {"5", "value_ds_color_5"},
                                {"6", "value_ds_color_6"},
                                {"7", "value_ds_color_7"},
                                {"8", "value_ds_color_8"},
                                {"9", "value_ds_color_9"},
                                {"10", "value_ds_color_10"},
                                {"11", "value_ds_color_11"},
                                {"12", "value_ds_color_12"},
                                {"13", "value_ds_color_13"},
                                {"14", "value_ds_color_14"},
                                {"3", "value_ds_color_3"},
                                {"15", "value_ds_color_15"},
                                {"1", "value_ds_color_1"},
                            },
                            .section = 1,
                            .needsRestart = true,
                        },
                    },
                    .exposedAdvancedSettings = {
                        {
                            .key = "melonds_threaded_renderer",
                            .title = "setting_melonds_threaded_renderer",
                            .section = 2,
                        },
                    },
                    .defaultSettings = {
                        {"melonds_number_of_screen_layouts", "2"},
                        {"melonds_screen_layout1", "auto"},
                        {"melonds_screen_layout2", "left-right"},
                        {"melonds_battery_update_interval", "60"},
                        // The DS username set in NeoBandit (Core settings), else "melonDS DS".
                        {"melonds_firmware_username", "guess_username"},
                        {"melonds_touch_mode", "touch"},
                        {"melonds_threaded_renderer", "enabled"},
                        // NeoBandit: always the fastest CPU emulation (no longer a setting).
                        {"melonds_jit_enable", "enabled"},
                        // melonDS DS: software rendering (its OpenGL renderer needs desktop
                        // OpenGL); real BIOS/firmware from the bios folder when present,
                        // otherwise its built-in replacements.
                        {"melonds_render_mode", "software"},
                        {"melonds_sysfile_mode", "native"},
                    },
                    .statesVersion = 3,
                    // melonDS DS has no 32-bit x86 build.
                    .supportedOnlyArchitectures = std::vector<std::string>{"arm64-v8a", "armeabi-v7a", "x86_64"},
                    .supportsMicrophone = true,
                },
            },
            .uniqueExtensions = {"nds"},
            .hasTouchScreen = true,
        },
        {
            .id = "ATARI7800",
            .dbName = "atari7800",
            .folder = "atari7800",
            .romFolder = "Atari7800",
            .libretroFullName = "Atari - 7800",
            .title = "game_system_title_atari7800",
            .shortTitle = "game_system_abbr_atari7800",
            .cores = {
                {
                    .coreId = "PROSYSTEM",
                    .controllers = {
                        {0, {ATARI7800}},
                    },
                },
            },
            .uniqueExtensions = {"a78"},
            .supportedExtensions = {"bin"},
        },
        {
            .id = "LYNX",
            .dbName = "lynx",
            .folder = "atarilynx",
            .romFolder = "AtariLynx",
            .libretroFullName = "Atari - Lynx",
            .title = "game_system_title_lynx",
            .shortTitle = "game_system_abbr_lynx",
            .cores = {
                {
                    .coreId = "HANDY",
                    .controllers = {
                        {0, {LYNX}},
                    },
                    .defaultSettings = {
                        {"handy_rot", "Auto"},
                        {"handy_refresh_rate", "60"},
                    },
                    .requiredBIOSFiles = {"lynxboot.img"},
                },
            },
            .uniqueExtensions = {"lnx"},
        },
        {
            .id = "PC_ENGINE",
            .dbName = "pce",
            .folder = "pcengine",
            .romFolder = "PCEngine",
            .libretroFullName = "NEC - PC Engine - TurboGrafx 16",
            .title = "game_system_title_pce",
            .shortTitle = "game_system_abbr_pce",
            .cores = {
                {
                    .coreId = "MEDNAFEN_PCE_FAST",
                    .controllers = {
                        {0, {PCE}},
                    },
                    .exposedAdvancedSettings = {
                        {
                            .key = "pce_fast_nospritelimit",
                            .title = "setting_fceumm_nospritelimit",
                        },
                    },
                },
            },
            .uniqueExtensions = {"pce"},
            .supportedExtensions = {"bin"},
        },
        {
            .id = "NGP",
            .dbName = "ngp",
            .folder = "ngp",
            .romFolder = "NGP",
            .libretroFullName = "SNK - Neo Geo Pocket",
            .title = "game_system_title_ngp",
            .shortTitle = "game_system_abbr_ngp",
            .cores = {
                {
                    .coreId = "MEDNAFEN_NGP",
                    .controllers = {
                        {0, {NGP}},
                    },
                    .exposedSettings = {
                        {
                            .key = "ngp_language",
                            .title = "setting_ngp_language",
                            .values = {
                                {"english", "value_language_english"},
                                {"japanese", "value_language_japanese"},
                            },
                            .needsRestart = true,
                        },
                    },
                },
            },
            .uniqueExtensions = {"ngp"},
        },
        {
            .id = "NGC",
            .dbName = "ngc",
            .folder = "ngpc",
            .romFolder = "NGPC",
            .libretroFullName = "SNK - Neo Geo Pocket Color",
            .title = "game_system_title_ngc",
            .shortTitle = "game_system_abbr_ngc",
            .cores = {
                {
                    .coreId = "MEDNAFEN_NGP",
                    .controllers = {
                        {0, {NGP}},
                    },
                    .exposedSettings = {
                        {
                            .key = "ngp_language",
                            .title = "setting_ngp_language",
                            .values = {
                                {"english", "value_language_english"},
                                {"japanese", "value_language_japanese"},
                            },
                            .needsRestart = true,
                        },
                    },
                },
            },
            .uniqueExtensions = {"ngc"},
        },
        {
            .id = "WS",
            .dbName = "ws",
            .folder = "wonderswan",
            .romFolder = "WonderSwan",
            .libretroFullName = "Bandai - WonderSwan",
            .title = "game_system_title_ws",
            .shortTitle = "game_system_abbr_ws",
            .cores = {
                {
                    .coreId = "MEDNAFEN_WSWAN",
                    .controllers = {
                        {0, {WS_LANDSCAPE, WS_PORTRAIT}},
                    },
                    .exposedSettings = {
                        {
                            .key = "wswan_rotate_display",
                            .title = "setting_wswan_rotate_display",
                            .values = {
                                {"landscape", "value_wswan_rotate_display_landscape"},
                                {"portrait", "value_wswan_rotate_display_portrait"},
                            },
                        },
                        {
                            .key = "wswan_mono_palette",
                            .title = "setting_wswan_mono_palette",
                        },
                    },
                    .defaultSettings = {
                        {"wswan_rotate_display", "landscape"},
                        {"wswan_mono_palette", "wonderswan"},
                    },
                },
            },
            .uniqueExtensions = {"ws"},
        },
        {
            .id = "WSC",
            .dbName = "wsc",
            .folder = "wonderswancolor",
            .romFolder = "WonderSwanColor",
            .libretroFullName = "Bandai - WonderSwan Color",
            .title = "game_system_title_wsc",
            .shortTitle = "game_system_abbr_wsc",
            .cores = {
                {
                    .coreId = "MEDNAFEN_WSWAN",
                    .controllers = {
                        {0, {WS_LANDSCAPE, WS_PORTRAIT}},
                    },
                    .exposedSettings = {
                        {
                            .key = "wswan_rotate_display",
                            .title = "setting_wswan_rotate_display",
                            .values = {
                                {"landscape", "value_wswan_rotate_display_landscape"},
                                {"portrait", "value_wswan_rotate_display_portrait"},
                            },
                        },
                    },
                    .defaultSettings = {
                        {"wswan_rotate_display", "landscape"},
                    },
                },
            },
            .uniqueExtensions = {"wsc"},
        },
        {
            .id = "DOS",
            .dbName = "dos",
            .folder = "dos",
            .romFolder = "DOS",
            .libretroFullName = "DOS",
            .title = "game_system_title_dos",
            .shortTitle = "game_system_abbr_dos",
            .cores = {
                {
                    .coreId = "DOSBOX_PURE",
                    .controllers = {
                        {0, {DOS_AUTO}},
                    },
                    .exposedSettings = {
                        {
                            .key = "dosbox_pure_cycles",
                            .title = "setting_dosbox_pure_cycles",
                            .values = {
                                {"auto", "value_dosbox_cycles_auto"},
                                {"max", "value_dosbox_cycles_max"},
                                {"315", "value_dosbox_cycles_315"},
                                {"1320", "value_dosbox_cycles_1320"},
                                {"2750", "value_dosbox_cycles_2750"},
                                {"4720", "value_dosbox_cycles_4720"},
                                {"7800", "value_dosbox_cycles_7800"},
                                {"13400", "value_dosbox_cycles_13400"},
                                {"26800", "value_dosbox_cycles_26800"},
                                {"77000", "value_dosbox_cycles_77000"},
                                {"200000", "value_dosbox_cycles_200000"},
                                {"500000", "value_dosbox_cycles_500000"},
                                {"1000000", "value_dosbox_cycles_1000000"},
                            },
                        },
                    },
                    .statesSupported = false,
                },
            },
            .uniqueExtensions = {"dosz"},
            .scanOptions = {
                .scanByFilename = false,
            },
            .fastForwardSupport = false,
        },
        {
            .id = "SG1000",
            .dbName = "sg1000",
            .folder = "sg-1000",
            .romFolder = "SG-1000",
            .libretroFullName = "Sega - SG-1000",
            .title = "game_system_title_sg1000",
            .shortTitle = "game_system_abbr_sg1000",
            .cores = {
                {
                    .coreId = "GENESIS_PLUS_GX",
                    .controllers = {
                        {0, {SMS}},
                        {1, {SMS}},
                    },
                    .defaultSettings = {
                        // NeoBandit: the low-pass filter of the original consoles, on by default.
                        {"genesis_plus_gx_audio_filter", "low-pass"},
                    },
                },
            },
            .uniqueExtensions = {"sg"},
        },
        {
            .id = "SEGA32X",
            .dbName = "sega32x",
            .folder = "sega32x",
            .romFolder = "Sega32X",
            .libretroFullName = "Sega - 32X",
            .title = "game_system_title_sega32x",
            .shortTitle = "game_system_abbr_sega32x",
            .cores = {
                {
                    .coreId = "PICODRIVE",
                    .controllers = {
                        {0, {GENESIS_6, GENESIS_3}},
                        {1, {GENESIS_6, GENESIS_3}},
                    },
                },
            },
            .uniqueExtensions = {"32x"},
        },
        {
            .id = "ATARI5200",
            .dbName = "atari5200",
            .folder = "atari5200",
            .romFolder = "Atari5200",
            .libretroFullName = "Atari - 5200",
            .title = "game_system_title_atari5200",
            .shortTitle = "game_system_abbr_atari5200",
            .cores = {
                {
                    .coreId = "A5200",
                    .controllers = {
                        {0, {ATARI_5200}},
                        {1, {ATARI_5200}},
                    },
                },
            },
            .uniqueExtensions = {"a52"},
            .supportedExtensions = {"a52", "bin"},
        },
        {
            .id = "DREAMCAST",
            .dbName = "dreamcast",
            .folder = "dreamcast",
            .romFolder = "Dreamcast",
            .libretroFullName = "Sega - Dreamcast",
            .title = "game_system_title_dreamcast",
            .shortTitle = "game_system_abbr_dreamcast",
            .cores = {
                {
                    .coreId = "FLYCAST",
                    .controllers = {
                        {0, {DREAMCAST}},
                        {1, {DREAMCAST}},
                        {2, {DREAMCAST}},
                        {3, {DREAMCAST}},
                    },
                    .exposedSettings = {
                        {
                            .key = "reicast_widescreen_cheats",
                            .title = "setting_reicast_widescreen_cheats",
                            .needsRestart = true,
                        },
                        {
                            .key = "reicast_internal_resolution",
                            .title = "setting_ppsspp_internal_resolution",
                            .values = {
                                {"general", "controller_default"},
                                {"640x480", "value_resolution_native_480p"},
                                {"960x720", "value_scale_1_5x_720p"},
                                {"1280x960", "value_scale_2x_960p"},
                                {"1440x1080", "value_scale_2_25x_1080p"},
                            },
                            .description = "setting_description_internal_resolution",
                            .appValues = {"general"},
                            .resolutions = {"640x480", "640x480", "960x720", "1440x1080"},
                        },
                    },
                    .defaultSettings = {
                        {"reicast_internal_resolution", "general"},
                        {"reicast_frame_skipping", "disabled"},
                        // NeoBandit: memory cards per game, for players 1 and 2.
                        {"reicast_per_content_vmus", "All VMUs"},
                        {"reicast_device_port3_slot1", "None"},
                        {"reicast_device_port4_slot1", "None"},
                    },
                    .heavyStates = true,
                    .rumbleSupported = true,
                    .supportsLibretroVFS = true,
                },
            },
            .uniqueExtensions = {"gdi", "cdi"},
            .supportedExtensions = {"gdi", "cdi", "cue", "chd", "m3u"},
        },
        {
            .id = "NEOGEOCD",
            .dbName = "neogeocd",
            .folder = "neogeocd",
            .romFolder = "NeoGeoCD",
            .libretroFullName = "SNK - Neo Geo CD",
            .title = "game_system_title_neogeocd",
            .shortTitle = "game_system_abbr_neogeocd",
            .cores = {
                {
                    .coreId = "NEOCD",
                    .controllers = {
                        {0, {FB_NEO_4}},
                        {1, {FB_NEO_4}},
                    },
                    .exposedSettings = {
                        {
                            .key = "neocd_loadskip",
                            .title = "setting_neocd_loadskip",
                            .values = {
                                {"Off", "value_disabled"},
                                {"On", "value_enabled"},
                            },
                        },
                    },
                    .defaultSettings = {
                        // NeoBandit: the CD loading screens are skipped (the core's default).
                        {"neocd_loadskip", "On"},
                        // Saves per game.
                        {"neocd_per_content_saves", "On"},
                    },
                    .supportsLibretroVFS = true,
                },
            },
            .uniqueExtensions = {},
            .scanOptions = {
                .scanByFilename = false,
                .scanByUniqueExtension = false,
            },
            .supportedExtensions = {"cue", "chd"},
        },
        {
            .id = "VIRTUALBOY",
            .dbName = "virtualboy",
            .folder = "virtualboy",
            .romFolder = "VirtualBoy",
            .libretroFullName = "Nintendo - Virtual Boy",
            .title = "game_system_title_virtualboy",
            .shortTitle = "game_system_abbr_virtualboy",
            .cores = {
                {
                    .coreId = "MEDNAFEN_VB",
                    .controllers = {
                        {0, {VIRTUALBOY}},
                        {1, {VIRTUALBOY}},
                    },
                    .defaultSettings = {
                        // NeoBandit: the right stick is its second d-pad.
                        {"vb_right_analog_to_digital", "enabled"},
                    },
                },
            },
            .uniqueExtensions = {"vb", "vboy"},
        },
        {
            .id = "POKEMINI",
            .dbName = "pokemini",
            .folder = "pokemini",
            .romFolder = "PokeMini",
            .libretroFullName = "Nintendo - Pokemon Mini",
            .title = "game_system_title_pokemini",
            .shortTitle = "game_system_abbr_pokemini",
            .cores = {
                {
                    .coreId = "POKEMINI",
                    .controllers = {
                        {0, {POKEMINI}},
                        {1, {POKEMINI}},
                    },
                    .exposedSettings = {
                        {
                            .key = "pokemini_palette",
                            .title = "setting_pokemini_palette",
                            .values = {
                                {"Default", "value_pokemini_palette_default"},
                                {"Old", "value_pokemini_palette_old"},
                                {"Monochrome", "value_pokemini_palette_monochrome"},
                                {"Monochrome Vector", "value_pokemini_palette_monochrome_inverted"},
                                {"Green", "value_pokemini_palette_green"},
                                {"Green Vector", "value_pokemini_palette_green_inverted"},
                                {"Red", "value_pokemini_palette_red"},
                                {"Red Vector", "value_pokemini_palette_red_inverted"},
                                {"Blue", "value_pokemini_palette_blue"},
                                {"Blue Vector", "value_pokemini_palette_blue_inverted"},
                                {"Blue LCD", "value_pokemini_palette_blue_lcd"},
                                {"LEDBacklight", "value_pokemini_palette_led"},
                                {"Sepia", "value_pokemini_palette_sepia"},
                                {"Girl Power", "value_pokemini_palette_girl_power"},
                            },
                        },
                    },
                    .defaultSettings = {
                        // NeoBandit: the console's own pixels, for the app's video filters. The core would
                        // enlarge them and draw its own dots (only from 2x).
                        {"pokemini_video_scale", "1x"},
                    },
                    .rumbleSupported = true,
                },
            },
            .uniqueExtensions = {"min"},
        },
        {
            .id = "VECTREX",
            .dbName = "vectrex",
            .folder = "vectrex",
            .romFolder = "Vectrex",
            .libretroFullName = "GCE - Vectrex",
            .title = "game_system_title_vectrex",
            .shortTitle = "game_system_abbr_vectrex",
            .cores = {
                {
                    .coreId = "VECX",
                    .controllers = {
                        {0, {VECTREX}},
                        {1, {VECTREX}},
                    },
                },
            },
            .uniqueExtensions = {"vec"},
            .supportedExtensions = {"vec", "gam", "bin"},
        },
        {
            .id = "COLECOVISION",
            .dbName = "colecovision",
            .folder = "colecovision",
            .romFolder = "ColecoVision",
            .libretroFullName = "Coleco - ColecoVision",
            .title = "game_system_title_colecovision",
            .shortTitle = "game_system_abbr_colecovision",
            .cores = {
                {
                    .coreId = "GEARCOLECO",
                    .controllers = {
                        {0, {COLECOVISION}},
                        {1, {COLECOVISION}},
                    },
                    .requiredBIOSFiles = {"colecovision.rom"},
                },
            },
            .uniqueExtensions = {"col", "cv"},
            .supportedExtensions = {"col", "cv", "rom", "bin"},
        },
        {
            .id = "INTELLIVISION",
            .dbName = "intellivision",
            .folder = "intellivision",
            .romFolder = "Intellivision",
            .libretroFullName = "Mattel - Intellivision",
            .title = "game_system_title_intellivision",
            .shortTitle = "game_system_abbr_intellivision",
            .cores = {
                {
                    .coreId = "FREEINTV",
                    .controllers = {
                        {0, {INTELLIVISION}},
                        {1, {INTELLIVISION}},
                    },
                    .requiredBIOSFiles = {"exec.bin", "grom.bin"},
                },
            },
            .uniqueExtensions = {"int"},
            .supportedExtensions = {"int", "rom", "bin"},
        },
        {
            .id = "NINTENDO_3DS",
            .dbName = "3ds",
            .folder = "n3ds",
            .romFolder = "N3DS",
            .libretroFullName = "Nintendo - Nintendo 3DS",
            .title = "game_system_title_3ds",
            .shortTitle = "game_system_abbr_3ds",
            .cores = {
                {
                    .coreId = "CITRA",
                    .controllers = {
                        {0, {NINTENDO_3DS}},
                    },
                    .exposedSettings = {
                        {
                            .key = "citra_layout_option",
                            .title = "setting_citra_layout_option",
                            .values = {
                                {"auto", "value_citra_layout_option_auto"},
                                {"default", "value_citra_layout_option_topbottom"},
                                {"side_by_side", "value_citra_layout_option_sidebyside"},
                                {"large_screen", "value_screens_layout_large_top"},
                                {"single_screen", "value_screens_layout_top_only"},
                            },
                            .appValues = {"auto"},
                        },
                        {
                            .key = "citra_shaders_accurate_mul",
                            .title = "setting_citra_use_acc_mul",
                        },
                        {
                            .key = "citra_use_disk_shader_cache",
                            .title = "setting_citra_shader_cache",
                        },
                        {
                            .key = "citra_resolution_factor",
                            .title = "setting_ppsspp_internal_resolution",
                            .values = {
                                {"general", "controller_default"},
                                {"1", "value_resolution_native_240p"},
                                {"2", "value_scale_2x_480p"},
                                {"3", "value_scale_3x_720p"},
                                {"4", "value_scale_4x_960p"},
                            },
                            .description = "setting_description_internal_resolution",
                            .appValues = {"general"},
                            .resolutions = {"1", "2", "3", "4"},
                        },
                    },
                    // Azahar (Citra's successor). It picks Vulkan on Android by default;
                    // LibretroDroid renders with OpenGL ES, so ask for OpenGL.
                    .defaultSettings = {
                        {"citra_graphics_api", "OpenGL"},
                        // NeoBandit: screens top-bottom in portrait, left-right in landscape
                        // (the app swaps in the core's value, like the DS).
                        {"citra_layout_option", "auto"},
                        // NeoBandit: the fastest CPU emulation.
                        {"citra_resolution_factor", "general"},
                        {"citra_use_cpu_jit", "enabled"},
                        {"citra_shaders_accurate_mul", "disabled"},
                        {"citra_enable_touch_touchscreen", "enabled"},
                        {"citra_enable_mouse_touchscreen", "disabled"},
                        // NeoBandit: compiled shaders are kept, so games stutter less next time.
                        {"citra_use_disk_shader_cache", "enabled"},
                    },
                    .heavyStates = true,
                    .supportsLibretroVFS = true,
                    .supportedOnlyArchitectures = std::vector<std::string>{"arm64-v8a"},
                },
            },
            .uniqueExtensions = {"3ds", "cci"},
            .hasTouchScreen = true,
        },
    };
    return SYSTEMS;
}

} // namespace lemuroid::catalog
