/*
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

#ifndef LIBRETRODROID_DIRECT3DWINDOW_H
#define LIBRETRODROID_DIRECT3DWINDOW_H

#include <memory>
#include <string>
#include <vector>

namespace libretrodroid {

/** What Direct3D needs from the app. */
struct Direct3DWindow {
    /** Its HWND; null: nothing is shown. */
    void* window = nullptr;
    /** 11 or 12. */
    int version = 11;
    /** Whether pictures wait for the screen; without it, some may be shown in parts. */
    bool vsync = true;
    /** The graphics card to use, by its name; empty: the fastest one, or the one that saves power. */
    std::string card;
    bool savesPower = false;
    /** For tests: Windows checks how it's used, and the log tells (it needs Windows' "Graphics Tools"). */
    bool checked = false;
};

class Graphics;

/**
 * Throws when there is none to draw with. [forCore]: it draws with it too, which is always with 11. It keeps the window.
 */
std::unique_ptr<Graphics> createDirect3D(std::shared_ptr<const Direct3DWindow> window, bool forCore);
/** The name of the graphics card that this window would be drawn with; empty: Direct3D doesn't work. */
std::string direct3DCard(const Direct3DWindow& window);

/** The graphics cards here, by name; the one that is really the processor is left out. */
std::vector<std::string> direct3DCards();

} // namespace libretrodroid

#endif // LIBRETRODROID_DIRECT3DWINDOW_H
