# Android Auto on the factory Hyundai head unit (LG GEN15), e.g. i40 2011–2014

**[Wersja polska](README.pl.md)** · [Installation](docs/INSTALL.en.md) · [Looks](docs/LOOKS.en.md) · [How it works](docs/HOW_IT_WORKS.md)

Shows Android Auto on the original navigation screen, through the original USB port. No new head unit, no extra box.

![Android Auto on the factory screen of a Hyundai i40](docs/img/android-auto.jpg)

*A 2013 Hyundai i40, the factory screen.*

> ## ⚠️ Read this first
> - **This is an experiment, not a finished product.** Every feature is experimental.
> - **You use it at your own risk.** The author is not liable for damage to the radio, car or phone, for lost data, or for any other consequence. There is no promise that it works, not even on an identical radio.
> - **Tested by the author on one car:** a 2013 Hyundai i40, GEN15 radio, system version **8.2.6**. Users report it working on more cars (see [Which cars](#which-cars)).
> - **It should also work on other versions and models, Kia included, whose radio software matches in the files the program relies on.** It does not look at the version number: the installer checks the radio program `Lisa.exe` (size and checksum), and the USB driver checks 91 parts of the system code. Comparing the official updates on a computer showed this holds for **8.2.5** (e.g. Kia Rio and Sorento) and **8.2.7**; users have since run it on both, and one reports it working on **8.2.3**. On a radio that does not match, the installer refuses and changes nothing. Do not try to get around that.
> - A radio update removes the program; install it again afterwards.
> - **Install and test only while parked.** Do not operate the screen while driving.
> - It replaces the factory navigation, which is then unavailable. The original file stays in the radio and can be restored.

## What works

- full-screen Android Auto with touch
- opens with the MAP button; RADIO, MEDIA and phone return to the stock screens while Android Auto stays connected
- music through the car speakers with navigation prompts over it
- the reversing camera and phone calls take over the screen as before
- music pauses when you switch to another source (e.g. FM)
- the radio's microphone for Google Assistant
- the phone app works in the background; the phone can show anything else or switch its screen off
- English and Polish texts
- optional: setting the radio's clock from the phone, e.g. with a broken GPS (off by default)
- dimming the whole radio screen from the menu (70, 50, 30 or 15%), e.g. for night driving
- optional: other backgrounds and colours for the radio's own screens

## Limits

- cable only, **Android 11 or newer** only (required by Google since November 2026); **no iPhone, no CarPlay**
- Android Auto's developer mode is required, and its head unit server must be started again after every phone restart
- slight touch lag and occasional audio skips; users report that music can stutter, mostly while the map is moving ([#7](https://github.com/kvonloraque/Hyundai-Gen15-AA-Mod/issues/7), [#10](https://github.com/kvonloraque/Hyundai-Gen15-AA-Mod/issues/10)); for one of them it got better with 0.7.2
- Android Auto stays in its day theme, also at night
- the picture runs at 30 frames per second (60 can be chosen in the menu, but is less smooth on this radio)
- the longest session measured by the author was about 20 minutes (12 with this version); users report longer trips, one of them a first hour without a single disconnect, but long drives are still little tested

## Which cars

The official Hyundai and Kia update puts the same **GEN15** radio software on several models. This program relies on that software, so it may work there too. The author tested the i40; "works" below also covers reports from users. The rest is a list to try at your own risk.

| Car | Model years | Latest version | Status |
|---|---|---|---|
| **Hyundai i40** | 2011–2014 | 8.2.7 | works on 8.2.6 (2013 car), users: 8.2.3 (2013), 8.2.5 (2011, 2012, 2013), 8.2.6 (2013, 2014) and 8.2.7 (2012) |
| **Hyundai i30** | 2011–2017 | 8.2.7 | works on 8.2.7 (one user, 2016 car) |
| Hyundai Veloster | 2011–2017 | 8.2.7 | untested |
| Hyundai Santa Fe | 2012–2014 | 8.2.6 | untested |
| Hyundai ix35 | 2013–2015 | 8.2.6 | untested |
| Hyundai ix35 Fuel Cell | 2013–2018 | 8.2.7 | untested |
| Kia Carens | 2012–2016 | 8.2.7 | untested |
| Kia Sportage | 2014–2015 | 8.2.7 | untested |
| **Kia Ceed** | 2012–2015 | 8.2.6 | works on 8.2.6 (users, 2013, 2014 and 2015 cars); some facelifted 2015 cars have another radio (its settings show a Wi-Fi tile, among others), where it will not work; the looks do not change Kia's screens yet |
| Kia Optima | 2011–2015 | 8.2.6 | untested |
| Kia Rio | 2012–2014 | 8.2.5 | untested; 8.2.5 has the same radio software as 8.2.6 (compared on a computer) |
| Kia Sorento | 2012–2014 | 8.2.5 | untested; 8.2.5 has the same radio software as 8.2.6 (compared on a computer) |

The list comes from comparing the files of update 8.2.7 with the update pages of [Hyundai](https://update.hyundai.com/EU/EN/updateNoticeView/software-version) and [Kia](https://update.kia.com/EU/EN/updateNoticeView/software-version) (December 2026). One model may have been sold with different radios, so the installer checks the software itself and changes nothing if it is another one.

**It will not work** on the Hyundai ix20 and other GEN10 (Gen 1.0) radios, nor on newer systems, e.g. an i40 whose version starts with `ST.VF` or `VF`. One official update contains the software of both GEN10 and GEN15, with the same version number, so the number alone does not tell which radio you have. The GEN10 files have another main program and another USB driver, and the installer refuses there.

**Phones** users report it working with: Samsung S24 Ultra, S25 Ultra, S26 and Fold 7, POCO F8 Ultra, Xiaomi Mi 10T Pro (Android 12) and Google Pixel 10a (Android 17). The S24 Ultra and S26 stutter at times, and the POCO F8 Ultra sometimes disconnects (possibly the cable). The author uses a POCO F9 Ultra (Android 16).

Tried it on a car from the list? Please open an issue, whether it worked or not.

## What you need

1. A car with factory navigation, a **GEN15** radio and system version **8.2.5**, **8.2.6** or **8.2.7**; one user reports 8.2.3 working. On the system info screen in the radio's settings look at **"System version"**, not at "Firmware version": that is another number (e.g. 5.6.7_VF_WA) and does not matter here.
2. A Windows PC and a FAT32 USB stick.
3. A phone with Android 11 or newer and a **good USB data cable**. The cable is the most common cause of disconnects, slow connecting and stutter, even if the phone charges through it. Several users fixed these just by changing it.

**One file can not be included** because it is not ours: the certificate Android Auto asks for. `Przygotuj.bat` opens the page of the public project that contains it and, after one click there, finds the download by itself ([details](docs/INSTALL.en.md#certificate)). The picture decoder is taken from your own radio, so no update has to be unpacked. The guide also describes [how to reach Windows CE](docs/INSTALL.en.md#windows-ce).

## Optional: looks for the radio's own screens

A separate add-on changes the backgrounds and colours of the factory screens (FM, phone, settings, climate). Choose the look in the menu under MAP: Sunset, Aurora, Graphite, Christmas, Terminal or Factory.

![Preview of the looks](docs/img/looks-preview.jpg)

![The five looks in the car](docs/img/looks-car.jpg)

It writes to the radio's graphics files and keeps a copy of the originals. The looks and restoring the originals were tested in one car. Description, warnings and installation: [LOOKS.en.md](docs/LOOKS.en.md).

## Installation

Download `AndroidAuto-i40-v….zip` from [**Releases**](https://github.com/kvonloraque/Hyundai-Gen15-AA-Mod/releases/latest) and follow the [step-by-step guide](docs/INSTALL.en.md). Do not take "Code → Download ZIP" or "Source code": they hold only the code, without the ready programs. Allow about 30 minutes. The program that prepares the USB stick speaks English unless your Windows is in Polish.

## Feedback

Open an issue with the model year, the radio's system version, the phone model and `NavInstall-report.txt` from the stick. Look through drive reports (`Download/HyundaiRaporty` on the phone) before posting them. **Never post `hu_cert.der` or `hu_key.der`.**

## Related project

[aaview-ce](https://github.com/TheSecondPath/aaview-ce) brings wireless Android Auto to a 2014 Veloster with the LG radio without navigation, using a Raspberry Pi. The video part of this project was informed by it. This project is for the radio with factory navigation and needs no extra device.

## Support

The program is free. If you like, you can buy me a coffee: **[ko-fi.com/kvonloraque](https://ko-fi.com/kvonloraque)** (in Poland: [buycoffee.to](https://buycoffee.to/kvonloraque), BLIK). It is a voluntary tip, not a payment for the program, and buys no support or warranty.

## Licence

Copyright © 2026 kvonloraque. Licensed under [GPL-3.0](LICENSE), without any warranty. You may use, change and share it, but keep the author and licence notices, mark your changes and publish their source code under the same licence. Third-party projects are listed in [NOTICE.md](NOTICE.md).

A hobby project, not affiliated with or endorsed by Hyundai, Kia, LG or Google. Names and marks belong to their owners and only describe compatibility. The repository contains no radio firmware and no third-party keys. Much of the code was written with AI assistance.
