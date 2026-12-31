---
title: NeoBandit Privacy Policy
permalink: /privacy/
text: true
---

# Privacy policy

_Last updated: 31 December 2026_

NeoBandit is a free, open-source emulator for Android, Android TV, Windows and Linux. It has no ads, no
analytics and no tracking, and its developer does not collect, store or share any personal data. This
page explains what the app does with your device and the internet.

## Data collected

None. NeoBandit has no accounts of its own and no servers, and it sends no information about you, your
device or your games to the developer. What it asks other services for, and only when a feature needs it,
is listed below.

## Your files

Your games, saves, save states, BIOS files, covers, cheats and settings stay on your device.

- **Android:** in the folders you choose (the NeoBandit folder and, optionally, a ROMs folder) and in the
  app's own storage. NeoBandit only reads and writes the folders you pick, and the NeoBandit folder. It
  does not ask for "All files access". On Android 10 and older, it uses the storage permission to create the
  NeoBandit folder, and to open the folders you pick on Android TV devices without a folder picker.
  If Android's own backup is turned on, Android may keep NeoBandit's settings and games list, but not your games, saves or Google sign-in, in
  your Google account. Screenshots you take go to your Pictures folder. The log in Settings > Help is only read
  when you open it, and only leaves your device if you copy or share it.
- **Windows and Linux:** in the NeoBandit folder in your Documents, and in the app's local data folder
  (AppData\Local\NeoBandit on Windows) for covers, the games list and logs of what the app did. The
  logs are never sent anywhere. NeoBandit also reads the games folders you add, and saves screenshots to your
  Pictures folder or the one you choose.

## Internet connections

NeoBandit connects to the internet only for these things:

- **Emulator cores (Android).** Cores that are not built into the app are downloaded when a game needs
  them: from Google Play (Google Play version) or from the NeoBandit repository on GitHub (other
  versions). On Windows and Linux they come with the app.
- **Covers.** Box art, screenshots and title screens are downloaded from the libretro thumbnails server
  (thumbnails.libretro.com) and its copy on GitHub (raw.githubusercontent.com), based on the game's
  name. Downloaded covers are kept on your device, so each one is downloaded only once.
- **Cheats.** When you open a game's cheats, or download them all, the lists come from the libretro and
  FinalBurn Neo cheat databases on GitHub, based on the game's name. The button that looks for more cheats
  opens your browser at gamehacking.org, or at a DuckDuckGo search for it, with the game's name or
  checksum in the address.
- **Games that go online.** A few Nintendo DS and Dreamcast games have online features of their own. If you
  use them, the emulator connects to the servers the game asks for, which are run by other people.
- **Google Drive save sync (optional, off until you link an account).** See below.
- **Update check (not in the Google Play version).** As often as you choose in Settings, or never,
  NeoBandit asks GitHub for the latest release. On Android, if you choose to update, it downloads the new
  APK from GitHub and opens Android's installer. On Windows and Linux it only shows a link.
- **Rating prompt (Google Play version only).** Google Play may occasionally show its standard "rate this
  app" prompt. This is handled entirely by Google Play.

These services see the usual information any internet request includes, such as your IP address. Their
own privacy policies apply: [GitHub](https://docs.github.com/site-policy/privacy-policies/github-general-privacy-statement),
[Google](https://policies.google.com/privacy), [libretro](https://www.libretro.com/),
[GameHacking.org](https://gamehacking.org/), [DuckDuckGo](https://duckduckgo.com/privacy).

## Google Drive save sync

If you link a Google account, NeoBandit copies your saves and, if you choose, your save states and their
pictures between your device and a private app folder in your own Google Drive. The copies go directly
between your device and Google, over an encrypted connection. Nobody else receives them, the developer
included.

- **What it can access:** only the files it created in that folder (Google's `drive.appdata`
  permission), not the rest of your Drive, and your account's email address, only to show you which
  account is linked.
- **Signing in:** it happens with Google: through Google Play services in the Google Play version, and on
  Google's own page in your browser in the others. NeoBandit never sees your password.
- **What is kept on your device:** the account's email address and, except in the Google Play version, the
  key Google gives the app to use that folder. Both are deleted when you unlink the account.
- **How it is protected:** everything sent to or received from Google is encrypted (HTTPS). On your device,
  the key is kept in the app's private storage on Android, and in a file of your own user account on
  Windows and Linux.
- **What it is used for:** only for syncing your saves. Data from Google is never used for advertising, never
  sold, never shared with anyone, and never used to develop or train AI or machine learning models.
- **Turning it off:** unlink the account in the app at any time. In the Google Play version this also
  withdraws NeoBandit's access to your Drive. The other versions only forget the account on that device, so
  that your other devices stay linked: you can withdraw access for all of them at
  [myaccount.google.com/connections](https://myaccount.google.com/connections).

NeoBandit's use of information received from Google APIs adheres to the
[Google API Services User Data Policy](https://developers.google.com/terms/api-services-user-data-policy),
including the Limited Use requirements.

## Deleting your data

The developer holds no data about you, so there is nothing to request from us. Everything NeoBandit
stores is on your device or in your own Google Drive, and you can delete it yourself at any time:

- **On Android:** delete the NeoBandit folder (saves, states, covers), and uninstall the app or
  clear its data in Android Settings > Apps > NeoBandit > Storage.
- **On Windows and Linux:** File > Open the NeoBandit folder shows where your files are. Delete that
  folder and, unless the Windows installer's uninstaller already did, the app's local data folder (AppData\Local\NeoBandit on Windows, ~/.local/share/NeoBandit on
  Linux) and the app itself.
- **In Google Drive (save sync):** unlink the account in the app, then open
  [Google Drive](https://drive.google.com) > Settings > Manage apps > NeoBandit > Options >
  Delete hidden app data. You can also remove NeoBandit's access at
  [myaccount.google.com/connections](https://myaccount.google.com/connections).

If you need help, open an issue at https://github.com/DCXZero/NeoBandit/issues.

## Permissions

On Android:

- **Internet and network state:** for the connections above.
- **Install apps (GitHub version only):** to install an update you chose to download.
- **Notifications and foreground service:** to show progress, and keep working, while scanning games,
  downloading, importing or syncing saves, or saving a game in the background.
- **Storage (Android 10 and older only):** to create and use the NeoBandit
  folder, and the folders you pick where Android's folder picker isn't available.
- **Android TV home screen:** to show your recently played games as a channel on the TV home screen.
- **Microphone (optional):** only for Nintendo DS games that use it. Audio is passed to the game and is
  never recorded or sent anywhere.
- **Vibration:** for touch-control and rumble feedback.

On Windows and Linux, the microphone is also used only for Nintendo DS games, and can be turned off in the
settings.

## Children

NeoBandit does not collect data from anyone, including children.

## Changes

Changes to this policy will be published on this page, with a new date at the top.

## Contact

Questions about this policy: open an issue at https://github.com/DCXZero/NeoBandit/issues
