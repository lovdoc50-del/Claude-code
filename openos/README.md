# openOS for the Cheap Yellow Display

A small operating system for ESP32 yellow displays (CYD) with a 240 x 320 touchscreen: Calculator, Clock, Files, Terminal, Notes, Paint and Settings.

**It has not been tested on a real board yet.** It has been run in a simulator and on an emulated chip.

## Boards

| Board | Touch |
|---|---|
| Freenove FNK0114A (2.4 inch), FNK0114B and FNK0114F (2.8 inch) | Stylus |
| ESP32-2432S028R (2.8 inch) | Stylus |
| ESP32-2432S028C (2.8 inch) | Finger, least certain |

Not supported: ESP32-S3 boards, and 3.2 inch or larger screens.

## Install

1. Download `index.html` and open it in Chrome or Edge on a computer. It works without internet.
2. Plug the board in with a USB cable that carries data.
3. Press **Choose device and install**, pick the new port and press Connect. It takes about two minutes and erases what was on the board.

If no port shows up, the computer needs the CH340 USB driver. If the board does not answer, hold BOOT, press and let go of RST, let go of BOOT, and try again.

From a command line instead: `python -m esptool write-flash 0x0 firmware/openOS-cyd.bin`

## First start

Tap each corner arrow with the stylus, then check that the colours look right. To do this again later, open Settings > Screen setup, or hold BOOT for 3 seconds.
Settings also has Wi-Fi (2.4 GHz only), which sets the clock. Type `help` in Terminal.

Your Wi-Fi password is saved on the board without encryption. Erase the board before you give it away.

## Build it yourself

With PlatformIO: `cd source && pio run -t upload`.

Includes esptool-js (Espressif, Apache License 2.0), LovyanGFX (FreeBSD License) and the Geist font (SIL Open Font License 1.1).
