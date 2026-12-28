NeoBandit for Windows and Linux - test version
==============================================

Needs a graphics driver with OpenGL 3 or newer, and 64-bit Windows 10 or 11, or a 64-bit Linux from 2024 on, such as
Linux Mint 22 or Ubuntu 24.04.

1. Windows: open NeoBandit-windows-setup.exe, which installs it for you alone or for everyone, or extract
   neobandit-windows.zip anywhere and start NeoBandit.exe. Windows may warn that the app isn't known: More info > Run anyway.
2. Linux: allow the AppImage to run (its Properties > Permissions) and open it, or extract neobandit-linux.tar.xz anywhere and
   start neobandit.
3. Choose your games folder. The library finds the games in it, and in the folders inside.

Double-click a game to play it. Ctrl+O, or dropping a file on the window, opens a game that isn't in the library.
Games continue where you left them: right-click a game and choose Restart from the beginning to start over. The two autosaves
from before stay in Load state, as Earlier autosave 1 and 2 (big ones, such as PSP's, keep one or none).
Click a game's star to add it to your favorites, or right-click the game to give it a name or a cover of your own.
Discover shows games you haven't played, others each day. F1 shows the keys; during a game, F1 or Escape opens the menu. The settings are in Tools > Settings.
Keys, gamepad buttons and the app's shortcuts can be changed in the settings, under Controls, and so can who plays with what. The picture there moves with your gamepad, to test it.
F11 or Alt+Enter changes between the window and the full screen UI at any time, also during a game. Games start in full screen:
Tools > Settings > Games turns it off.
Keyboard: WASD or the arrows to move, Z X C V for A B Y X (on PlayStation: Cross,
Square, Circle, Triangle), or J K L I in their places on the controller, Enter is Start and Backspace is Select.
In arcade games, Z X C V B N are the buttons A to F.
Space held is fast-forward, and Tab turns it on and off. T held is turbo.
F2 next video filter, F3 FPS, F6 save state, F7 load state, F8 screenshot. Cheats, the next state slot and mute have no key
until you give them one. Outside of a game, F5 looks for new games.
Screenshots go to Pictures > Screenshots > NeoBandit; Tools > Settings > General changes it.
On a touch screen, touching the game shows touch controls; a key or a gamepad hides them. Their
size and place are in the game's menu, under "Edit touch controls". In the library and the full screen UI,
a tap plays a game and holding it shows its menu.

Gamepads work when plugged in, before or during a game: Xbox and others with XInput, PlayStation and
Switch (not Switch 2). Their Guide, PS or Home button opens the game's menu.

With a gamepad on, the app starts in its full screen UI, made for gamepads and TVs: LB and RB change the tab, A plays,
X shows a game's options, Y makes it a favorite, View changes between large tiles, small tiles and a list, and B in Home
goes back to the desktop version or closes the app. F11 and the Full screen button open and close it too, and the Guide, PS or Home
button opens it. It works with the mouse and touch as well, and with the keys
of the games: WASD or the arrows move, Q and E change the tab, Z or Enter chooses, X, Esc or Backspace goes back,
C shows a game's options, V makes it a favorite and Tab changes the view. Tools > Settings > General chooses which one the app starts in.

Artwork is downloaded as games are shown. File > Import > RetroArch artwork copies what RetroArch already has.
Colors: Tools > Settings > General has the light, dark and OLED black themes, and the theme color.
Nintendo DS games hear your microphone while you hold L2 (1 on the keyboard). Tools > Settings > Video and sound chooses
which one, or turns it off. If they hear nothing, check that Windows lets desktop apps use it: Settings > Privacy > Microphone.

Immersive mode, in Tools > Settings > Video and sound, fills the black bars with the picture's colors.
Cloud saves, in the settings of the versions that have them, keeps your saves in Google Drive, shared with NeoBandit
on Android.

Cheats: in the game's menu, or Game > Cheats. RetroArch's are downloaded, and you can add or import your own.

ROM hacks and translations: put the patch (.bps, .ups or .ips) next to the game, with the same name ("Game.sfc" and "Game.bps").
It's used each time the game starts, and the game's file isn't changed. Works with games in a zip too, not with discs of
several files, CHD or arcade games. A hack keeps the saves of its game: to have both, make a copy of the game with another name.

A folder named after its system ("PSX", "Dreamcast", "FBNeo"...) tells which system its games are for.
Games that aren't recognized, and aren't in such a folder, don't show up in the library.

Your files are in Documents, in NeoBandit (File > Open the NeoBandit folder), laid out as on Android:
  ROMS      your games, if you want them there: other folders can be added in the settings
  bios      BIOS files, for the systems that need them: put them here, in folders or not, and each goes to its place
  saves     the games' own saves
  states    save states and autosaves
  state-previews  their pictures
  cheats    each game's cheats, as RetroArch's .cht files
  custom-covers  the covers you chose
  remaps    optional: RetroArch's .rmp files, to change one game's buttons (remaps/FinalBurn Neo/mslug3.rmp)
  settings.ini, playtime.json   settings; favorites, play time and names
What can be made or downloaded again is in AppData\Local\NeoBandit (Linux: ~/.local/share/NeoBandit): covers, the games list and log.txt.
To keep everything next to the app instead (also next to the AppImage), make an empty file called portable.txt there.
To update, install the new version over the old one, or replace the zip's folder or the AppImage. Uninstalling on Windows
(Settings > Apps) keeps your files in Documents.
Up to test 10 those folders were called Lemuroid-S: rename them to NeoBandit to keep your saves and settings.
Saves can be copied from there and back. States only
load when both devices have the same version of the core.

If something goes wrong, send log.txt (Help > Show the log).

NeoBandit is free software (GNU GPL version 3, see LICENSE.txt; the other projects' licenses are in THIRD-PARTY-LICENSES.txt): https://github.com/DCXZero/NeoBandit
Based on Lemuroid by Filippo Scognamiglio. The cores are libretro's, each with its own licence and source:
https://docs.libretro.com/development/licenses/
Built with Qt (LGPL 3, https://www.qt.io), SDL and SQLite.
