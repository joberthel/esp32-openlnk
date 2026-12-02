# ESP32 OpenSVR

A DOS-compatible **OpenLNK / INTERSVR** serial block server powered by an **ESP32-C3 Super Mini**, a **Mini SD Card module (SPI)**, and a **MAX3232 RS232-to-TTL module**.

It exposes a microSD card (or an automatic **832 KB internal flash fallback** if no SD card is inserted) to a vintage MS-DOS PC (5.0 / 6.00 / 6.22) over RS-232 as a native drive letter — paired with a Wi-Fi Web UI for file management, configuration, and OTA updates.

Built on [`joberthel/openlnk`](https://github.com/joberthel/openlnk).

---

## Key Features

- **MS-DOS Serial Block Server:** 3-wire null-modem RS-232 (`TX`, `RX`, `GND`) with automatic baud negotiation (`1200`–`115200 bps`).
- **Synchronized Storage + Internal Fallback:**
  - Web file manager with multi-file drag-and-drop upload, drag-and-drop move (`..` parent & folder targets), download, delete, and DOS 8.3 normalization.
  - Built-in **FAT16 (≤ 2 GB)** SD formatter, plus automatic **832 KB FAT12 internal flash fallback** when no SD card is present.
- **Wi-Fi & Captive Portal:** Connects to your home Wi-Fi (`http://opensvr.local`). When unconfigured or unreachable, hosts an open **`ESP32 OpenSVR`** AP (`192.168.4.1`) with Captive Portal auto-popup.
- **Persistent Settings & OTA:** NVS-backed baud/drive settings, PlatformIO network OTA, Web `.bin` upload, and optional **GitHub Releases Auto-Update**.

---

## Default Wiring (ESP32-C3 Super Mini)

> **CRITICAL — 3.3V Logic Only!**  
> Power the **MAX3232 module** from **3.3V** (never 5V) — ESP32-C3 GPIOs are not 5V-tolerant.

| Peripheral | Signal | ESP32-C3 GPIO | Notes |
| :--- | :--- | :--- | :--- |
| **MAX3232 (UART1)** | `TX` (`T1IN`) | `GPIO 1` | Swap `1`/`0` if breakout labels `TXD`/`RXD` reversed |
| **MAX3232 (UART1)** | `RX` (`R1OUT`) | `GPIO 0` | Connect PC side via 3-wire null-modem (`2↔3`, `5↔5`) |
| **Mini SD (SPI2)** | `SCK` | `GPIO 4` | |
| **Mini SD (SPI2)** | `MISO` | `GPIO 5` | |
| **Mini SD (SPI2)** | `MOSI` | `GPIO 6` | |
| **Mini SD (SPI2)** | `CS` | `GPIO 7` | |
| **Onboard** | Status LED | `GPIO 8` | Slow blink = AP, pulse = Wi-Fi, flicker = DOS/OTA |
| **Onboard** | `BOOT` Button | `GPIO 9` | Hold 5s to clear Wi-Fi credentials |

---

## Quickstart

1. **Flash via USB-C:**
   ```bash
   cd web && npm install && npm run build && cd ..
   pio run -e esp32c3 -t upload -t monitor
   ```
2. **Connect & Configure Wi-Fi:** Join the open **`ESP32 OpenSVR`** Wi-Fi (Captive Portal opens automatically, or visit `http://192.168.4.1/`).
3. **Prepare Storage:** Insert a FAT16 microSD card (or use the Web UI's **Format as FAT16** button), or test immediately using the built-in 832 KB flash drive.
4. **Configure MS-DOS:** Add to `CONFIG.SYS` (using `OPENLNK.SYS` from `joberthel/openlnk` or MS-DOS `INTERLNK.EXE`):
   ```dosini
   DEVICE=C:\OPENLNK\OPENLNK.SYS /COM1 /BAUD:115200 /DRIVES:4
   ```
   *(Cap to `9600` or `19200` on vintage 8250/16450 UARTs without a FIFO.)*

---

## More Documentation

- **[Configuration Reference](docs/configuration.md)** — Custom pins (`config_local.h`), Wi-Fi TX power, NVS settings, Auto-Update schedule, and 4 MB Flash partition layout.
- **[Development & API Guide](docs/development.md)** — Frontend (`web/`) build workflow, wireless PlatformIO OTA, REST API reference, and `release-please` CI/CD.
