#pragma once

/**
 * esp32-openlnk Hardware & Default Configuration
 *
 * You can either edit values directly here, create an untracked
 * `include/config_local.h` file (auto-included below if present), or override
 * any macro via `build_flags = -D...` in platformio.ini.
 */

#if __has_include("config_local.h")
#include "config_local.h"
#endif

/* =========================================================================
 * Firmware Metadata & GitHub Releases Auto-Update
 * ========================================================================= */
#ifndef FW_VERSION
#define FW_VERSION "0.0.0-dev"
#endif

#ifndef GITHUB_REPO
#define GITHUB_REPO "joberthel/esp32-openlnk"
#endif

#ifndef GITHUB_RELEASE_ASSET_NAME
#define GITHUB_RELEASE_ASSET_NAME "esp32-openlnk-esp32c3.bin"
#endif

/* Periodic check interval when auto-update is enabled (6 hours) */
#ifndef AUTO_UPDATE_INTERVAL_MS
#define AUTO_UPDATE_INTERVAL_MS (6UL * 60UL * 60UL * 1000UL)
#endif

/* =========================================================================
 * ESP32-C3 Super Mini Default Pinout
 *
 * Avoids ESP32-C3 strapping pins (GPIO 2, 8, 9), USB-CDC (GPIO 18, 19),
 * and UART0 boot-ROM chatter (GPIO 20, 21).
 * ========================================================================= */

/* UART1 -> MAX3232 RS232-to-TTL Module (MUST be powered at 3.3V!) */
#ifndef OPENLNK_UART_PORT
#define OPENLNK_UART_PORT 1
#endif

#ifndef OPENLNK_UART_TX_PIN
#define OPENLNK_UART_TX_PIN 1
#endif

#ifndef OPENLNK_UART_RX_PIN
#define OPENLNK_UART_RX_PIN 0
#endif

/* SPI2 (FSPI) -> Mini SD Card Module (3.3V logic) */
#ifndef OPENLNK_SD_SCK_PIN
#define OPENLNK_SD_SCK_PIN 4
#endif

#ifndef OPENLNK_SD_MISO_PIN
#define OPENLNK_SD_MISO_PIN 5
#endif

#ifndef OPENLNK_SD_MOSI_PIN
#define OPENLNK_SD_MOSI_PIN 6
#endif

#ifndef OPENLNK_SD_CS_PIN
#define OPENLNK_SD_CS_PIN 7
#endif

#ifndef OPENLNK_SD_MAX_FREQ_KHZ
#define OPENLNK_SD_MAX_FREQ_KHZ 8000
#endif

/* Onboard Status LED on ESP32-C3 Super Mini (GPIO 8, active-low) */
#ifndef OPENLNK_LED_PIN
#define OPENLNK_LED_PIN 8
#endif

#ifndef OPENLNK_LED_ACTIVE_LOW
#define OPENLNK_LED_ACTIVE_LOW 1
#endif

/* Onboard BOOT Button on ESP32-C3 Super Mini (GPIO 9, hold 5s to reset WiFi) */
#ifndef OPENLNK_RESET_BTN_PIN
#define OPENLNK_RESET_BTN_PIN 9
#endif

/* =========================================================================
 * Network, Captive Portal & Optional Authentication
 * ========================================================================= */
#ifndef DEFAULT_HOSTNAME
#define DEFAULT_HOSTNAME "openlnk"
#endif

#ifndef DEFAULT_AP_SSID
#define DEFAULT_AP_SSID "ESP32 OpenLNK"
#endif

/* Leave empty ("") for an open AP when no WiFi is configured */
#ifndef DEFAULT_AP_PASSWORD
#define DEFAULT_AP_PASSWORD ""
#endif

/* Optional HTTP Basic Auth for the Web UI (leave password empty to disable) */
#ifndef WEB_AUTH_USER
#define WEB_AUTH_USER "admin"
#endif

#ifndef WEB_AUTH_PASSWORD
#define WEB_AUTH_PASSWORD ""
#endif

/* Optional ArduinoOTA password (leave empty to disable) */
#ifndef OTA_PASSWORD
#define OTA_PASSWORD ""
#endif

/* WiFi STA connect timeout before falling back to AP mode (ms) */
#ifndef WIFI_CONNECT_TIMEOUT_MS
#define WIFI_CONNECT_TIMEOUT_MS 15000UL
#endif

/* ESP32-C3 Super Mini ceramic antenna RF fix: >8.5 dBm degrades TX throughput
 * on the onboard antenna (causes 4-way handshake timeouts and slow TCP). */
#ifndef OPENLNK_WIFI_TX_POWER
#define OPENLNK_WIFI_TX_POWER WIFI_POWER_8_5dBm
#endif

/* =========================================================================
 * Default OpenLNK Server Parameters (overridden by persistent NVS settings)
 * ========================================================================= */
#ifndef DEFAULT_MAX_BAUD
#define DEFAULT_MAX_BAUD 115200UL
#endif

#ifndef DEFAULT_ECHO_PACING
#define DEFAULT_ECHO_PACING true
#endif

#ifndef DEFAULT_IDLE_DISCONNECT_MS
#define DEFAULT_IDLE_DISCONNECT_MS 3000UL
#endif

#ifndef DEFAULT_READ_ONLY
#define DEFAULT_READ_ONLY false
#endif

/* Server drive letter ('A'..'Z', default 'C' -> unit 2) */
#ifndef DEFAULT_DRIVE_LETTER
#define DEFAULT_DRIVE_LETTER 'C'
#endif

#ifndef DEFAULT_VOLUME_LABEL
#define DEFAULT_VOLUME_LABEL "OPENLNK"
#endif
