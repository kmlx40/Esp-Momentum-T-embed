# Esp-Momentum-T-embed (Custom Dual Boot Fork)

Custom merged **Momentum Firmware ESP32-S3** build (`tembed_momentum_kmlx_v2.0.1`) for **LilyGo T-Embed CC1101 / CC1101 Plus**, combining the **Bruce 1.17 Dual Boot** partition layout (`ota_0` / `ota_1`) from [Filip1x3/Momentum-Firmware-ESP32-Port](https://github.com/Filip1x3/Momentum-Firmware-ESP32-Port) with applications and features from [ElicoftZ/Momuntum_Flipper_For_T_Embed](https://github.com/ElicoftZ/Momuntum_Flipper_For_T_Embed).

> **License:** Licensed under **GNU General Public License v3.0 (GPL-3.0)** — see [LICENSE](LICENSE) and [licenses/Momentum-Firmware-GPL-3.0.txt](licenses/Momentum-Firmware-GPL-3.0.txt).

## Features & Menu Layout

- **Main Menu Organization:**
  - Core radio & hardware tools: `Sub-GHz`, `125 kHz RFID`, `NFC`, `Infrared`, `NRF 2.4GHz`, `WiFi`, `Bluetooth`, `Wardriving`, `Bad KB`, `U2F`
  - **Bottom order:** `Dual Boot` → `Apps` → `Settings`
- **Integrated Hubs:**
  - **WiFi** (`A_Wifi_14`): Includes **Marauder** directly inside the WiFi menu alongside Scanner, Connect, Handshake Capture, Deauth, Smart Deauth, Sniffer, SSID Spam, Evil Portal, Web-FS, and Mesh Clients.
  - **Bluetooth** (`A_Bluetooth_14`): Includes **BLE Detector** directly inside the Bluetooth menu alongside Spam, Walk, Auto Walk, Tracker, Airoha RACE, and Bluetooth On/Off.
  - **Apps**: Includes **Clock**, **Macro Pad** (USB/BLE HID), **Power Profiler**, **Geometry Dash**, and the **SD Card Apps (`.fap` / `.js`)** browser.
  - **Settings**: Includes **Momentum** settings directly inside Settings (`Momentum → Interface → General → Desktop Anim` to switch between **Swirl** and **Flipper**, and **About** points to `github.com/kmlx40/Esp-Momentum-T-embed`).
- **Stock Boot Splash & Embedded Desktop Swirl:** Preserves the original Momentum boot logo (`MNTN`) in your chosen LCD color, while the post-boot and Back-button desktop shows the embedded 17-frame **Swirl** animation (or built-in **Flipper** when selected in settings, even without SD `dolphin/` files).
- **Wardriving + UART NMEA GPS:** Supports Wi-Fi, BLE (Bluedroid GAP), and Sub-GHz wardriving, FindMy tracker tagging/emulation, offline `apdb.bin` geolocation, and non-blocking external UART NMEA GPS (`GPIO43 TX / GPIO44 RX`, `9600 baud`).
- **Dual Boot (`ota_0` ↔ `ota_1`):** Accessible from both **Control Centre** and the **Main Menu (`Dual Boot`)**, switching between Momentum and companion **Bruce 1.17**.

## Build (ESP-IDF v5.4.1)

```powershell
idf.py -B build_dualboot `
  -D SDKCONFIG=build_dualboot/sdkconfig `
  -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.esp32s3;sdkconfig.dualboot.defaults" `
  -D IDF_TARGET=esp32s3 `
  -D FLIPPER_BOARD=lilygo_t_embed_cc1101 `
  -D MOMENTUM_DUALBOOT=ON build
```

Output firmware image: `build_dualboot/tembed_momentum_kmlx_v2.0.1.bin` (flash to `0x10000` on Dual Boot partition layout without overwriting Bruce at `0x600000`).

## Credits

- [Filip1x3/Momentum-Firmware-ESP32-Port](https://github.com/Filip1x3/Momentum-Firmware-ESP32-Port)
- [ElicoftZ/Momuntum_Flipper_For_T_Embed](https://github.com/ElicoftZ/Momuntum_Flipper_For_T_Embed)
- [Sor3nt/Flipper-Zero-ESP32-Port](https://github.com/Sor3nt/Flipper-Zero-ESP32-Port)
- [Next-Flip/Momentum-Firmware](https://github.com/Next-Flip/Momentum-Firmware)
- [BruceDevices/Bruce](https://github.com/BruceDevices/Bruce)
- [Flipper Devices](https://github.com/flipperdevices/flipperzero-firmware) (GPL-3.0)

### AI WAS USED MOST OF THIS PROGRESS
