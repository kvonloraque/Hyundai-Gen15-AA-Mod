# Building

Most people should use the ZIP from Releases. Building needs Windows.

| Part | Tools | Command |
|---|---|---|
| `radio/launcher` (all installers too) | Python 3 with `ziglang` (Clang, LLD) | `radio/launcher/build.ps1 -Python <python.exe>` |
| `radio/player` | as above | `python radio/player/build_exe.py <source.c> <output.exe>` |
| `radio/tls` | as above, plus a checkout of Mbed TLS with the patch applied (`HY_MBEDTLS`) | `python radio/tls/build_kabel.py` |
| `radio/service` | Microsoft's MIPS compiler for Windows CE and the CE 5 standard SDK (not included) | `radio/service/build.ps1 -Sdk <folder>` |
| `radio/carplay` | all of the above, plus FFmpeg 2.8.22 (`HY_FFMPEG`) | `radio/carplay/build.ps1 -Sdk <folder> -Python <python.exe>` |
| `radio/music` | Python 3 with `ziglang` | `python radio/music/player/build_player.py <source.c> <output.exe>` |

Entry points in `radio/launcher`: `nav_launcher.c` (the launcher), `install_all.c` (NavInstall.exe of a release), `extras_install.c` (DodatkiInstall.exe), `nav_restore.c`, `carplay_remove.c` (CarPlayUsun.exe). Optional looks: `nav_launcher_tlo.c`, `tlo_install.c`, `HyundaiSkin.c`; their backgrounds and colour tables are in `radio/launcher/tlo_bmp` (own artwork, GPL-3.0 like the code). `radio/player/src/HyundaiPlayLive.c` is the Android Auto player, `radio/music/player/src/muzyka.c` the music player.

**FFmpeg.** `radio/carplay/video` expects in `HY_FFMPEG` the unpacked sources of FFmpeg 2.8.22 (attached to every release that contains CarPlay) and a libavutil built for MIPS. The changes to FFmpeg are applied to a copy during the build by `ff_radio.py`; its licence (LGPL 2.1) allows you to change and rebuild the decoder and put it back into the program.

`radio/launcher/cerom.h` (in the installer) reads a Windows CE `NK.bin`, unpacks the LZX-compressed sections and rebuilds the two decoder modules as ordinary DLLs. They are used only if size, CRC-32 and FNV-1a match the tested files.

**A rule for this radio:** no new DLLs for programs. Libraries of all programs share one address space in Windows CE 6, and the radio's picture decoder has a fixed address and no relocations. A large new library pushes it away, and the picture stays black.

The author's offline tests run the compiled MIPS programs in an emulator together with parts of the radio's firmware. They cannot be published. `radio/service/test_audio.py` runs without any radio files.

`phone/`, `tools/relay_pc.py`, `tools/hlnk.py` and `tools/test_hlnk.py` belong to the phone app that was needed up to 0.7.2. The service still contains that way as a fallback for a folder without `HyundaiTLSK.dll`.
