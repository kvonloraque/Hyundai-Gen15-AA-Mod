# Installation, step by step

**Experimental, at your own risk. GEN15 radio with firmware 8.2.5, 8.2.6 or 8.2.7 only. Parked car only.** Read everything first.

You need a Windows PC with internet, a FAT32 USB stick, a USB data cable and a phone with **Android 11 or newer**. Nothing has to be unpacked or decrypted by hand.

## 1. Check the radio

Open the system info screen in the radio's settings. The number is only a hint: the installer does not look at it, it checks the radio's files and changes nothing if they do not match.

- **8.2.6:** tested in a car.
- **8.2.7:** the files the program relies on are the same as in 8.2.6. A user reports it working (2012 i40).
- **8.2.5** (the latest e.g. for the Kia Rio and Sorento): the radio software is the same as in 8.2.6, only the navigation differs, which the program replaces anyway. Users report it working (2011 and 2012 i40).
- **8.2.3:** one user reports it working (2013 i40).
- **Another 8.x version:** you may try, the installer checks the files itself. If it refuses, make the free official update (Navigation Updater, [Hyundai](https://update.hyundai.com/EU/EN/home) / [Kia](https://update.kia.com/EU/EN/home)). It also leaves the file on the radio from which the installer rebuilds the picture decoder.
- **Anything else** (`ST.…`, `VF…`, `…EUR…`): another radio, it will not work.

<a id="certificate"></a>
## 2. Prepare the stick

1. Unpack the whole ZIP from **Releases**, plug in the stick and run `Przygotuj.bat` ("prepare"). It speaks English unless your Windows is in Polish. Windows may warn that the file comes from the internet.
2. Click *Open the project page*. On the page that opens click the **down arrow** above the code on the right (*Download raw file*). The program notices the download by itself.
3. Confirm the stick. It creates the folder `AndroidAuto`; other files stay.

**Why that extra file?** Android Auto only talks to a head unit that presents a certificate issued for car devices; a self-made one is refused (tested). It is not included because it is not ours. Such a pair is part of the public source code of the open-source project [aasdk](https://github.com/f1xpl/aasdk) (`Cryptor.cpp`). Whether you may use it is for you to judge. Your own PEM or DER files work too (*I already have the file*). Never share the finished folder.

## 3. Prepare the phone

1. Install the `PrzekaznikAA` app (the `.apk` file is in the ZIP and on the stick). Google has switched Android Auto off on Android 10 and older.
2. Open the app and press its first button: Android Auto's settings open.
3. Tap **Version** several times to enable developer mode, then menu ⋮ → **Start head unit server**. Repeat this last step after every phone restart.
4. Turn off battery saving for two apps: **AA Relay** (the app you just installed) and **Android Auto**. Otherwise the phone may close them while driving, especially with the screen off. Usually: Settings → Apps → the app → **Battery** → **Unrestricted**. Names differ between phones:
   - **Xiaomi, Redmi, POCO:** also turn on **Autostart** for AA Relay.
   - **Samsung:** make sure the app is not on a sleeping apps list (Settings → Battery → Background usage limits).

<a id="windows-ce"></a>
## 4. Go to Windows CE on the radio

The service menu is the same program in 8.2.6 and 8.2.7, so the way in should be the same. Tested in a car on 8.2.6.

1. Press the **⚙ (SETUP)** button below the screen.
2. Touch the invisible areas at the very bottom of the screen in this order: **right, middle, left, middle, right, right**. The numbers show the order.

   ![Order of the areas at the bottom of the settings screen](img/setup-areas.png)

3. **Testmode Enabled (Engineering)** appears: touch **OK**. If not, leave the settings (e.g. RADIO), open them again and repeat the whole order.
4. Enter the code **654281** and touch **OK**.
5. Touch **System** in the bottom right corner, then press the **∨ (down)** button below the screen five times, until the page **Test** with many buttons appears.
6. Touch **Go Out** (fourth row, fourth button). The **Windows Embedded CE 6.0** desktop appears.

![Six steps from the settings to Windows CE](img/windows-ce-steps.jpg)

*The photos show changed screen colours; yours are dark blue, the layout is the same.*

Do not change anything else in the service menu. After the installation you can reach Windows CE from the program's own menu under MAP.

## 5. Install

1. Plug in the stick and double-tap **My Device**. After a few seconds a new folder appears: the stick. Open it, then `AndroidAuto`, and run `NavInstall.exe`.
2. Answer YES. If it says that `Lisa.exe` is not the one this was tested with (older installers: "NOT a GEN15 radio with firmware 8.2.6"), the radio software does not match and nothing was changed; an official update may help. If the texts are in Polish, the file `ENGLISH.txt` is missing next to `NavInstall.exe`: create an empty one. It must end with `RESULT: OK`. With `RESULT: NOT DONE` stop and read the reason.
3. Remove the stick and restart the radio: hold **EJECT**, then press and turn the **volume knob**; or switch the ignition off and wait a few minutes.

The installer checks the firmware first and changes nothing on another one. It copies its files, rebuilds the decoder from a file already on the radio and replaces the navigation program `eXpedi_CE.exe`; the original is kept as `eXpedi_CE.orig.exe`. No firmware is written. If it reports that the decoder was not found, make the official update and run it again.

## 6. First run

Connect the unlocked phone, press **MAP**, and allow the app to open **always**. If it does not connect, try another USB cable: for one user that was the whole problem. From then on it starts by itself and works in the background without opening a window; only a notification is shown, and tapping it opens the status screen. You can switch the phone's screen off. For music select the **Bluetooth music** source.

Menu: hold the top-left corner of the screen still for 2 seconds. "English" / "Polski" changes the language. "FPS: 30" / "FPS: 60" sets the frames per second; leave it at 30, which is smoother on this radio. "Backlight: std" dims the whole radio screen, all of the radio's own screens included: each press goes to 70, 50, 30, 15% and "max" (100%); after a restart the radio is back to its factory brightness. "Phone time" is for radios that no longer set their clock themselves, e.g. because of a broken GPS: it is off by default and the program leaves the clock alone; when on, the clock is set at every connection with the phone. The time zone is never changed; if the clock is wrong by whole hours, correct it in the radio's settings. "End AA and send reports" ends the session and sends the reports to the phone (`Download/HyundaiRaporty`). If the radio keeps connecting, stop the head unit server on the phone and start it again. The *Traffic* and *Navigation* buttons in the radio's settings no longer work, because they belonged to the factory navigation.

**Optional:** other backgrounds and colours for the radio's own screens, see [LOOKS.en.md](LOOKS.en.md).

**Radio update later:** it removes this program. If you changed the look, choose **Look → Factory** first. Run `NavRestore.exe`, update, then install again from step 4.

**Uninstall:** if you changed the look, choose **Look → Factory** and restart first (`NavRestore.exe` does not restore graphics). Then in Windows CE run `AndroidAuto\NavRestore.exe` (a copy is in the radio: `\Storage Card\HyundaiNav\NavRestore.exe`) and restart the radio.
