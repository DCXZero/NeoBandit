Lemuroid-S for Windows - test version
=====================================

Needs 64-bit Windows 10 or 11 and a graphics driver with OpenGL 3 or newer.

1. Unzip this folder somewhere you can write to (not Program Files).
2. Start lemuroid.exe. Windows may warn that the app isn't known: More info > Run anyway.
3. Choose your games folder. The library finds the games in it, and in the folders inside.

Double-click a game to play it. Ctrl+O, or dropping a file on the window, opens a game that isn't in the library.
Right-click a game to add it to your favorites. F1 shows the keys; during a game, F1 or Escape opens the menu. The settings are in File > Settings.
Keys and gamepad buttons can be changed in the settings, under Controls.
Games start in full screen: F11 leaves it, and shows the menus. File > Settings > Video and sound turns it off.
Keyboard: WASD or the arrows to move, Z X C V for A B Y X (on PlayStation: Cross,
Square, Circle, Triangle), or J K L I in their places on the controller, Enter is Start and Backspace is Select.
Space held is fast-forward, and Tab turns it on and off. T held is turbo.
F2 next video filter, F3 FPS, F4 cheats, F5 save state, F6 load state, F7 next state slot, F8 screenshot, F10 mute.
Screenshots go to Pictures\Screenshots\Lemuroid-S; File > Settings > General changes it.
Gamepads work when plugged in, before or during a game: Xbox and others with XInput, PlayStation and
Switch (not Switch 2). Their Guide, PS or Home button opens the game's menu.

Cheats: F4 during a game, or Game > Cheats. RetroArch's are downloaded, and you can add or import your own.

A folder named after its system ("PSX", "Dreamcast", "FBNeo"...) tells which system its games are for.
Games that aren't recognized, and aren't in such a folder, don't show up in the library.

Coming from the first test version? Unzip this one over it: your saves and states stay.

Folders, next to lemuroid.exe:
  bios      BIOS files, for the systems that need them
  saves     the games' own saves
  states    save states and autosaves
  state-previews  their pictures
  covers    the covers that were downloaded
  cheats    each game's cheats, as RetroArch's .cht files
  remaps    optional: RetroArch's .rmp files, to change one game's buttons (remaps/FinalBurn Neo/mslug3.rmp)
  data      the game database, part of the app
They're laid out as in Lemuroid-S's folder on Android. Saves can be copied from there and back. States only
load when both devices have the same version of the core.

If something goes wrong, send log.txt.

Lemuroid-S is free software (GNU GPL version 3, see COPYING): https://github.com/DCaedus/Lemuroid-S
Based on Lemuroid by Filippo Scognamiglio. The cores are libretro's, each with its own licence and source:
https://docs.libretro.com/development/licenses/
Built with Qt (LGPL 3, https://www.qt.io), SDL and SQLite.
