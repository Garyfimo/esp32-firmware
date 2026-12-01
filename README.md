# ESP32-S3 pixel-art voice assistant

Firmware for the **Waveshare ESP32-S3-Touch-AMOLED-1.75** (466x466 round AMOLED, 16 MB flash,
8 MB octal PSRAM). A pixel-art avatar (chicken, monkey or bee) lives on the screen, makes noises,
shows expressions, and answers spoken questions through the Gemini API. WiFi and settings are
configured from a phone over Bluetooth, so nothing secret is compiled into the firmware.

Companion Android app: **[espe32-assistant-android](https://github.com/Garyfimo/espe32-assistant-android)**

## Features
- **Avatars**: 32x32 pixel-art chicken, monkey and bee, drawn on a black background (AMOLED pixels
  off). The choice is saved across reboots.
- **Expressions**: idle (random blinking), listening, thinking (growing thought bubbles), talking,
  happy, **smile**, **cry** (falling tears), **love** (heart eyes). The app can trigger smile, cry,
  love, listen and speak at any time. Hearts only ever appear when you ask for love; they are never
  shown automatically.
- **Sounds**: each avatar has its own synthesized voice (clucks and peeps / hoots and screeches /
  buzzes and zips), including a smile sound and a sad cry. Generated at runtime, no audio files.
- **Voice agent**: press **BOOT**, speak for 4 s, the audio is sent to Gemini and the reply is shown
  while the avatar talks.
- **Phone setup over BLE**: passkey pairing (the code is shown on the device screen), WiFi network
  scan and join, Gemini key, avatar and expression control. Settings are stored in the device's NVS
  and reused on every boot (the device reconnects to WiFi by itself).
- **Gemini model fallback**: tries `gemini-flash-latest`, then `gemini-2.5-flash`, and remembers
  whichever works (a 404 means the model name no longer exists). Google's error text is shown on
  screen when a request fails.
- **Hardware drivers**: CO5300 QSPI display + LVGL 9, AXP2101 power rails, ES7210 mic ADC,
  ES8311 speaker DAC, NimBLE.

## Build and flash
Built and tested with ESP-IDF 6.0.3.

    . $IDF_PATH/export.sh
    idf.py set-target esp32s3
    idf.py -p <PORT> build flash monitor

Managed components (LVGL, esp_lvgl_port, esp_lcd_co5300, esp_codec_dev, cJSON) are downloaded on the
first build. No `menuconfig` step is needed. Then pair with the Android app, pick a WiFi network and
paste your Gemini API key (get one at aistudio.google.com).

`menuconfig` -> *App Configuration* has optional development defaults for WiFi/API key/model (empty
by default; leave them empty).

**After editing `sdkconfig.defaults`** delete `sdkconfig` and run `idf.py set-target esp32s3` again;
otherwise old values are kept.

## Using it
1. Power the board. It advertises over BLE and shows "Open the app to set up WiFi".
2. In the app, pick the device, type the 6-digit code shown on the board, choose a WiFi network,
   enter the password and save your Gemini key.
3. Press **BOOT** and ask something. Change avatar or trigger expressions from the app's Home screen.

## Troubleshooting
| Symptom | Cause / fix |
|---|---|
| Flashing: "No serial data received" | Hold **BOOT** while replugging USB, then flash. The port name can change after a replug (e.g. `usbmodem101` -> `usbmodem2101`). |
| "Can't reach Google (ESP_ERR_HTTP_CONNECT)" | TLS needs memory; this firmware keeps mbedTLS in PSRAM. Check the monitor for the real error. |
| "Can't get the time" | The clock is set over NTP after WiFi connects (needed to verify certificates). Check the internet connection. |
| "Gemini error 404" | The model name no longer exists. Set one with the `model=` command, or let the fallback find a working one. |
| "Gemini error 400/403" | Check the API key and its restrictions in Google AI Studio. |
| App says pairing failed | Remove the device in Android's Bluetooth settings and pair again. |

## Layout
| File | Purpose |
|---|---|
| `main/main.c` | Start-up order |
| `main/app_board.c` | I2C bus + AXP2101 power sequence |
| `main/app_display.c` | CO5300 QSPI panel + LVGL |
| `main/app_avatar.c`, `avatar_sprites.h` | Avatar animation and expressions (sprites are generated) |
| `main/app_sound.c` | Synthesized chicken, monkey and bee voices |
| `main/app_audio.c` | ES7210 mic capture, ES8311 speaker output |
| `main/app_ai.c` | Record -> Gemini -> show reply |
| `main/app_ble.c`, `app_prov.c` | Secure BLE service and the phone protocol |
| `main/app_wifi.c`, `app_config.c` | WiFi (auto-reconnect, NTP) and NVS settings |
| `tools/gen_avatar.py` | Draws the sprites; run it after editing a character |

## Adding or editing an avatar
Edit `tools/gen_avatar.py` (shapes are drawn with a few helpers; each avatar needs a base shape, an
eyes function and a mouth function that handle the expressions), then:

    python3 tools/gen_avatar.py --png preview.png                # regenerates main/avatar_sprites.h
    python3 tools/gen_avatar.py --kotlin <path>/AvatarArt.kt     # sprites for the Android app

Then add the avatar to `enum { AVATAR_ID_... }` in `main/app_avatar.h`, add a voice in
`main/app_sound.c`, and finish the app side (launcher icon, manifest alias, see the app's README).
Use a colour other than near-black for thin details: black is invisible on the AMOLED.

## BLE protocol
Service `5ea10001-0000-4000-8000-00155d000001`; write text commands to characteristic `...0002`,
receive text lines as notifications on `...0003`. All access requires an encrypted,
passkey-authenticated link.

| Command | Effect |
|---|---|
| `scan` | Lists nearby WiFi networks as `ap:<rssi>:<ssid>` notifications, then `wifi:scan_done` |
| `ssid=<name>`, `pass=<password>`, `connect` | Save and join a network |
| `gkey=<key>` | Store the Gemini API key |
| `model=<name>` | Gemini model to try first |
| `avatar=<chicken\|monkey\|bee>` | Switch avatar; replies `avatar:<id>` |
| `expr=<smile\|cry\|love\|listen\|speak\|idle>` | Show an expression for a few seconds with its sound |
| `love`, `cluck` | Older shortcuts for `expr=love` / a talking moment |
| `status` | Replies `wifi:...`, `key:set\|missing`, `avatar:<id>` |
| `forget` | Erase saved WiFi credentials |
| `ping` | Replies `pong` |

Notifications: `wifi:unconfigured`, `wifi:connecting`, `wifi:connected:<ip>`, `wifi:failed`,
`wifi:disconnected`, `wifi:scanning`, `ap:...`, `wifi:scan_done`, `wifi:forgot`, `key:...`,
`avatar:...`. The full list lives in `main/app_prov.h`.

## Memory notes
Internal RAM is tight with WiFi + BLE + LVGL + audio running together. The configuration in
`sdkconfig.defaults` puts mbedTLS, the LVGL heap, NimBLE and WiFi/LWIP buffers in PSRAM, trims the
WiFi buffers and uses a single LVGL draw buffer. That keeps ~120 KB of internal RAM free (the
status line in the monitor prints `heap=`). Without it, TLS connections to Google fail.

## Security notes
- The Gemini key and WiFi password are stored unencrypted in NVS; anyone with physical access can
  read them over USB. Enable flash encryption + NVS encryption for a finished product.
- The device calls the Gemini API directly. For a product, proxy through your own backend.
