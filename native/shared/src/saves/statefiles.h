// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: RetroArchStates.kt.

#ifndef LEMUROID_SHARED_STATEFILES_H
#define LEMUROID_SHARED_STATEFILES_H

#include <cstdint>
#include <optional>
#include <vector>

/**
 * Save state files: RetroArch's compressed "rzip" format and "RASTATE" container, and gzip (older
 * Lemuroid states).
 */
namespace lemuroid::statefiles {

/**
 * Compresses a core's state in RetroArch's rzip format, so the file stays small and RetroArch can
 * load it too.
 */
std::vector<uint8_t> encodeRzip(const uint8_t* state, size_t size);

/**
 * The core's state data in a state file of any of these formats (raw data is returned as it is);
 * nothing if the file is damaged.
 */
std::optional<std::vector<uint8_t>> decode(const uint8_t* data, size_t size);

/** True if [data] is a state that can be loaded: it decodes to something. */
bool isSoundState(const uint8_t* data, size_t size);

} // namespace lemuroid::statefiles

#endif //LEMUROID_SHARED_STATEFILES_H
