# Installation, step by step (version 0.8)

**Experimental, at your own risk. GEN15 radio with system version 8.2.5, 8.2.6 or 8.2.7 only. Parked car only.** Read everything first.

You need a Windows PC with internet, a FAT32 USB stick, a phone and a USB data cable, better two different ones to try. Nothing has to be unpacked or decrypted by hand. **Nothing has to be installed on the phone.**

Coming from 0.7.x? See [Updating from 0.7.x](#update).

## 1. Check the radio

Open the system info screen in the radio's settings and read **"System version"** (e.g. 8.2.6). The number is only a hint: the installer does not look at it, it checks the radio's files and changes nothing if they do not match.

**Do not mix up two numbers.** The same screen shows "Firmware version", e.g. 5.6.7_VF_WA. That is something else: radios with different system versions have the same one, so it says nothing about compatibility. The letters VF in it are normal.

- **8.2.6:** tested in a car.
- **8.2.7:** the files the program relies on are the same as in 8.2.6. Earlier versions of the program work there for several users (a 2012 i40 and a 2016 i30 among them).
- **8.2.5** (the latest e.g. for the Kia Rio and Sorento): the radio software is the same as in 8.2.6, only the navigation differs, which the program replaces anyway. Earlier versions of the program work there for users (2011, 2012 and 2013 i40).
- **8.2.3:** one user reports it working (2013 i40).
- **Another 8.x version:** you may try, the installer checks the files itself. If it refuses, make the free official update (Navigation Updater, [Hyundai](https://update.hyundai.com/EU/EN/home) / [Kia](https://update.kia.com/EU/EN/home)). It also leaves the file on the radio from which the installer rebuilds the picture decoder. One user went from 8.2.2 to 8.2.7 this way and the program works. The update can take over an hour (80 minutes for one user), so mind the battery: keep the engine running (outdoors only, not in a garage) or connect a charger.
- **7.x or older:** nobody has reported it working there yet. Make the official update first, as above.
- **Another kind of "System version"** (`ST.…`, `VF…`, `…EUR…`): another radio, it will not work.

<a id="certificate"></a>
## 2. Prepare the stick

1. Download `AndroidAuto-CarPlay-i40-v….zip` from [**Releases**](https://github.com/kvonloraque/Hyundai-Gen15-AA-Mod/releases). Do not take "Code → Download ZIP" or "Source code": they hold only the code, without the ready programs, and `Przygotuj.bat` does not work from there. Unpack the whole ZIP, plug in the stick and run `Przygotuj.bat` ("prepare"). It speaks English unless your Windows is in Polish. Windows may warn that the file comes from the internet.
2. Click *Open the project page*. On the page that opens click the **down arrow** above the code on the right (*Download raw file*). The program notices the download by itself.
3. Confirm the stick. It creates the folder `AndroidAuto`; other files stay.
4. **Eject the stick in Windows before you pull it out.** Otherwise files may be incomplete. The installer on the radio checks this and changes nothing if the package is damaged.

**Why that extra file?** Android Auto only talks to a head unit that presents a certificate issued for car devices; a self-made one is refused (tested). It is not included because it is not ours. Such a pair is part of the public source code of the open-source project [aasdk](https://github.com/f1xpl/aasdk) (`Cryptor.cpp`). Whether you may use it is for you to judge. Your own PEM or DER files work too (*I already have the file*). CarPlay does not need it, it uses the Apple chip inside the radio.

Never share the finished folder: it contains the certificate with its key.

<a id="windows-ce"></a>
## 3. Go to Windows CE on the radio

**Restart the radio and do not press MAP or NAV**, or the program's files are in use. The service menu is the same program in 8.2.6 and 8.2.7, so the way in should be the same. Tested in a car on 8.2.6.

1. Press the **⚙ (SETUP)** button below the screen.
2. Touch the invisible areas at the very bottom of the screen in this order: **right, middle, left, middle, right, right**. The numbers show the order.

   ![Order of the areas at the bottom of the settings screen](img/setup-areas.png)

3. **Testmode Enabled (Engineering)** appears: touch **OK**. If not, leave the settings (e.g. RADIO), open them again and repeat the whole order.
4. Enter the code **654281** and touch **OK**.
5. Touch **System** in the bottom right corner, then press the **∨ (down)** button below the screen five times, until the page **Test** with many buttons appears.
6. Touch **Go Out** (fourth row, fourth button). The **Windows Embedded CE 6.0** desktop appears.

![Six steps from the settings to Windows CE](img/windows-ce-steps.jpg)

*The photos show changed screen colours; yours are dark blue, the layout is the same.*

Do not change anything else in the service menu.

## 4. Install

1. Plug in the stick and double-tap **My Device**. After a few seconds a new folder appears: the stick. Open it, then `AndroidAuto`, and run `NavInstall.exe`. It installs everything in one go: Android Auto, CarPlay and the new screens.
2. The question has to start with "Version 0.8". Answer YES. If the texts are in Polish, the file `ENGLISH.txt` is missing next to `NavInstall.exe`: create an empty one. It must end with `RESULT: OK`. With `RESULT: NOT DONE` stop and read the reason.
3. Remove the stick and restart the radio: hold **EJECT**, then press and turn the **volume knob**; or switch the ignition off and wait a few minutes.

The installer checks the radio and the package first and changes nothing if they do not match. It copies its files, rebuilds the decoder from a file already on the radio, tries whether the programs start, and only then replaces the navigation program `eXpedi_CE.exe`; the original is kept as `eXpedi_CE.orig.exe`. No firmware is written.

`RESULT: PARTLY - WITHOUT CarPlay` means that Android Auto is installed, but the CarPlay program did not start on this radio.

## 5. First run

Press **NAV**. The home screen of the program appears.

![Home screen, sound and settings](img/menu-en.jpg)

**Android:** unlock the phone and connect it with the cable (**unlocked matters**: a locked phone may not connect). When it asks about Android Auto, allow it. The picture appears by itself.

**iPhone:** unlock it and connect it with the cable. Tap **Trust** and enter the passcode, only the first time: the radio remembers up to 4 phones. When it asks about CarPlay, allow it.

Music from the phone is heard while the radio is on the **Bluetooth music** source. The program switches to it when you press play on the phone's picture. Navigation prompts are heard over every source.

| What | How |
|---|---|
| Home screen | **NAV** button, or hold the top-left corner of the picture for 2 seconds |
| Picture of the phone | **MAP** button, or touch the phone's card on the home screen |
| Back to the radio | RADIO, MEDIA etc., or the Radio tile; the phone keeps playing |
| Google Assistant or Siri | voice button on the steering wheel (with a phone on the cable) |
| End the connection | "End" on the phone's card; an Android phone then has to be plugged in again, an iPhone reconnects with MAP |
| What plays and how loud | **Sound** tile |
| Brightness for day, night and rear camera | Settings → **Backlight** |
| Radio clock from the phone | Settings → **Time from the phone** (off by default) |
| Language | Settings → **Jezyk / Language** |
| Frame rate, Windows CE | Settings → **Advanced** |

**Sound.** One source plays, the one started last. A phone on Bluetooth goes silent when the phone on the cable starts to play. **Mix** lets several play at once. One phone can have its picture over the cable and its music over Bluetooth: choose Sound → Bluetooth and plug the phone in again.

**Time from the phone** is for radios that no longer set their clock themselves, e.g. because of a broken GPS. It is off by default and the program leaves the clock alone. The time zone is never changed; if the clock is wrong by whole hours, correct it in the radio's settings.

**Night.** The map of Android Auto turns dark together with the radio's screens. The day/night mode for maps in the phone's Android Auto settings has to be automatic. In the i40 the light sensor decides, not the light switch.

The *Traffic* and *Navigation* buttons in the radio's settings no longer work, because they belonged to the factory navigation. While CarPlay is installed, the radio's own playback from an iPhone over the cable (iPod) does not work either.

## Optional extras

- **Music player and removal of the factory maps:** a separate installer, `AndroidAuto\Dodatki\DodatkiInstall.exe`, see [EXTRAS.en.md](EXTRAS.en.md).
- **Other backgrounds and colours for the radio's own screens:** `AndroidAuto\Skorki`, see [LOOKS.en.md](LOOKS.en.md).

<a id="update"></a>
## Updating from 0.7.x

1. Prepare the stick again with `Przygotuj.bat` of this version.
2. Restart the radio, do not press MAP or NAV, and go to Windows CE (step 3).
3. Run `AndroidAuto\NavInstall.exe`, and if you use the looks, then also `AndroidAuto\Skorki\TloInstall.exe`. Restart the radio.
4. Once Android Auto works, you can uninstall the **AA Relay** app from the phone and stop the head unit server. They are no longer needed.

**Back to 0.7.2**, in case Android Auto does not work with your phone: run `NavRestore.exe` **of version 0.8** (also on the radio: `\Storage Card\HyundaiNav\NavRestore.exe`), restart the radio and install 0.7.2. The older `NavRestore.exe` and `NavInstall.exe` do not recognise the new program: they say so and change nothing. Please tell us in an issue which phone it was.

## If something does not work

- **Disconnects, slow connecting, stuttering picture:** change the USB cable first. It is the most common cause: several users fixed it that way, and one tried five cables of which only one worked well. A phone that charges does not prove that the cable is good, and a cable with a magnetic tip may drop the connection too.
- **"Connect the phone", but it is connected:** unplug it, unlock it and plug it in again. Try another cable; some only charge.
- **A phone with USB debugging turned on** connects only while unlocked. Unlock it before plugging it in, or turn debugging off.
- **"Could not connect":** unplug the phone and plug it in again.
- **No music:** select the Bluetooth music source and check on the **Sound** screen that the slider of this phone is not at 0%. In Spotify also check which device is playing: with the same account on two phones the music may come from the other one. When the iPhone sends nothing but silence, e.g. without internet, the **Sound** screen says so.
- **CarPlay stutters:** keep the picture at 640 under Advanced. The radio's processor decodes the CarPlay picture, so it is slower than Android Auto.
- **"This radio has no Apple chip":** CarPlay will not work on this radio, Android Auto will.
- **The picture is frozen or black:** go to another screen of the radio and back with MAP. If that does not help, restart the radio as in step 4.3.
- **"The package on the stick is damaged":** the radio was not touched. Unpack the ZIP again, run `Przygotuj.bat` and eject the stick before pulling it out.
- **"The certificate files are missing":** the stick was not prepared with `Przygotuj.bat`.
- **`Lisa.exe` is not the one this was tested with:** the radio software does not match and nothing was changed; an official update may help.
- **The decoder was not found:** make the official update and run the installer again.

<a id="reports"></a>
## Reports for an issue

Unplug the phone and put the prepared stick into the running radio for about 15 seconds (after pressing NAV or MAP since the radio was switched on). The reports of Android Auto, CarPlay and the program appear in `AndroidAuto\Raporty`. Attach only files from that folder, and look through them first: among other things they contain the name under which an Android phone introduces itself to the radio. There are no keys, phone numbers or addresses in them. **Do not send the whole `AndroidAuto` folder**, it holds the certificate with its key.

**Radio update later:** it removes this program. If you changed the look, choose **Settings → Look of the screens → Factory** first. Run `NavRestore.exe`, update, then install again from step 3.

## Uninstall

If you changed the look, choose **Settings → Look of the screens → Factory** and restart first (`NavRestore.exe` does not restore graphics).

- **Everything:** in Windows CE run `AndroidAuto\NavRestore.exe` (a copy is in the radio: `\Storage Card\HyundaiNav\NavRestore.exe`) and restart the radio. The original navigation is back.
- **Only CarPlay:** `AndroidAuto\CarPlayUsun.exe`. It also removes the remembered iPhones.

**Before you sell the car** run `CarPlayUsun.exe`. The radio holds the key with which the iPhone trusted this radio (`para.bin`), and anyone who can read the radio's files can read it. On the iPhone you can also clear trusted computers: Settings → General → Transfer or Reset → Reset → Reset Location & Privacy.
