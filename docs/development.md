# Development & Architecture Guide

## Web UI (`web/`)

The Web UI is built with **Vue 3**, **Tailwind CSS v4**, **Headless UI**, and **`@dnd-kit/vue`**, bundled into a single HTML file via Vite and gzip-embedded into [include/web_ui.h](../include/web_ui.h).

```bash
cd web
npm install

# Local dev server with /api proxy to http://openlnk.local:
npm run dev

# Production single-file build + gzip C header generation:
npm run build
```

---

## Firmware Build & OTA (PlatformIO)

```bash
# USB-C build, flash & serial monitor:
pio run -e esp32c3 -t upload -t monitor

# Wireless OTA update (once on Wi-Fi):
pio run -e esp32c3_ota -t upload
```

*(If mDNS is blocked on your LAN, set `upload_port = <esp-ip>` under `[env:esp32c3_ota]` in [platformio.ini](../platformio.ini).)*

### Local `../openlnk` Development
In [platformio.ini](../platformio.ini), `lib_deps` currently points to `symlink://../openlnk/esp32` so local edits in `../openlnk` are picked up immediately. Once a new `openlnk` release is published on GitHub, switch `lib_deps` back to the release ZIP URL.

---

## REST API Endpoints

| Method & Path | Description |
| :--- | :--- |
| `GET /` | Serves gzipped Vue Web UI |
| `GET /api/captive` | RFC 8908 Captive Portal status JSON |
| `GET /api/status` | System, Wi-Fi, Storage (`sd`/`flash`), OpenLNK, and OTA telemetry |
| `GET /api/files?path=/` | List directory entries |
| `GET /api/download?path=...` | Stream file download |
| `POST /api/upload?path=/` | Multipart file upload (auto-normalized to DOS 8.3) |
| `POST /api/move` | Move/rename file or folder (`{"from":"...","to":"..."}`) |
| `POST /api/delete` | Delete file or folder recursively (`{"path":"..."}`) |
| `POST /api/mkdir` | Create directory (`{"path":"..."}`) |
| `POST /api/sd/remount` | Re-probe SD card (or fall back to internal flash) |
| `POST /api/sd/format` | Format SD as FAT16 (≤ 2 GB) or internal flash as FAT12 |
| `GET / POST /api/settings` | Read or update persistent NVS settings |
| `GET /api/wifi/scan` | Scan nearby Wi-Fi networks |
| `GET /api/ota/check` | Check latest GitHub Release |
| `POST /api/ota/github` | Download & flash GitHub Release `.bin` |
| `POST /api/ota/upload` | Flash manual `.bin` upload (disables Auto-Update) |
| `POST /api/reboot` | Reboot ESP32 |

---

## CI & Automated Releases (`release-please`)

- **CI ([.github/workflows/ci.yml](../.github/workflows/ci.yml)):** Builds `web/` and compiles `esp32c3` on every push/PR to `main`.
- **Releases ([.github/workflows/release.yml](../.github/workflows/release.yml)):** Uses `release-please` with Conventional Commits (`feat:`, `fix:`). Merging the generated Release PR creates the `vX.Y.Z` tag and uploads `esp32-openlnk-esp32c3.bin`, `esp32-openlnk-esp32c3-factory.bin`, and `SHA256SUMS.txt`.
