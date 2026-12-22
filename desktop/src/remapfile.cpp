// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "remapfile.h"

#include <QFile>

#include "platform_sdl.h"
#include "util/files.h"

namespace app {

lemuroid::input::Remaps readRemaps(const GameFile& game, const DataFolder& data) {
    const auto name = game.title() + ".rmp";
    for (const auto& core : lemuroid::input::remapFolders(game.core->id)) {
        const auto own = readFile(lemuroid::files::join(lemuroid::files::join(lemuroid::files::join(data.root(), "remaps"), core), name));
        QFile inside(QString::fromStdString(":/remaps/" + core + "/" + name));
        std::string text;
        if (own) text.assign(own->begin(), own->end());
        else if (inside.open(QIODevice::ReadOnly)) text = inside.readAll().toStdString();
        else continue;
        logLine("Buttons changed by " + core + "/" + name);
        return lemuroid::input::parseRemaps(text);
    }
    return {};
}

} // namespace app
