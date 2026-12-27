// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "catalog/catalog.h"
#include "coreoptions/coreoptions.h"

namespace app {

/**
 * Which controller each port of a game's console has (a DualShock, one with six buttons...): the user's
 * choice, else what the game wants where that can be known ("Automatic"), as on Android.
 */
class ControllerTypes {
public:
    using Types = std::map<int, const lemuroid::catalog::ControllerConfig*>;

    ControllerTypes() = default;
    /** Looks into the game's file [path], if needed. [choices]: the settings', every core's. */
    ControllerTypes(const lemuroid::catalog::GameSystem& system, const std::string& title, const std::string& path,
                    const std::vector<lemuroid::coreoptions::StoredValue>& choices);

    /** By port, from 0. */
    const Types& types() const { return now; }
    /** [key]: see keyOf(). False: it isn't one of this game's. */
    bool choose(const std::string& key, const std::string& name);
    /** What an arcade core says about the game, once it runs. */
    void setSixButtons(std::optional<bool> six);

    /** Where a port's is kept, the same as on Android. */
    static std::string keyOf(const lemuroid::catalog::GameSystem& system, int port);

private:
    void update();

    const lemuroid::catalog::GameSystem* system = nullptr;
    std::map<int, std::string> chosen;
    std::optional<bool> sixButtons, vertical;
    Types now;
};

} // namespace app
