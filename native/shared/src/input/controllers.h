// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: ControllerConfigsManager.kt, AutomaticControllerDetector.kt.

#ifndef LEMUROID_SHARED_CONTROLLERS_H
#define LEMUROID_SHARED_CONTROLLERS_H

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "catalog/catalog.h"

/**
 * The controller type of each port (the user's choice, or "Automatic"), and what "Automatic" picks
 * for a game. Reading the game's files is up to each platform; the rules for their bytes are here.
 */
namespace lemuroid::input {

/** The controller type picking 4/3 or 6 buttons (or landscape/portrait) per game. */
inline constexpr const char* AUTOMATIC = "automatic";

/** Where a port's controller type is stored. */
std::string controllerPreferenceKey(const std::string& systemDbName, const std::string& coreName, int port);

/** Genesis, Mega-CD, 32X and arcade (a 6-button choice) and WonderSwan (a portrait choice): port 0. */
bool supportsAutomatic(int port, const std::vector<catalog::ControllerConfig>& controllers);

/**
 * The position in [controllers] of the port's controller: [chosen] (the stored type, if any), or for
 * "Automatic" the one the game wants ([sixButtons], [vertical]: unknown when absent).
 */
int chooseController(
        int port,
        const std::vector<catalog::ControllerConfig>& controllers,
        const std::optional<std::string>& chosen,
        std::optional<bool> sixButtons,
        std::optional<bool> vertical);

/** Whether port 0 uses "Automatic" ([chosen]: the stored type, if any). */
bool usesAutomatic(const std::vector<catalog::ControllerConfig>& port0Controllers, const std::optional<std::string>& chosen);

/** Bytes read from the start of a Mega Drive / Mega-CD game: enough for a .smd's header and first block. */
inline constexpr int SEGA_HEAD_BYTES = 512 + 16384;

/**
 * The controllers a Sega game's header lists (16 characters: '6' 6-button pad, 'J' 3-button pad),
 * from the first SEGA_HEAD_BYTES of [fileName]; nothing if it has no header.
 */
std::optional<std::string> segaIoSupport(const std::vector<uint8_t>& head, const std::string& fileName);

/**
 * Whether a Mega Drive / Mega-CD game gets 6 buttons: its title is a known 6-button game, or its
 * header ([ioSupport]) lists the 6-button pad, or lists no 3-button pad, or can't be read.
 */
bool segaSixButtons(const std::string& title, const std::optional<std::string>& ioSupport);

/** Whether an arcade game uses 6 buttons, from the joypad buttons the core says it uses; unknown if none. */
std::optional<bool> arcadeSixButtons(const std::vector<int>& joypadButtons);

/** WonderSwan footer: the last 10 bytes of the ROM. */
inline constexpr int WONDERSWAN_FOOTER_BYTES = 10;
/** Whether a WonderSwan game is played vertically, from its footer; unknown if it's too short. */
std::optional<bool> wonderSwanVertical(const std::vector<uint8_t>& footer);

} // namespace lemuroid::input

#endif //LEMUROID_SHARED_CONTROLLERS_H
