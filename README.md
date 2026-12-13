# Esp-Momentum-T-embed (Custom Dual Boot Fork)

Custom merged **Momentum Firmware ESP32-S3** build (`tembed_momentum_kmlx_v2.1.0`) for **LilyGo T-Embed CC1101 / CC1101 Plus**, combining the **Bruce 1.17 Dual Boot** partition layout (`ota_0` / `ota_1`) from [Filip1x3/Momentum-Firmware-ESP32-Port](https://github.com/Filip1x3/Momentum-Firmware-ESP32-Port) with applications and features from [ElicoftZ/Momuntum_Flipper_For_T_Embed](https://github.com/ElicoftZ/Momuntum_Flipper_For_T_Embed).

> **License:** Licensed under **GNU General Public License v3.0 (GPL-3.0)** — see [LICENSE](LICENSE) and [licenses/Momentum-Firmware-GPL-3.0.txt](licenses/Momentum-Firmware-GPL-3.0.txt).

## Features & Menu Layout

- **Main Menu Organization:**
  - **Top order:** `WiFi`, `Bluetooth`, `Sub-GHz`, `125 kHz RFID`, `NFC`, `Infrared`, `NRF 2.4GHz`, `Wardriving`, `Bad KB`, `U2F`
  - **Bottom order:** `Dual Boot` → `Apps` → `Settings`
- **Integrated Hubs:**
  - **WiFi** (`A_Wifi_14`): Includes **Marauder** directly inside the WiFi menu alongside Scanner, Connect, Handshake Capture, Deauth, Smart Deauth, Sniffer, SSID Spam, Evil Portal, Web-FS, and Mesh Clients.
  - **Bluetooth** (`A_Bluetooth_14`): Includes **BLE Detector** directly inside the Bluetooth menu alongside Spam, Walk, Auto Walk, Tracker, Airoha RACE, and Bluetooth On/Off.
  - **Apps**: Includes **Clock**, **Macro Pad** (USB/BLE HID), **Power Profiler**, **Geometry Dash**, and the **SD Card Apps (`.fap` / `.js`)** browser.
  - **Settings**: Includes **Momentum** settings directly inside Settings (`Momentum → Interface → General → Desktop Anim` to switch between **Swirl** and **Flipper**, and **About** points to `github.com/kmlx40/Esp-Momentum-T-embed`).
- **Stock Boot Splash & Embedded Desktop Swirl:** Preserves the original Momentum boot logo (`MNTN`) in your chosen LCD color, while the post-boot and Back-button desktop shows the embedded 17-frame **Swirl** animation (or built-in **Flipper** when selected in settings, even without SD `dolphin/` files).
- **Wardriving + UART NMEA GPS:** Supports Wi-Fi, BLE (Bluedroid GAP), and Sub-GHz wardriving, FindMy tracker tagging/emulation, offline `apdb.bin` geolocation, and non-blocking external UART NMEA GPS (`GPIO43 TX / GPIO44 RX`, `9600 baud`).
- **Dual Boot (`ota_0` ↔ `ota_1`) + Custom `.bin` Support:** Accessible from both **Control Centre** and the **Main Menu (`Dual Boot`)**. Includes native two-way switching with **Bruce 1.17** plus **`Flash Custom .bin`** to flash and boot any valid ESP32-S3 app `.bin` from SD card (`/ext` or `/ext/bins`) directly into `ota_1` (`0x600000`) while keeping Momentum (`ota_0`) and NVS intact.

## Easy Flashing Guide (`v2.1.0`)

### Option 1: Spacehuhn Web Flasher (Browser, No Install Required)

1. Open **[esptool.spacehuhn.com](https://esptool.spacehuhn.com)** in **Google Chrome** or **Microsoft Edge**.
2. Download the binaries (and `sdcard.zip`) from **[Releases (v2.1.0)](https://github.com/kmlx40/Esp-Momentum-T-embed/releases/tag/v2.1.0)**.
3. Extract `sdcard.zip` directly to the root of a **FAT32** microSD card and insert it into your T-Embed.
4. Hold the **BOOT** button on your T-Embed CC1101 / CC1101 Plus while plugging in USB-C to enter Download Mode.
5. Click **Connect** and select your ESP32-S3 COM/Serial port *(do **not** click Erase if you want to keep existing NVS/settings)*.
6. Add the files with their exact offsets:

**Fresh Dual Boot Install (Momentum + Bruce 1.17):**

| Offset | File |
| --- | --- |
| `0x0` | `bootloader.bin` |
| `0x8000` | `partition-table.bin` |
| `0x10000` | `tembed_momentum_kmlx_v2.1.0.bin` |
| `0x600000` | `bruce-dualboot-1.17.bin` |
| `0xBF0000` | `ota_data_initial.bin` |

**Momentum Update Only (if Dual Boot Bruce 1.17 is already installed):**

| Offset | File |
| --- | --- |
| `0x10000` | `tembed_momentum_kmlx_v2.1.0.bin` |
| `0xBF0000` | `ota_data_initial.bin` |

7. Click **Program**. Once finished, press **Reset** once on your T-Embed (or unplug/replug USB-C).

### Option 2: `esptool` CLI

```bash
pip install esptool
```

**Fresh Dual Boot Install:**
```bash
python -m esptool --chip esp32s3 -b 460800 --before default-reset --after hard-reset write-flash --flash-mode dio --flash-size 16MB --flash-freq 80m 0x0 bootloader.bin 0x8000 partition-table.bin 0x10000 tembed_momentum_kmlx_v2.1.0.bin 0x600000 bruce-dualboot-1.17.bin 0xBF0000 ota_data_initial.bin
```

**Momentum Update Only:**
```bash
python -m esptool --chip esp32s3 -b 460800 --before default-reset --after hard-reset write-flash --flash-mode dio --flash-size 16MB --flash-freq 80m 0x10000 tembed_momentum_kmlx_v2.1.0.bin 0xBF0000 ota_data_initial.bin
```

## Build (ESP-IDF v5.4.1)

```powershell
idf.py -B build_dualboot `
  -D SDKCONFIG=build_dualboot/sdkconfig `
  -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.esp32s3;sdkconfig.dualboot.defaults" `
  -D IDF_TARGET=esp32s3 `
  -D FLIPPER_BOARD=lilygo_t_embed_cc1101 `
  -D MOMENTUM_DUALBOOT=ON build
```

Output firmware image: `build_dualboot/tembed_momentum_kmlx_v2.1.0.bin` (flash to `0x10000` on Dual Boot partition layout without overwriting Bruce at `0x600000`).

## Credits

- [Filip1x3/Momentum-Firmware-ESP32-Port](https://github.com/Filip1x3/Momentum-Firmware-ESP32-Port)
- [ElicoftZ/Momuntum_Flipper_For_T_Embed](https://github.com/ElicoftZ/Momuntum_Flipper_For_T_Embed)
- [Sor3nt/Flipper-Zero-ESP32-Port](https://github.com/Sor3nt/Flipper-Zero-ESP32-Port)
- [Next-Flip/Momentum-Firmware](https://github.com/Next-Flip/Momentum-Firmware)
- [BruceDevices/Bruce](https://github.com/BruceDevices/Bruce)
- [Flipper Devices](https://github.com/flipperdevices/flipperzero-firmware) (GPL-3.0)

### AI WAS USED MOST OF THIS PROGRESS
