# Configuration Reference

## Customizing Pins & Optional Authentication

All compile-time defaults live in [include/config.h](../include/config.h).  
To override any macro without modifying tracked files, create `include/config_local.h` (ignored by `.gitignore`):

```cpp
#pragma once

// Optional UART1 / SPI2 pin overrides
// #define OPENLNK_UART_TX_PIN 21
// #define OPENLNK_UART_RX_PIN 20
// #define OPENLNK_SD_CS_PIN   10

// Optional HTTP Basic Auth & ArduinoOTA password (both open by default)
// #define WEB_AUTH_PASSWORD "secret"
// #define OTA_PASSWORD      "ota-secret"

// Optional Wi-Fi TX power override for ESP32-C3 Super Mini
// #define OPENLNK_WIFI_TX_POWER WIFI_POWER_8_5dBm
```

---

## ESP32-C3 Super Mini Wi-Fi Notes

- **TX Power (`OPENLNK_WIFI_TX_POWER`):** Defaults to `WIFI_POWER_8_5dBm`. Many ESP32-C3 Super Mini boards have a compact ceramic antenna that suffers from self-interference (`4WAY_HANDSHAKE_TIMEOUT`) at full 20 dBm output.
- **Setup AP Fallback:** If no Wi-Fi is configured, the configured SSID is unreachable for 15 seconds on boot, or the connection drops for 30 seconds at runtime, the ESP32 automatically starts the open **`ESP32 OpenLNK`** AP (`192.168.4.1`) with Captive Portal support (DNS wildcard + RFC 8910 DHCP Option 114 + `/api/captive`).
- **Wi-Fi Reset Button:** Holding the onboard **`BOOT` button (GPIO 9)** for 5 seconds clears stored Wi-Fi credentials and reboots into the open AP.

---

## Persistent Settings (NVS)

Settings configured in the Web UI are stored in the `openlnk` NVS namespace:

| Setting | Default | Description |
| :--- | :--- | :--- |
| `max_baud` | `115200` | Max negotiated RS-232 baud rate (`1200`–`115200`) |
| `echo_pacing` | `true` | In-band byte echo pacing (recommended for 3-wire null-modem) |
| `idle_disconnect_ms` | `3000` | Idle drop back to 9600 bps (`0` disables) |
| `read_only` | `false` | Write-protect active drive for DOS (`WRITE_PROTECT`) |
| `drive_letter` | `C` | Exposed OpenLNK server drive unit (`A:`–`Z:`) |
| `volume_label` | `OPENLNK` | DOS FAT volume label (up to 11 uppercase ASCII chars) |
| `hostname` | `openlnk` | mDNS hostname (`http://openlnk.local`) |
| `auto_update` | `false` | Automatic GitHub Releases OTA updates |
| `github_repo` | `joberthel/esp32-openlnk` | GitHub repository (`owner/repo`) for release checks |

### Auto-Update Behavior
- When **Auto-Update** is enabled, the ESP32 checks GitHub Releases **15 seconds after boot** and then **every 6 hours** (`AUTO_UPDATE_INTERVAL_MS`).
- Uploading local firmware via **PlatformIO OTA** or the **Web UI `.bin` uploader** automatically turns **Auto-Update** off so local development builds are never overwritten.

---

## 4 MB Flash Partition Layout

Defined in [partitions.csv](../partitions.csv):

| Name | Type / SubType | Offset | Size | Purpose |
| :--- | :--- | :--- | :--- | :--- |
| `nvs` | `data / nvs` | `0x9000` | `20 KB` | Persistent Wi-Fi & OpenLNK settings |
| `otadata` | `data / ota` | `0xe000` | `8 KB` | Active OTA slot selector |
| `app0` | `app / ota_0` | `0x10000` | `1.56 MB` | Firmware slot A |
| `app1` | `app / ota_1` | `0x1A0000` | `1.56 MB` | Firmware slot B |
| `dosflash` | `data / fat` | `0x330000` | `832 KB` | Internal FAT12 fallback drive when no SD card is present |
