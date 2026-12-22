Lemuroid-S for Windows - test version
=====================================

Needs 64-bit Windows 10 or 11 and a graphics driver with OpenGL 3 or newer.

1. Unzip this folder somewhere you can write to (not Program Files).
2. Start lemuroid.exe. Windows may warn that the app isn't known: More info > Run anyway.
3. Press Ctrl+O to open a game, or drop one on the window. F1 shows the keys.

Gamepads work when plugged in, before or during a game.

A folder named after its system ("PSX", "Dreamcast", "FBNeo"...) tells which system its games are for.
Without one, files such as .bin, .chd or arcade .zip may make the app ask.

Folders, next to lemuroid.exe:
  bios      BIOS files, for the systems that need them
  saves     the games' own saves
  states    save states and autosaves
They're laid out as in Lemuroid-S's folder on Android. Saves can be copied from there and back. States only
load when both devices have the same version of the core.

If something goes wrong, send log.txt.

Lemuroid-S is free software (GNU GPL version 3, see COPYING): https://github.com/DCaedus/Lemuroid-S
Based on Lemuroid by Filippo Scognamiglio. The cores are libretro's, each with its own licence and source:
https://docs.libretro.com/development/licenses/
