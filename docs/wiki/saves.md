---
title: Saves
menu: Saves
permalink: /wiki/saves/
order: 7
description: Autosaves, save states, cloud saves and saves from other emulators.
---
## Two kinds

- **The game's own saves:** what you save inside the game, as on the console. They work in other emulators too.
- **Save states:** a picture of the exact moment, at any time. They may not load after a core is updated, or on another device with a different version, so save inside the game too. MAME 2003-Plus states may not continue exactly on another device.

## Autosave

Games are saved while you play and when you leave, and continue from there. To start over: Restart, or Restart from the beginning in the library.

Earlier autosaves are in Load state. Big ones, such as PSP's, keep one or none.

## Save states

Each game has 8, in the game's menu. On Windows and Linux, F6 and F7 use the slot chosen in Game > State slot. On Android, the quick save and quick load of a gamepad's shortcuts are apart from the 8, and last until you close the game.

## Memory cards

Each game has its own, so they never fill up. PlayStation and Dreamcast games have two.

## Cloud saves

Settings > Games > Cloud saves links your Google account. Your saves are then the same on every device with that account: Android, Windows and Linux.

- They go to a hidden folder of the app in your Google Drive. NeoBandit can't see the rest of your Drive.
- Save states are optional, for each system: some are big, and both devices need the same version of the core.
- If you play on two devices without a sync between them, the newest save is used. Windows and Linux keep the other one next to it, ending in `.backup1`.

## From other emulators

Import saves brings them in from RetroArch, another emulator's folder or a .zip. On Android it's in Settings > Library, and on Windows and Linux in File > Import. A save has to have its game's name.

To copy them yourself, put them in the `saves` folder: see [files and folders](../files/).
