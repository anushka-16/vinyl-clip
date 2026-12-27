# Vinyl Clip

A round hair clip that spins the cover of the song playing on your iPhone, or shows your own words, photos and drawings.

![Preview of the clip's screens](clip-preview.gif)

The preview was made by running the clip's drawing code on a Mac. **It has not been tested on the real parts yet.**

## Parts

- 1.28 inch round GC9A01 screen, 240x240
- ESP32-S3 Mini board (ESP32-S3FH4R2)
- 7 female-to-female jumper wires
- USB-C data cable
- Later: 3.7 V 500 mAh protected LiPo battery, TP4056 charger board, slide switch, hair clip

## Build it

Follow [SETUP-GUIDE.md](SETUP-GUIDE.md). The wiring is in [WIRING.png](WIRING.png).

Compiled with the esp32 board package 3.3.0 and these libraries: LovyanGFX 1.3.2, NimBLE-Arduino 2.5.1, ArduinoJson 7.4.3.

## How it works

- The iPhone sends the song name over Bluetooth (Apple Media Service). No iPhone app is needed.
- The clip looks up the cover with Apple's iTunes Search, using the iPhone's Personal Hotspot.
- A page on the clip lets you send text, photos and drawings from the phone.
