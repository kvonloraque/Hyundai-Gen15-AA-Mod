# Building

Most people should use the ZIP from Releases. Building needs Windows.

| Part | Tools | Command |
|---|---|---|
| `phone/` | JDK 17+, Android SDK (build-tools 36, platform 36) | `build_apk.ps1` |
| `radio/launcher`, `radio/player` | Python 3 with `ziglang` (Clang, LLD) | `python radio/player/build_exe.py <source.c> <output.exe>` |
| `radio/tls` | as above, plus a checkout of Mbed TLS with the patch applied | `build_tls_mips.py` |
| `radio/service` | Microsoft's MIPS compiler for Windows CE and the CE 5 standard SDK (not included) | `build.ps1 -Sdk <folder>` |

Entry points: `radio/launcher/nav_launcher.c`, `nav_install.c`, `nav_restore.c`; `radio/player/src/HyundaiPlayLive.c`. Optional looks: `nav_launcher_tlo.c` (launcher with the Tlo button), `tlo_install.c`, `HyundaiSkin.c`; their backgrounds and colour tables are in `radio/launcher/tlo_bmp` (own artwork, GPL-3.0 like the code).

`radio/launcher/cerom.h` (in the installer) reads a Windows CE `NK.bin`, unpacks the LZX-compressed sections and rebuilds the two decoder modules as ordinary DLLs. They are used only if size, CRC-32 and FNV-1a match the tested files.

The author's offline tests run the compiled MIPS programs in an emulator together with parts of the radio's firmware. They cannot be published. `phone/test` and `tools/test_hlnk.py` test the phone link without any radio files.
