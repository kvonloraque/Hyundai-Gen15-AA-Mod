# How it works

Target: LG-built GEN15 navigation radio, Windows CE 6, MIPS (Au13xx class), 800x480, firmware 8.2.6 (8.2.5 and 8.2.7 are identical in every file this relies on; the installer checks `Lisa.exe`, the drivers check code ranges). It uses a third-party USB host stack (USBware) instead of Microsoft's.

```
Android phone                                    iPhone
   | USB accessory mode, TLS                        | USB: pairing, TLS, iAP2, then network over USB (NCM)
driver  radio/service/HyundaiCapture103.c        driver  radio/carplay/driver/HyundaiCPLink.c
service radio/service/HyundaiDiag103.c           service radio/carplay/app/CarPlay.c
   | shared memory ring                             | shared memory ring
player  radio/player (the radio's decoder)       player  radio/carplay/video (FFmpeg, software)
                     \                              /
                      launcher  radio/launcher  (home screen, sound, settings; NAV and MAP buttons)
```

**Launcher.** The main radio program (Lisa) starts the navigation and talks to it with window messages. The replacement answers the same messages, so the NAV and MAP buttons, reversing camera and calls keep working. The two services are started after the first press of NAV or MAP, never at boot: a fault in them cannot stop the radio from starting. Each service has a small block of shared memory (`navctl.h`) for its state and for wishes of the launcher.

**Drivers.** They call routines of USBware.dll at fixed addresses. Before doing anything they compare checksums of the code ranges they rely on (`rom_hashes.h`, `rom_ranges.h`); any difference means another firmware and they stay passive. They are loaded at run time and gone after a restart. The Android driver recognises a phone by its file transfer interface, not by brand, and leaves Apple devices alone; the CarPlay driver takes only Apple devices.

**Android Auto over the cable, without an app (since 0.8).** On this hardware a USB transfer whose length is not a multiple of four sometimes arrives with one damaged byte, always at the same place. Until 0.7.2 a phone app added checksums and repeated damaged frames. Now the radio speaks to Android Auto directly:

- To the phone every transfer is cut so that its length is a multiple of four; there the fault does not occur.
- From the phone the record is checked as TLS demands. If the check fails and the record covers the vulnerable byte, the 255 other values of that one byte are tried, each with the complete check. Only a record that passes is used.
- For this the radio offers TLS 1.2 cipher suites with AES-CBC and HMAC instead of AES-GCM (`radio/tls/hy_tls.c`, `HY_KABEL`). Nothing is accepted without its full authentication code. A record that no value repairs ends the session.

As in other open-source receivers, the radio does not verify the phone's certificate; it presents the user's head unit certificate.

**CarPlay.** The radio pairs with the iPhone as a computer does (the "Trust" question), starts the CarPlay service, identifies itself over iAP2 and lets the Apple authentication chip that is built into the radio sign the phone's challenge. Then the session runs over a network inside the USB cable: a small TCP/IP stack, an AirPlay receiver (`radio/carplay/tls/cp_air.c`), encrypted picture, sound and touch. The pairing key is made on the radio, stays in `\Storage Card\HyundaiCP\para.bin` and never goes into reports.

**Video.** Android Auto sends H.264 Main, which the radio's own decoder shows. It freezes on streams marked level 3.1, so the level byte in the SPS is rewritten to 3.0. iPhones send H.264 High, which this decoder can not decode. CarPlay is therefore decoded in software by a trimmed FFmpeg whose macroblock loop is split in two passes, so that it fits the 16 KB instruction cache (`radio/carplay/video/ff_radio.py`). The radio asks for at most 15 frames per second and a picture 640 pixels wide; the graphics unit converts the colours and enlarges it.

**Sound.** Wave device 0 is heard on the Bluetooth music source. Device 1 is the navigation voice, which the audio controller mixes over any source. The launcher keeps one source playing at a time: it silences the Bluetooth player of the radio with the message its own phone program uses, and tells the services to be silent. Music of Android Auto waits in a buffer of about 0.8 s, of which the wave driver gets the next half second; so late data are not heard, while volume, the step back behind the voice and a change of the source still act quickly (`radio/service/audio103.c`, tested by `test_audio.py`).

**Day and night.** The radio tells the navigation when its screens change to night. The launcher passes that on; the service sends it to the phone as a sensor event, and the map changes its colours.

**Clock.** Only when turned on in the settings: the time comes from the TLS handshake (Android) or from the pairing service (iPhone).

**Logs.** `nav_log.txt` and the session reports stay on the radio's card. They are copied to `AndroidAuto\Raporty` on a prepared USB stick that is put into the running radio, and nowhere else.
