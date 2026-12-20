/*
 *     Copyright (C) 2019  Filippo Scognamiglio
 *
 *     This program is free software: you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation, either version 3 of the License, or
 *     (at your option) any later version.
 *
 *     This program is distributed in the hope that it will be useful,
 *     but WITHOUT ANY WARRANTY; without even the implied warranty of
 *     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *     GNU General Public License for more details.
 *
 *     You should have received a copy of the GNU General Public License
 *     along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef LIBRETRODROID_GAMEFILES_H
#define LIBRETRODROID_GAMEFILES_H

#include <string>
#include <vector>

#include "vfs/vfsfile.h"

namespace libretrodroid {

/** Lemuroid-S: Android's way of giving games to cores, from file descriptors (see load()). */
namespace GameFiles {

void load(
    std::vector<VFSFile> virtualFiles,
    const std::string& linkDirectory,
    const std::string& archiveEntry,
    const std::string& contentUri,
    bool useVirtualFileSystem
);

/** After LibretroDroid::destroy(): closes the game's files and the virtual file system. */
void release();

}

} // namespace libretrodroid

#endif //LIBRETRODROID_GAMEFILES_H
