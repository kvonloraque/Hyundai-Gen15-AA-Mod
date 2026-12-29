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

- Unlike Android Auto itself, **this add-on changes graphics files in the radio's storage**. Before the first change it saves a copy of the originals on the radio and verifies it.
- Experimental, at your own risk. The looks and restoring the originals ("Factory") were tested **in one car**. Recovery after a power cut during writing was tested on a computer only.
- It only works with the graphics of system versions 8.2.6 and 8.2.7; with others it refuses and changes nothing.
- For now it changes the radio screens **only in Hyundais** (7" screen radio). A Kia radio uses other graphics, so only the background of the Android Auto menu changes and the radio's files stay untouched.
- The reversing camera lines are not changed.
- Do it parked, preferably with the engine running, so that the power does not drop.

## Installation

The normal installation must work first ([INSTALL.en.md](INSTALL.en.md)). The files are already on the stick made by `Przygotuj.bat`, in `AndroidAuto\Skorki`.

1. Go to Windows CE: **MAP** → hold the top-left corner for 2 seconds → "Windows CE (go out)".
2. Open the stick (**My Device** → the stick's folder), then `AndroidAuto`, then `Skorki`.
3. Run `TloInstall.exe` and answer YES. It must end with `RESULT: OK`.
4. Remove the stick and restart the radio: hold **EJECT**, then press and turn the **volume knob**.

Nothing looks different yet; the menu under MAP only gets a new button, **Look**.

## Changing the look

1. **MAP** → hold the top-left corner for 2 seconds → **Look**.
2. Choose a look and confirm.
3. The radio's screens close and the progress appears. **Do not switch off the ignition until you see "Done".** It takes up to a minute, longer the first time because the originals are copied.
4. Restart the radio. The new look is there from the first screen.

![The program's menu and the choice of the look](img/menu-en.jpg)

![The menu in the car, in Polish and English](img/menu-car.jpg)

*The program's own menu takes the colours of the chosen look as well. The "Polski" button changes the language.*

## Back to the original

Choose **Factory** in the same menu and restart the radio.

**Do this before uninstalling the whole program.** `NavRestore.exe` restores the navigation, not the graphics. An official radio update also brings the original graphics back.

## If something goes wrong

- **"The files of the radio are unchanged":** Take a photo of the screen with the error number and restart the radio.
- **The writing was interrupted** (e.g. power lost): open **Look** again and choose a look or Factory; the program repairs the files.
- **`TloInstall.exe` asks for `NavInstall.exe` first:** the normal installation is missing or a radio update removed it.
- **The Look button is gone:** running `NavInstall.exe` again installs the menu without it. Run `TloInstall.exe` once more.
