# ESP32-S3 pixel-art voice assistant

Firmware for the **Waveshare ESP32-S3-Touch-AMOLED-1.75** (466x466 round AMOLED, 16 MB flash,
8 MB octal PSRAM). A pixel-art avatar (chicken, monkey or bee) lives on the screen, makes noises,
and answers spoken questions through the Gemini API. WiFi and settings are configured from a phone
over Bluetooth, so nothing secret is compiled into the firmware.

## Features
- **Avatars**: 32x32 pixel-art chicken, monkey and bee with idle/blink/listen/think/talk/happy/
  heart-eyes animations, drawn on a black background (AMOLED pixels off). Choice is saved across
  reboots.
- **Sounds**: each avatar has its own synthesized voice (clucks and peeps / hoots and screeches /
  buzzes and zips), generated at runtime, no audio files.
- **Voice agent**: press BOOT, speak for 4 s, the audio is sent to Gemini and the reply is shown
  (the avatar talks while it is displayed).
- **Phone setup over BLE**: passkey pairing (the code is shown on the device screen), WiFi network
  scan and join, Gemini key, avatar choice. Credentials are stored in the device's NVS.
- **Hardware drivers**: CO5300 QSPI display + LVGL 9, AXP2101 power rails, ES7210 mic ADC,
  ES8311 speaker DAC.

## Build and flash
Requires ESP-IDF 6.0 (5.4+ should work).

    . $IDF_PATH/export.sh
    idf.py set-target esp32s3
    idf.py -p <PORT> build flash monitor

No `menuconfig` step is needed. Then pair with the companion Android app, pick a WiFi network
and paste your Gemini API key (get one at aistudio.google.com).

`menuconfig` -> *App Configuration* has optional development defaults for WiFi/API key
(empty by default, leave them empty).

If the board stops entering the bootloader automatically, hold BOOT while replugging USB.

## Layout
| File | Purpose |
|---|---|
| `main/main.c` | Start-up order |
| `main/app_board.c` | I2C bus + AXP2101 power sequence |
| `main/app_display.c` | CO5300 QSPI panel + LVGL |
| `main/app_avatar.c`, `avatar_sprites.h` | Avatar animation (sprites are generated) |
| `main/app_sound.c` | Synthesized chicken, monkey and bee voices |
| `main/app_audio.c` | ES7210 mic capture, ES8311 speaker output |
| `main/app_ai.c` | Record -> Gemini -> show reply |
| `main/app_ble.c`, `app_prov.c` | Secure BLE service and the phone protocol |
| `main/app_wifi.c`, `app_config.c` | WiFi (auto-reconnect) and NVS settings |
| `tools/gen_avatar.py` | Draws the sprites; run it after editing a character |

## Adding or editing an avatar
Edit `tools/gen_avatar.py` (shapes are drawn with a few helpers), then:

    python3 tools/gen_avatar.py --png preview.png    # regenerates main/avatar_sprites.h
    python3 tools/gen_avatar.py --kotlin <path>/AvatarArt.kt   # optional: sprites for the Android picker

Add a matching voice in `main/app_sound.c` if you want it to sound different.

## BLE protocol
Service `5ea10001-0000-4000-8000-00155d000001`; write text commands to characteristic `...0002`,
receive text lines as notifications on `...0003`. All access requires an encrypted,
passkey-authenticated link. Commands are listed in `main/app_prov.h`
(`scan`, `ssid=`, `pass=`, `connect`, `gkey=`, `avatar=`, `love`, `cluck`, `status`, `forget`).

## Security notes
- The Gemini key and WiFi password are stored unencrypted in NVS; anyone with physical access can
  read them over USB. Enable flash encryption + NVS encryption for a finished product.
- The device calls the Gemini API directly. For a product, proxy through your own backend.
