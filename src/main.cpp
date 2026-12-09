#include <Arduino.h>

#include "app_settings.h"
#include "config.h"
#include "openlnk_service.h"
#include "ota_updater.h"
#include "storage_manager.h"
#include "web_server.h"
#include "wifi_manager.h"

namespace {
// Static global service instances (keep large OpenLNK/SD buffers off FreeRTOS stacks)
AppSettings g_settings;
WifiManager g_wifi;
StorageManager g_storage;
OpenLnkService g_openlnk;
OtaUpdater g_ota;
WebUiServer g_web;

void setStatusLed(bool on) {
#if OPENLNK_LED_PIN >= 0
#if OPENLNK_LED_ACTIVE_LOW
    digitalWrite(OPENLNK_LED_PIN, on ? LOW : HIGH);
#else
    digitalWrite(OPENLNK_LED_PIN, on ? HIGH : LOW);
#endif
#else
    (void)on;
#endif
}

void updateStatusLed() {
#if OPENLNK_LED_PIN >= 0
    uint32_t now = millis();
    if (g_ota.isUpdating()) {
        // Fast blink during OTA
        setStatusLed(((now / 100U) % 2U) == 0U);
    } else if (g_openlnk.hadRecentActivity(250)) {
        // Flicker on DOS serial activity
        setStatusLed(((now / 60U) % 2U) == 0U);
    } else if (g_wifi.isApMode()) {
        // Slow blink in open AP setup mode
        setStatusLed(((now / 700U) % 2U) == 0U);
    } else if (g_wifi.isStaConnected()) {
        // Short heartbeat pulse every 2.5s when idle & ready
        setStatusLed((now % 2500U) < 120U);
    } else {
        setStatusLed(false);
    }
#endif
}
}  // namespace

void setup() {
    Serial.begin(115200);
    delay(250);

#if OPENLNK_LED_PIN >= 0
    pinMode(OPENLNK_LED_PIN, OUTPUT);
    setStatusLed(true);
#endif

    Serial.printf("\n========================================\n");
    Serial.printf("  ESP32 OpenLNK (%s)\n", FW_VERSION);
    Serial.printf("  libopenlnk v%s\n", OLNK_VERSION_STRING);
    Serial.printf("========================================\n");

    // 1. Load persistent settings from NVS
    SettingsStore::load(g_settings);

    // 2. Initialize SD card & synchronized FatFs / OpenLNK block storage
    g_storage.begin(g_settings.drive_letter, g_settings.read_only);

    // 3. Start OpenLNK RS-232 server task (works immediately, even without WiFi!)
    g_openlnk.begin(g_storage, g_settings);

    // 4. Connect to configured WiFi or start open setup AP + captive portal
    g_wifi.begin(g_settings);

    // 5. Start PlatformIO ArduinoOTA & GitHub Releases auto-updater
    g_ota.begin(g_settings, g_wifi, g_openlnk);

    // 6. Start Web UI & REST file manager on port 80
    g_web.begin(g_settings, g_wifi, g_storage, g_openlnk, g_ota);

    setStatusLed(false);
}

void loop() {
    g_wifi.loop();
    g_web.loop();
    g_ota.loop();
    updateStatusLed();
    delay(2);
}
