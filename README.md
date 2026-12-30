# NeoBandit cores

The emulator cores NeoBandit uses, one folder per set. An app version always uses the same set on every platform: the folder named in its `CoresRelease.VERSION`. A folder in use is never changed.

**2026.12.30** (1.2.0): every core at the version below, for all platforms. Most are libretro's own builds ([buildbot.libretro.com](https://buildbot.libretro.com/nightly/)), unmodified and zipped; the others were built from the same sources with `scripts/build-cores.sh` on master. FinalBurn Neo and MAME 2003-Plus have small patches so their save files go through the app's folder access (`scripts/core-patches/`).

**2026.11.24** (1.1.x, Android only): libretro's builds from 2026-11-24, and Azahar 2127.0 built here.

| File | For |
|---|---|
| `<abi>-lib<core>_libretro_android.so.zip` | Android |
| `linux-x86_64-<core>_libretro.so.zip` | Linux |
| `windows-x86_64-<core>_libretro.dll.zip` | Windows, Xbox |
| `switch-<core>_libretro_libnx.a.zip` | Switch (static libraries) |
| `ppsspp-assets.zip` | PPSSPP's support files |

Not available: melonDS DS on 32-bit x86 Android and Switch; Azahar on Android other than arm64 and on Switch.

## Versions in 2026.12.30

| Core | Source | Version |
|---|---|---|
| a5200 | https://github.com/libretro/a5200 | `5ebcb901d46b49cee77bae03f047c72b9441c39b` |
| azahar | https://github.com/azahar-emu/azahar | `5f885223e336d9059835cc37255a3999f7dcb042` |
| dosbox_pure | https://codeberg.org/schelling/dosbox-pure | `9f82967` |
| fbneo | https://github.com/libretro/FBNeo | `d426fa93977493da2e32303a67f17ddfa8290014` |
| fceumm | https://github.com/libretro/libretro-fceumm | `61d40c753596cea0895701c3a8d27c50714b21b3` |
| flycast | https://github.com/flyinghead/flycast | `105342d53fc181493cd372c8f1ebf5c49621ed1a` |
| freeintv | https://github.com/libretro/FreeIntv | `73d7dc863e0cadc798c0cdf110901dd0a0ed8c36` |
| gambatte | https://github.com/libretro/gambatte-libretro | `5ab5012179b54dd2f8c142f324d3e714c98cecac` |
| gearcoleco | https://github.com/drhelius/Gearcoleco | `e8d9ed7ab1fc7f8003b3c9ae0e5bfe7c782cf761` |
| genesis_plus_gx | https://github.com/libretro/Genesis-Plus-GX | `5d0164bc3f6795c84bc1f0035554743d14604acc` |
| handy | https://github.com/libretro/libretro-handy | `bc55d462f0b2d6b073ea93dc552ebd73cec60fd1` |
| mame2003_plus | https://github.com/libretro/mame2003-plus-libretro | `a5b964d727f9079fa15f1e86d4d24fa5e245d094` |
| mednafen_ngp | https://github.com/libretro/beetle-ngp-libretro | `a50d5ac288a81f2104ddf43195a4efdd15c72227` |
| mednafen_pce_fast | https://github.com/libretro/beetle-pce-fast-libretro | `2e08e70fdb558ad865b738d48ffab5b03c4716e7` |
| mednafen_vb | https://github.com/libretro/beetle-vb-libretro | `3d8052cfee21bf3987545edc684c37f150155d4f` |
| mednafen_wswan | https://github.com/libretro/beetle-wswan-libretro | `77d26500ac23f7d30ecfd4014a9ce2bdcbe67963` |
| melondsds | https://github.com/JesseTG/melonds-ds | `f394adbacb5722ee97c1b37c8064da9a25818310` |
| mgba | https://github.com/libretro/mgba | `0756cfb071bf1031b60777cfa02efa360a015c32` |
| mupen64plus_next | https://github.com/libretro/mupen64plus-libretro-nx | `8623e490a8773fcb6c10f424cebbdb0ac44e88ea` |
| neocd | https://github.com/libretro/neocd_libretro | `b1e04c738cb48a1dae0574b8877f6a116d270ca1` |
| pcsx_rearmed | https://github.com/libretro/pcsx_rearmed | `e18c57469424764a191275868fa292da5899cb42` |
| picodrive | https://github.com/libretro/picodrive | `dbdec263599e9aed2a845899ee7e2c32ee74ef0c` |
| pokemini | https://github.com/libretro/PokeMini | `132111b76343559860532a1ccc094f93f1ed5650` |
| ppsspp | https://github.com/hrydgard/ppsspp | `facf1f401c5fe1cf56c66463352c80ec1f2f7419` |
| prosystem | https://github.com/libretro/prosystem-libretro | `8a88014287c7a01cd568067e5a557d0a2b2a051f` |
| snes9x | https://github.com/libretro/snes9x | `af870e0e46e02c64818d02db221040cc06d4aafc` |
| stella | https://github.com/stella-emu/stella | `8dd560091d22f9867cd9192880aa28570ed4d6db` |
| vecx | https://github.com/libretro/libretro-vecx | `dccff5402a16d1ea7c112095a8e42632bf149506` |

