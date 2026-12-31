---
title: Windows and Linux
menu: Windows and Linux
permalink: /wiki/windows-linux/
order: 2
description: Install, update and uninstall NeoBandit on Windows and Linux.
---
It needs 64-bit Windows 10 or 11, or a 64-bit Linux from 2024 on, such as Linux Mint 22 or Ubuntu 24.04, and a graphics driver with OpenGL 3 or newer.

## Install

- **Windows, installer:** open `NeoBandit-windows-setup.exe`. It installs it for you alone, or for everyone with an administrator's permission, in the folder you choose.
- **Windows, portable:** extract the .zip anywhere and open `NeoBandit.exe`.
- **Linux, AppImage:** allow it to run (its Properties > Permissions), and open it.
- **Linux, portable:** extract the .tar.xz anywhere and start `neobandit`.

Windows may warn that the app isn't known: More info > Run anyway.

## First steps

The first time, NeoBandit asks for a theme, your games folder, a video filter, and saves to import from RetroArch or another emulator. All of it can be skipped and changed later.

Settings > Advanced > Rerun first-launch setup shows these steps again.

## The two UIs

The **window** has the library, menus and settings for a mouse and keyboard. The **full screen UI** is for gamepads and TVs, and works with mouse, keys and touch too. F11 or Alt+Enter changes between them at any time, also during a game.

With a gamepad on, the app starts in the full screen UI. Settings > General chooses which one it starts in.

## Update

The app tells you when there is a new version. Settings > General chooses how often it looks.

Install the new version over the old one, or replace the portable folder or the AppImage. Your files stay.

## Keep everything next to the app

Make an empty file called `portable.txt` next to the app (or next to the AppImage). Games, saves, covers and settings are then kept there, for example on a USB drive.

## Uninstall

On Windows: Settings > Apps. Your games, saves and settings stay in Documents > NeoBandit: delete that folder if you don't want them. For the portable versions, delete the app, that folder, and the [app's data folder](../files/).
