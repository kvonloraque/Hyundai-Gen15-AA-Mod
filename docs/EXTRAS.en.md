# Extras: music player and removal of the factory maps

Optional. Android Auto and CarPlay work the same without them. Both extras come in one installer that asks about each of them separately, so you can take only one.

**Experimental, at your own risk.** Tested in one car (a 2013 Hyundai i40, version 8.2.6).

## Installation

1. The normal installation must work first ([INSTALL.en.md](INSTALL.en.md)).
2. Restart the radio, do not press MAP or NAV, and go to Windows CE ([how](INSTALL.en.md#windows-ce)).
3. Run `AndroidAuto\Dodatki\DodatkiInstall.exe` from the stick ("dodatki" = extras).
4. Answer the question about the player (1 of 2), then the one about the maps. **No** changes nothing.
5. It must end with `RESULT: OK`. Restart the radio.

## Music player

Plays MP3 files from the radio's card, without a phone. A **Music** tile appears on the home screen (NAV).

![Home screen with the player](img/home-music.jpg)

- folders, queue, shuffle, repeat, seeking, covers
- remembers the track and the position where it stopped
- plays through the radio's **Bluetooth music** source and switches to it by itself

**Getting music onto the radio**

1. Create a folder `Muzyka` on the stick and copy folders with MP3 files into it.
   The package also has a small Windows program for this (in Polish only): `Muzyka na pendrive\Przygotuj_muzyke.bat`. It copies a folder you choose and skips what is already there. FLAC, M4A and OGG files are converted to MP3 if you have ffmpeg.
2. Put the stick into the radio and open **Music**.
3. Choose to copy the new music from the stick to the card. Only new files are copied, at about 2 MB per second. Playing straight from the stick works too.

With the factory maps there is about 0.6 GB free on that card, without them about 5 GB (measured in one car).

The player can be hidden in the settings (**Music player**) or removed: run `DodatkiInstall.exe` again and answer **Yes** when it offers to remove it. Your music stays.

## Removing the factory maps

After the installation the factory navigation does not work anyway, and its maps take about 4.7 GB. You can free that space for music. It takes two steps, so that you can change your mind:

1. **A trial without maps.** The maps are only switched off, nothing is deleted. Restart the radio and use it for a while: check the radio, Bluetooth, phone, Android Auto, CarPlay and the rear camera.
2. **Run `DodatkiInstall.exe` a second time.** Now you choose: **Yes** = delete them for good (the program asks once more), **No** = switch the maps back on, **Cancel** = leave them switched off.

> ⚠️ **Deleted maps can not be recovered from the radio.** Only the official update brings them back (a stick made by Navigation Updater). Have such a stick, or be sure you can make one, before you delete them.
>
> The map update formats this card, so it **also deletes the music** you put there.
>
> Without maps the factory navigation can not guide, not even after `NavRestore.exe` brings its program back. `NavRestore.exe` warns about this.

A list of the files stays on the stick in `AndroidAuto\Dodatki`: `MapyRadia-spis.txt`.
