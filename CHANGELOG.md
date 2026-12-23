# Changelog

## 1.0.0 (2026-12-23)


### Features

* add remote serial terminal tab for DOS CTTY COM1 ([03d8c0d](https://github.com/joberthel/esp32-openlnk/commit/03d8c0d83a0d6b0eace143e0e7360dd8b7e0e909))
* **firmware:** add persistent NVS settings and Wi-Fi/Captive Portal manager ([079ce93](https://github.com/joberthel/esp32-openlnk/commit/079ce93596e82f5d2ccd21bb78b0d17949e07d3b))
* **ota:** add PlatformIO OTA, web upload, and GitHub Releases auto-updater ([6941837](https://github.com/joberthel/esp32-openlnk/commit/6941837248877663e18c4a8e7354bd785a2e9ca4))
* **storage:** add synchronized FAT16 SD storage, internal flash fallback, and OpenLNK server ([16c9f14](https://github.com/joberthel/esp32-openlnk/commit/16c9f144c5795a8e7fb7ea9b01d383dc6c5f7cd0))
* **storage:** normalize move and rename targets to DOS 8.3 ([9622312](https://github.com/joberthel/esp32-openlnk/commit/962231281d0caaddcfa567e63a29203d8f9aeef1))
* **storage:** support configurable FAT16 partition size with optimal cluster sizing ([4bc87d8](https://github.com/joberthel/esp32-openlnk/commit/4bc87d88bc38e4a9b1191f0ccc80adba56012294))
* **ui:** add file/folder rename, live DOS 8.3 input normalization, and mobile UX polish ([ed83bc9](https://github.com/joberthel/esp32-openlnk/commit/ed83bc9858dab8e34c169991d34f599426e8e732))
* **ui:** add partition size selector to format storage dialog ([4eb0a66](https://github.com/joberthel/esp32-openlnk/commit/4eb0a669808540b3a97037fe0791a79badaa6cbb))
* **ui:** add Vue 3, Tailwind CSS, Headless UI, and @dnd-kit/vue Web UI ([6c5b392](https://github.com/joberthel/esp32-openlnk/commit/6c5b3920210cfe391a69418ca98ce4f4a91700c4))
* **ui:** use @heroicons/vue icons across navigation, file manager, and actions ([97e1ac1](https://github.com/joberthel/esp32-openlnk/commit/97e1ac1360fef22c5aa40aed96ba58f4b1438549))
* **web,storage:** support folder upload with automatic 8.3 directory creation ([a998d9d](https://github.com/joberthel/esp32-openlnk/commit/a998d9d031e56f4662ac8307e69a0b83fec4efa1))
* **web:** add HTTP REST API server and firmware entry point ([4083b85](https://github.com/joberthel/esp32-openlnk/commit/4083b85360215f327977a9a586c918becf673bd9))
* **web:** add inline SVG favicon ([45d8e43](https://github.com/joberthel/esp32-openlnk/commit/45d8e43a6e1f9d56d772bd0d71ac99d473300411))
* **web:** redesign UI in MS-DOS / 90s style ([65829ee](https://github.com/joberthel/esp32-openlnk/commit/65829ee492c2b8500118c446790f4c2be71fba61))


### Bug Fixes

* **config:** swap default UART1 TX/RX pins to GPIO 1/0 ([c75ec74](https://github.com/joberthel/esp32-openlnk/commit/c75ec745ac0ccd7d61af0dbe75eea85cf99131b9))
* **storage:** format FAT16 inside 2 GiB partition window on large SD cards ([20b1ca4](https://github.com/joberthel/esp32-openlnk/commit/20b1ca4fd1eaf7651bcc9064843700ed5fc549c2))
* **storage:** lower default SD SPI clock to 8 MHz for wiring stability ([420eb9c](https://github.com/joberthel/esp32-openlnk/commit/420eb9cd2f54be2b073e1d5446fa720e45ed0b92))
* **web:** stream gzipped UI in yielding chunks with ETag caching ([5d975c8](https://github.com/joberthel/esp32-openlnk/commit/5d975c8d9b2864d0bb4c8da079a921c2babc3bb8))
* **wifi:** bump default TX power to 11 dBm to prevent auth/handshake timeouts ([be7c076](https://github.com/joberthel/esp32-openlnk/commit/be7c0767a86bd67efed370742ae54e58ba335e56))
* **wifi:** pre-scan and pin strongest AP by BSSID with early TX power ([19ec421](https://github.com/joberthel/esp32-openlnk/commit/19ec421724d51a0f8840958e884c02552badc813))
* **wifi:** restore 8.5 dBm TX power to avoid Super Mini antenna TX loss ([a57425a](https://github.com/joberthel/esp32-openlnk/commit/a57425afa01dbdc6bf40a6ac72f5bb4e9863df8c))
* **wifi:** scan all channels and connect to strongest AP by RSSI ([497ccee](https://github.com/joberthel/esp32-openlnk/commit/497cceea4e74b1dccffe69c505aa826c7175dd58))
