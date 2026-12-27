# Vinyl Clip setup guide

Do these in order. Don't move on until the "You should see" line is true. No battery until step 7.

You don't need any tools. A repair shop does the soldering once, and everything else is pushing wires on, tape and your Mac.

## 1. What you ordered

- Round screen, 1.28 inch, GC9A01
- Tiny ESP32-S3 board (ESP32-S3FH4R2)
- Jumper wires, female to female
- USB-C to USB-C data cable
- TP4056 charger boards (for later)

## 2. Test the tiny board on its own

Before paying anyone to solder it, plug the board into the Mac and ask Claude to load the code onto it. If that works, the board is good.

To do it yourself in the Arduino app, open `VinylClip/VinylClip.ino` and choose:

| Tools menu | Choose |
|---|---|
| Board > esp32 | Waveshare ESP32-S3-Zero |
| PSRAM | Enabled |
| Partition Scheme | Huge APP (3MB No OTA/1MB SPIFFS) |
| USB CDC On Boot | Enabled |
| Port | the one that appears when you plug the board in |

Then click the arrow (Upload). If no port appears, hold the button marked **B** while plugging the board in.

**You should see:** "Done uploading". The screen isn't connected yet, so nothing lights up there. "Vinyl Clip" appears in the iPhone's Wi-Fi list.

## 3. The repair shop

Take the tiny board, the screen, 7 jumper wires and `WIRING.png`. Ask the price first. Say:

> "Please cut one end off these 7 wires and solder them into these holes on the small board. The other end stays as it is, because it pushes onto the screen."

| Screen pin | Hole on the tiny board |
|---|---|
| VCC | 3V3 (**not 5V**) |
| GND | GND |
| SCL | 1 |
| SDA | 2 |
| DC | 4 |
| CS | 5 |
| RST | 6 |

Hole 3 stays empty. Go by the names printed on the parts, not by their position.

## 4. Push the wires onto the screen

1. Unplug everything.
2. Push each wire onto the screen pin in the table above.
3. Check VCC and GND twice. Swapping those two can damage the screen.
4. Plug the board into the Mac.

**You should see:** a white screen with a QR code. A red screen means PSRAM wasn't set to Enabled in step 2. A dark screen usually means a loose or swapped wire. If the colours look wrong, tell Claude; it's a one-word change.

## 5. Send your first message

1. Scan the QR code with the iPhone camera and join "Vinyl Clip". Stay on it if the phone says there is no internet.
2. The screen changes to a second QR code. Scan it, or open `http://192.168.4.1` in Safari.
3. Type a message and tap **Send to clip**.

**You should see:** your message on the round screen. It stays after a restart.

## 6. Connect Apple Music

1. iPhone Settings > Bluetooth. Tap **Vinyl Clip**, then **Pair**. Play a song.
2. **You should see:** a plain turning record with the song name.
3. On the clip's page, scroll to **iPhone hotspot**. Enter your iPhone's name exactly as in Settings > General > About, and the password from Settings > Personal Hotspot. Tap **Save and restart clip**.
4. In Settings > Personal Hotspot, turn on **Allow Others to Join** and **Maximize Compatibility**. Keep that screen open for about a minute.
5. **You should see:** the cover appear and spin. This uses a little mobile data. The last 20 covers are kept on the clip.

If Vinyl Clip isn't in the Bluetooth list, install the free app "nRF Connect for Mobile", scan, and connect to it from there. The pairing question then appears.

## 7. Battery and hair clip (last)

Only after steps 1 to 6 work. Buy a 3.7 V 500 mAh LiPo battery **with protection** (503035 or 502535) and a mini slide switch. Go back to the shop with one charger board and ask for:

1. Change the charging resistor from **1.2k to 4.7k**. It's marked "122", and is usually R3. This slows charging to about 250 mA, which suits a small battery.
2. Battery red to **B+**, battery black to **B-**.
3. **OUT+** through the switch to the **5V** hole. **OUT-** to the **GND** hole.
4. Cover all bare metal with insulating tape.

Then stack it with thin double-sided foam tape (screen, tiny board, battery) and fix it to a flat hair clip.

**Battery rules**

- Switch it **off** before plugging the tiny board into the Mac.
- Take the clip out of your hair and switch it off to charge. Charge through the charger board's USB-C port, not the tiny board's. Don't leave it unattended.
- Never bend, squash, glue or poke the battery. Stop using it if it gets hot, puffy or smells.

## Everyday use

| Do this | What happens |
|---|---|
| Press **B** | Shows the song name |
| Hold **B** for 3 seconds | Opens setup (QR code). Hold again to leave |
| Open `http://vinylclip.local` | Control page, while the clip is on your hotspot |
| Pause the music | The record stops, then your design returns after 30 seconds |

The other button, **R**, just restarts the clip.

## Known limits

- This screen has no brightness control.
- Remixes, rare songs and your own uploads may show no cover.
- Song names in Hindi and other Indian scripts aren't drawn on the clip, but their covers still work. Your own messages can use any script.
- The iPhone sometimes hides its hotspot. Reopen the Personal Hotspot screen to wake it.
