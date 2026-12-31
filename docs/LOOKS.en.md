# Looks for the radio's own screens (optional)

Changes the backgrounds and colours of the **factory screens**: FM, media, phone, settings and climate. Android Auto works the same with or without it, so you can skip this step.

![Preview of five looks](img/looks-preview.jpg)

*An illustration. On the radio the factory layout and texts stay.*

Photos from the car: Sunset (first two), Aurora, Graphite, Christmas and Terminal:

![The five looks on an i40 radio](img/looks-car.jpg)

| Name in the menu | Description | Tested in a car |
|---|---|---|
| Sunset | purple sky, mountains, orange accents | yes |
| Aurora | aurora, turquoise buttons | yes |
| Graphite | dark graphite with orange accents | yes |
| Christmas | red, lights and trees | yes |
| Terminal | green screen of an old computer, flat buttons | yes |
| Factory | restores the factory graphics | yes |

## ⚠️ Before you start

- Unlike Android Auto itself, **this add-on changes graphics files in the radio's storage**. So it first makes a full copy of the original from your own radio and verifies its checksum. Without a good copy it does not change the look.
- Experimental, at your own risk. The looks and restoring the originals ("Factory") were tested **in one car**. Recovery after a power cut during writing was tested on a computer only.
- It only works with the graphics of firmware 8.2.6 and 8.2.7; with others it refuses and changes nothing.
- For now it changes the radio screens **only in Hyundais** (7" screen radio). A Kia radio uses other graphics, so only the background of the Android Auto menu changes and the radio's files stay untouched.
- The reversing camera lines are not changed.
- Do it parked, preferably with the engine running, so that the power does not drop.

## Installation

The normal installation must work first ([INSTALL.en.md](INSTALL.en.md)). The files are already on the stick made by `Przygotuj.bat`, in `AndroidAuto\Skorki`.

1. Go to Windows CE: **NAV** → **Settings** → **Advanced** → **Windows CE (Go Out)**.
2. Open the stick (**My Device** → the stick's folder), then `AndroidAuto`, then `Skorki`.
3. Run `TloInstall.exe` and answer YES. The program saves a full copy of the original graphics (about 26 MB) on the radio and on the stick, which can take a few minutes. It must end with `RESULT: OK`.
   The copy on the stick is the folder `KopiaGrafikRadia` in its root. **Keep it**, best on a computer too, but do not share it: these are files of the radio's manufacturer.
4. Remove the stick and restart the radio: hold **EJECT**, then press and turn the **volume knob**.

Nothing looks different yet; the settings only get a new card, **Look of the screens**.

## Changing the look

1. **NAV** → **Settings** → **Look of the screens**.
2. Choose a look and confirm.
3. The radio's screens close and the progress appears. **Do not switch off the ignition until you see "Done".** It takes up to a minute, longer the first time.
4. Restart the radio. The new look is there from the first screen.

![Screens of the program in the colours of a look, and the choice of the look](img/menu-looks.jpg)

*The program's own screens take the colours of the chosen look as well.*

## Back to the original

Choose **Factory** on the same screen and restart the radio. If a graphics file is damaged or missing, the program restores all of it from the full copy.

**Do this before uninstalling the whole program.** `NavRestore.exe` restores the navigation, not the graphics. An official radio update also brings the original graphics back.

## If something goes wrong

- **"The files of the radio are unchanged":** take a photo of the screen with the error number and restart the radio.
- **The writing was interrupted** (e.g. power lost): open **Look of the screens** again and choose a look or Factory; the program repairs the files.
- **`TloInstall.exe` asks for `NavInstall.exe` first:** the normal installation is missing or a radio update removed it.
- **It asks for Factory first:** the graphics are damaged, but there is a good copy on the radio. Choose Factory, restart the radio, then choose the look.
- **No room for the copy:** the radio has less than 26 MB free. The look does not change.
- **The report of `TloInstall.exe` shows `code 18`:** the graphics on the radio are not the originals and there is no copy of them. If you have the folder `KopiaGrafikRadia`, copy it to the root of the stick and run `TloInstall.exe` again. Without it, an official radio update helps.
- **There is no Look of the screens card in the settings:** run `TloInstall.exe` once more.