## Systems and licenses

| Core | Systems | Source | License |
|---|---|---|---|
| Stella | Atari 2600 | [stella-emu/stella](https://github.com/stella-emu/stella) | GPL-2.0 |
| ProSystem | Atari 7800 | [libretro/prosystem-libretro](https://github.com/libretro/prosystem-libretro) | GPL-2.0 |
| Handy | Atari Lynx | [libretro/libretro-handy](https://github.com/libretro/libretro-handy) | zlib |
| Genesis Plus GX | Genesis/Mega Drive, Sega CD, Master System, Game Gear, SG-1000 | [libretro/Genesis-Plus-GX](https://github.com/libretro/Genesis-Plus-GX) | Non-commercial |
| Mupen64Plus-Next | Nintendo 64 | [libretro/mupen64plus-libretro-nx](https://github.com/libretro/mupen64plus-libretro-nx) | GPL-2.0 |
| PPSSPP | PSP | [hrydgard/ppsspp](https://github.com/hrydgard/ppsspp) | GPL-2.0 |
| FinalBurn Neo | Arcade | [libretro/FBNeo](https://github.com/libretro/FBNeo) | Non-commercial |
| MAME 2003-Plus | Arcade | [libretro/mame2003-plus-libretro](https://github.com/libretro/mame2003-plus-libretro) | MAME (non-commercial) |
| melonDS DS | Nintendo DS | [JesseTG/melonds-ds](https://github.com/JesseTG/melonds-ds) | GPL-3.0 |
| Beetle PCE Fast | PC Engine | [libretro/beetle-pce-fast-libretro](https://github.com/libretro/beetle-pce-fast-libretro) | GPL-2.0 |
| Beetle NeoPop | Neo Geo Pocket (Color) | [libretro/beetle-ngp-libretro](https://github.com/libretro/beetle-ngp-libretro) | GPL-2.0 |
| Beetle Cygne | WonderSwan (Color) | [libretro/beetle-wswan-libretro](https://github.com/libretro/beetle-wswan-libretro) | GPL-2.0 |
| Azahar | Nintendo 3DS | [azahar-emu/azahar](https://github.com/azahar-emu/azahar) | GPL-2.0 |
| PicoDrive | Sega 32X | [libretro/picodrive](https://github.com/libretro/picodrive) | Non-commercial |
| a5200 | Atari 5200 | [libretro/a5200](https://github.com/libretro/a5200) | GPL-2.0 |
| Flycast | Dreamcast | [flyinghead/flycast](https://github.com/flyinghead/flycast) | GPL-2.0 |
| NeoCD | Neo Geo CD | [libretro/neocd_libretro](https://github.com/libretro/neocd_libretro) | LGPL-3.0 |
| Beetle VB | Virtual Boy | [libretro/beetle-vb-libretro](https://github.com/libretro/beetle-vb-libretro) | GPL-2.0 |
| PokeMini | Pokémon Mini | [libretro/PokeMini](https://github.com/libretro/PokeMini) | GPL-3.0 |
| vecx | Vectrex | [libretro/libretro-vecx](https://github.com/libretro/libretro-vecx) | GPL-3.0 |
| Gearcoleco | ColecoVision | [drhelius/Gearcoleco](https://github.com/drhelius/Gearcoleco) | GPL-3.0 |
| FreeIntv | Intellivision | [libretro/FreeIntv](https://github.com/libretro/FreeIntv) | GPL-3.0 |
| DOSBox Pure | DOS | [schellingb/dosbox-pure](https://github.com/schellingb/dosbox-pure) | GPL-2.0 |

Thanks to the authors of these emulators and to the libretro project, which builds them.
