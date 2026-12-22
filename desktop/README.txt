Lemuroid-S for Windows - test version
=====================================

Needs 64-bit Windows 10 or 11 and a graphics driver with OpenGL 3 or newer.

1. Unzip this folder somewhere you can write to (not Program Files).
2. Start lemuroid.exe. Windows may warn that the app isn't known: More info > Run anyway.
3. Choose your games folder. The library finds the games in it, and in the folders inside.

Double-click a game to play it. Ctrl+O, or dropping a file on the window, opens a game that isn't in the library.
Right-click a game to add it to your favorites. F1 shows the keys during a game. The settings are in File > Settings.
Gamepads work when plugged in, before or during a game.

A folder named after its system ("PSX", "Dreamcast", "FBNeo"...) tells which system its games are for.
Games that aren't recognized, and aren't in such a folder, don't show up in the library.

Coming from the first test version? Unzip this one over it: your saves and states stay.

Folders, next to lemuroid.exe:
  bios      BIOS files, for the systems that need them
  saves     the games' own saves
  states    save states and autosaves
  covers    the covers that were downloaded
  data      the game database, part of the app
They're laid out as in Lemuroid-S's folder on Android. Saves can be copied from there and back. States only
load when both devices have the same version of the core.

If something goes wrong, send log.txt.

Lemuroid-S is free software (GNU GPL version 3, see COPYING): https://github.com/DCaedus/Lemuroid-S
Based on Lemuroid by Filippo Scognamiglio. The cores are libretro's, each with its own licence and source:
https://docs.libretro.com/development/licenses/
Built with Qt (LGPL 3, https://www.qt.io), SDL and SQLite.
