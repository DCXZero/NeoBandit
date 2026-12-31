---
title: Problems
menu: Problems
permalink: /wiki/problems/
order: 11
description: What to try when something doesn't work in NeoBandit.
---
**A game doesn't show up.** Check that its [file type](../../systems/) works, put it in a [folder named after its system](../games/), and scan again.

**A game doesn't start.** Check if its system [needs a BIOS](../bios/). An arcade game may need another version of its files.

**It's slow.** Turn HD mode off, set Internal resolution to Native, or try 30 FPS mode. Nintendo DS, 3DS, PSP and Dreamcast need a fast device.

**The picture is black, or the app closes.** Change [Graphics API](../picture/) in Settings > Video and sound, and update your graphics driver.

**A setting does nothing.** Some only change after you close and reopen the game: they say so.

**A save state doesn't load.** It may be from another version of the core. Load an earlier one, or continue from the game's own save.

**Dreamcast says no controller is connected.** The save state is from a version before controllers were fixed. Restart the game.

**Windows says the app isn't known.** More info > Run anyway.

**The microphone doesn't work on Windows.** Settings > Privacy > Microphone: let desktop apps use it.

## Report a bug

Open an [issue on GitHub](https://github.com/DCXZero/NeoBandit/issues) with:

- your device, its system and NeoBandit's version: Settings > Help > Copy version info copies all of it, and nothing personal;
- the game's system, and what you did before it happened;
- the log: Settings > Help > Show the log. On Android, press Copy or Share there. On Windows and Linux it opens the folder of `log.txt`; after a crash, open the app once, and send `log-crash.txt` too, from the same folder.

Don't send games or BIOS files.
