# Looks for the radio's own screens (optional)

Changes the backgrounds and colours of the **factory screens**: FM, media, phone, settings and climate. Android Auto works the same with or without it, so you can skip this step.

![Preview of four looks](img/looks-preview.jpg)

*An illustration. On the radio the factory layout and texts stay.*

"Christmas" in the car:

![The Christmas look on an i40 radio](img/look-christmas-car.jpg)

*The light and black specks in the photo are a fault of an earlier version. The fix is in the package but has not been checked in a car yet.*

| Name in the menu | Description | Tested in a car |
|---|---|---|
| Zorza, fabryczne przyciski | aurora background, original blue buttons | no |
| Zorza | aurora, turquoise buttons | yes |
| Grafit | dark graphite with orange accents | no |
| Swieta | Christmas: red, lights and trees | yes |
| Terminal | green screen of an old computer, flat buttons | no |
| Fabryczny | restores the factory graphics | **no** (computer tests only) |

## ⚠️ Before you start

- Unlike Android Auto itself, **this add-on changes graphics files in the radio's storage**. Before the first change it saves a copy of the originals on the radio and verifies it.
- Experimental, at your own risk. **Restoring the originals ("Fabryczny") has not been tried in a car yet.** On a computer they came back byte for byte, also after simulated power cuts during writing.
- It only works with the graphics of firmware 8.2.6 and 8.2.7; with others it refuses and changes nothing.
- The reversing camera lines are not changed.
- Do it parked, preferably with the engine running, so that the power does not drop.

## Installation

The normal installation must work first ([INSTALL.en.md](INSTALL.en.md)). The files are already on the stick made by `Przygotuj.bat`, in `AndroidAuto\Skorki`.

1. Go to Windows CE: **MAP** → hold the top-left corner for 2 seconds → "Windows CE (go out)".
2. Open the stick (**My Device** → the stick's folder), then `AndroidAuto`, then `Skorki`.
3. Run `TloInstall.exe` and answer YES (*TAK*). It must end with `RESULT: OK`.
4. Remove the stick and restart the radio: hold **EJECT**, then press and turn the **volume knob**.

Nothing looks different yet; the menu under MAP only gets a new button, **Tlo** (background).

## Changing the look

1. **MAP** → hold the top-left corner for 2 seconds → **Tlo**.
2. Choose a look and confirm.
3. The radio's screens close and the progress appears. **Do not switch off the ignition until you see "Gotowe" (done).** It takes up to a minute, longer the first time because the originals are copied.
4. Restart the radio. The new look is there from the first screen.

![The program's menu and the choice of the look](img/menu.jpg)

*The program's own menu takes the colours of the chosen look as well.*

## Back to the original

Choose **Fabryczny** in the same menu and restart the radio.

**Do this before uninstalling the whole program.** `NavRestore.exe` restores the navigation, not the graphics. An official radio update also brings the original graphics back.

## If something goes wrong

- **"Pliki radia sa nienaruszone":** nothing was changed. Take a photo of the screen with the error number and restart the radio.
- **The writing was interrupted** (e.g. power lost): open **Tlo** again and choose a look or Fabryczny; the program repairs the files.
- **`TloInstall.exe` asks for `NavInstall.exe` first:** the normal installation is missing or a radio update removed it.
- **The Tlo button is gone:** running `NavInstall.exe` again installs the menu without it. Run `TloInstall.exe` once more.
