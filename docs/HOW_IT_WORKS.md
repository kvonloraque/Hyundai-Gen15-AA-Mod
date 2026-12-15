# How it works

Target: LG-built GEN15 navigation radio, Windows CE 6, MIPS (Au13xx class), 800x480, firmware 8.2.6 (8.2.5 and 8.2.7 are identical in every file this relies on; the installer checks `Lisa.exe`, the driver 91 code ranges). It uses a third-party USB host stack (USBware) instead of Microsoft's.

```
Android Auto (phone)
   | TCP 127.0.0.1:5277   head unit server of Android Auto's developer mode
relay app (phone/)
   | USB accessory mode, HLNK framing: CRC32 + retransmission
driver (radio/service/HyundaiCapture103.c)      loaded at run time, gone after a restart
service (radio/service/HyundaiDiag103.c)        TLS, Android Auto protocol, sound, microphone, touch
   | shared memory ring
player (radio/player)                           DirectShow graph with the radio's own H.264 decoder
launcher (radio/launcher)                       takes the place of the navigation program
```

**Launcher.** The main radio program (Lisa) starts the navigation and talks to it with window messages. The replacement answers the same messages, so the MAP button, reversing camera and calls keep working. The Android Auto service is started by the first MAP press, never at boot: a fault in it cannot stop the radio from starting.

**Driver.** It calls routines of USBware.dll at fixed addresses. Before doing anything it compares checksums of 91 code ranges (`rom_hashes.h`); any difference means another firmware and it stays passive. A phone is recognised by its file transfer interface, not by brand. Apple devices, memory sticks and everything else are left alone.

**HLNK.** On this hardware a USB transfer whose length is not a multiple of four sometimes arrives with one damaged byte. All frames are therefore word-aligned, checked with CRC32 and repeated if damaged. The TLS stream passes through unchanged and is fully verified (AES-GCM tags) by both ends.

**TLS.** Mbed TLS, built for MIPS/CE. The radio presents the user's head unit certificate. As in other open-source receivers, the radio does not verify the phone's certificate.

**Video.** The decoder freezes on streams marked level 3.1, so the level byte in the SPS is rewritten to 3.0. Only Baseline and Main profiles work; CarPlay adapters send High, which this decoder does not decode.

**Speed.** Before this was optimised the link carried about 310-340 KB/s in the car, and the picture can ask for more than that when most of the screen changes. The radio therefore asks the phone for 30 frames per second, acknowledges HLNK frames in groups, and runs the service above normal priority unless the player falls behind. Every session report ends with a table of where the time went.

**Sound.** Wave device 0 is heard on the Bluetooth music source. Device 1 is the navigation voice, which the audio controller mixes over any source.

**Logs.** `nav_log.txt` and the session reports stay on the radio's card and are sent to the phone only when the user ends the session from the menu.
