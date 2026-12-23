---
title: NeoBandit Privacy Policy
permalink: /privacy/
---

<!-- Copy of PRIVACY.md for GitHub Pages: keep the two in sync. -->


_Last updated: 30 November 2026_

NeoBandit is a free, open-source emulator for Android. It has no ads, no analytics and no tracking,
and it does not collect, store or share any personal data. This page explains what the app does with
your device and the internet.

## Data collected

None. NeoBandit has no account system and no servers of its own, and it sends no information about you,
your device or your games to the developer or to anyone else.

## Your files

Your games, saves, save states, BIOS files and covers stay on your device, in the folders you choose
(the NeoBandit folder and, optionally, a ROMs folder). NeoBandit only reads and writes the folders you
pick with Android's folder picker. It does not ask for "All files access". On some Android TV devices
without a folder picker, it uses the older storage permission to read your ROMs folder instead.

## Internet connections

NeoBandit connects to the internet only for these things:

- **Emulator cores.** Cores that are not built into the app are downloaded when a game needs them: from
  Google Play (Google Play version) or from the NeoBandit repository on GitHub (other versions).
- **Covers.** Box art, screenshots and title screens are downloaded from the libretro thumbnails server
  (thumbnails.libretro.com) and its copy on GitHub (raw.githubusercontent.com), based on the game's
  name. Downloaded covers are saved in your NeoBandit folder, so each one is downloaded only once.
- **Google Drive save sync (optional, Google Play version only).** If you turn it on, NeoBandit copies
  your saves and save states to a private app folder in your own Google Drive and back. It can only see
  the files it created there, not the rest of your Drive. Sign-in is handled by Google Play services. You
  can turn it off at any time in the app, which also withdraws NeoBandit's access, or remove access in
  your Google Account settings.
- **Update check (GitHub version only).** As often as you choose in Settings (daily, weekly, monthly or
  never), NeoBandit asks GitHub for the latest release. If you choose to update, it downloads the new
  APK from GitHub and opens Android's installer.
- **Rating prompt (Google Play version only).** Google Play may occasionally show its standard "rate this
  app" prompt. This is handled entirely by Google Play.

These services see the usual information any internet request includes, such as your IP address. Their
own privacy policies apply: [GitHub](https://docs.github.com/site-policy/privacy-policies/github-general-privacy-statement),
[Google](https://policies.google.com/privacy), [libretro](https://www.libretro.com/).

## Deleting your data

The developer holds no data about you, so there is nothing to request from us. Everything NeoBandit
stores is on your device or in your own Google Drive, and you can delete it yourself at any time:

- **On your device:** delete the NeoBandit folder (saves, states, covers), or uninstall the app and
  clear its data in Android Settings > Apps > NeoBandit > Storage.
- **In Google Drive (save sync):** turn off save sync in the app, then open
  [Google Drive](https://drive.google.com) > Settings > Manage apps > NeoBandit > Options >
  Delete hidden app data. You can also remove NeoBandit's access at
  [myaccount.google.com/connections](https://myaccount.google.com/connections).

If you need help, open an issue at https://github.com/DCaedus/Lemuroid-S/issues.

## Permissions

- **Internet and network state:** for the downloads above.
- **Install apps (GitHub version only):** to install an update you chose to download.
- **Notifications and foreground service:** to show progress, and keep working, while scanning games,
  importing saves or saving a game in the background.
- **Storage (older Android versions and some Android TV devices only):** to read your ROMs folder where
  Android's folder picker isn't available.
- **Android TV home screen:** to show your recently played games as a channel on the TV home screen.
- **Microphone (optional):** only for Nintendo DS games that use it. Audio is passed to the game and is
  never recorded or sent anywhere.
- **Vibration:** for touch-control and rumble feedback.

## Children

NeoBandit does not collect data from anyone, including children.

## Changes

Changes to this policy will be published on this page, with a new date at the top.

## Contact

Questions about this policy: open an issue at https://github.com/DCaedus/Lemuroid-S/issues
