# Author

Android Auto and CarPlay for the factory LG GEN15 radio. Copyright (C) 2026 kvonloraque, GPL-3.0 (see LICENSE).
Original project: https://github.com/kvonloraque/Hyundai-Gen15-AA-Mod

# Third-party software

| Part | Origin | Licence |
|---|---|---|
| `radio/tls`, `radio/carplay/tls`; in releases `HyundaiTLSK.dll`, `HyundaiTLS15.dll` and a part of `HyundaiCarPlay.exe` | [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) 3.6, commit `82e69999f91126589a28b70dd75b69fbcabe2711`, with `mbedtls_x509_tz.patch` (accepts a time zone offset in certificate dates) | Apache-2.0 OR GPL-2.0-or-later; used here under Apache-2.0 |
| `radio/player` | DirectShow source approach informed by [TheSecondPath/aaview-ce](https://github.com/TheSecondPath/aaview-ce), commit `982d336bdc6e72c2d58f7e3ec66de9a5de74e8f2` | GPL-3.0 |
| `radio/carplay/video`; in releases `HyundaiCPVideo.exe` | [FFmpeg](https://ffmpeg.org) 2.8.22 (libavcodec, libavutil), changed by `ff_radio.py`; the original sources are attached to the release | LGPL-2.1-or-later, text in `HyundaiCP\\FFMPEG_LICENCJA.txt` |
| `radio/music/third_party/libmad-0.15.1b`; in releases `HyundaiMuzyka.exe` | [libmad](https://www.underbit.com/products/mad/) 0.15.1b, Underbit Technologies | GPL-2.0-or-later, text in `Muzyka\\LIBMAD_LICENCJA.txt` |
| Android Auto message layout | Message numbers and fields follow the open-source projects aasdk and openauto | - |

Not included and not downloaded by any program of this project, because they are not ours to distribute: the radio's firmware, `DecodeFilter.dll`, `VideoRenderer.dll`, head unit certificates and keys, Apple certificates or keys (the radio uses its own chip), Microsoft's Windows CE compiler and SDK.

Hyundai, Kia, LG, Android, Android Auto, Google, Apple CarPlay and Windows are trademarks of their owners. This project is not affiliated with or endorsed by any of them.
