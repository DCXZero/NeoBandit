---
title: Games
menu: Games
permalink: /wiki/games/
order: 4
description: Folders, files, discs, ROM hacks and translations in NeoBandit.
---
## Folders

Put your games in your games folder, in folders or not: most are recognized by themselves. In a folder named after its system, NeoBandit always knows what they are. **Arcade games need it:** `fbneo` or `mame`.

| Maker | Folder names |
|---|---|
| Nintendo | `nes` `snes` `n64` `gb` `gbc` `gba` `virtualboy` `pokemini` `nds` `n3ds` |
| Sega | `sg-1000` `mastersystem` `genesis` `gamegear` `segacd` `sega32x` `dreamcast` |
| Sony | `psx` `psp` |
| SNK | `neogeocd` `ngp` `ngpc` |
| Atari | `atari2600` `atari5200` `atari7800` `atarilynx` |
| Arcade | `fbneo` `mame` |
| Others | `pcengine` `wonderswan` `wonderswancolor` `colecovision` `intellivision` `vectrex` `dos` |

Capital letters don't matter. The [systems page](../../systems/) has each system's files and core.

## Files

- **Zip:** each game in its own .zip works. Arcade games stay in their .zip, with its name unchanged.
- **Discs:** .chd is best, one file per disc. With .cue and .bin, keep them together.
- **Games with several discs:** for PlayStation and Dreamcast, a .m3u file with the names of the discs, one per line, makes them one game. Change the disc in the game's menu.
- **DOS:** put the game in a .zip, and change the end of its name to .dosz.
- **Arcade:** a game's files have to match the core's version. If a game doesn't start in `fbneo`, try it in `mame`.

## ROM hacks and translations

Put the patch (.bps, .ups or .ips) next to the game, with the same name: `Game.sfc` and `Game.bps`. It's used each time the game starts, and the game's file isn't changed.

- It works with games in a .zip. It doesn't with arcade games, .chd, or discs of several files.
- A hack uses its game's saves. To have both, make a copy of the game with another name.

## Library

- Covers are downloaded by the game's name. Artwork type, in the settings, chooses box art, screenshots or title screens.
- Discover, on Home, shows games you haven't played, others each day.
- To give a game a name or a cover of your own, open its options: hold it on a phone, right-click it on Windows and Linux.
- **Delete a game:** the last of its options deletes its files too, all of them for a disc game. On Windows and Linux they go to the Recycle Bin or the trash; on Android they can't be brought back. Its saves and states stay.
