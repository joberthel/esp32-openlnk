#pragma once

#include <Arduino.h>
#include <stdint.h>

struct AppSettings {
    char wifi_ssid[33];
    char wifi_pass[65];
    char hostname[33];

    uint32_t max_baud;
    bool echo_pacing;
    uint32_t idle_disconnect_ms;
    bool read_only;
    char drive_letter;       // 'A'..'Z'
    char volume_label[12];   // Up to 11 ASCII chars + NUL

    bool auto_update;
    char github_repo[65];
};

namespace SettingsStore {

void setDefaults(AppSettings &s);
void load(AppSettings &s);
bool save(const AppSettings &s);
bool saveAutoUpdate(bool enabled);
bool clearWifi(AppSettings &s);

uint8_t baudToOpenlnkIdx(uint32_t baud);
uint32_t normalizeBaud(uint32_t baud);
void sanitizeVolumeLabel(const char *in, char out[12]);
void sanitizeHostname(const char *in, char *out, size_t out_len);
char normalizeDriveLetter(char c);

}  // namespace SettingsStore
