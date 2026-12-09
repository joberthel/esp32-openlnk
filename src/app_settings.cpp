#include "app_settings.h"
#include "config.h"

#include <Preferences.h>
#include <ctype.h>
#include <openlnk/protocol.h>
#include <string.h>

namespace {
constexpr const char *kNvsNamespace = "openlnk";
}

namespace SettingsStore {

uint32_t normalizeBaud(uint32_t baud) {
    switch (baud) {
        case 1200:
        case 2400:
        case 4800:
        case 9600:
        case 19200:
        case 38400:
        case 57600:
        case 115200:
            return baud;
        default:
            return DEFAULT_MAX_BAUD;
    }
}

uint8_t baudToOpenlnkIdx(uint32_t baud) {
    switch (baud) {
        case 1200:   return static_cast<uint8_t>(OLNK_BAUD_1200);
        case 2400:   return static_cast<uint8_t>(OLNK_BAUD_2400);
        case 4800:   return static_cast<uint8_t>(OLNK_BAUD_4800);
        case 9600:   return static_cast<uint8_t>(OLNK_BAUD_9600);
        case 19200:  return static_cast<uint8_t>(OLNK_BAUD_19200);
        case 38400:  return static_cast<uint8_t>(OLNK_BAUD_38400);
        case 57600:  return static_cast<uint8_t>(OLNK_BAUD_57600);
        case 115200:
        default:     return static_cast<uint8_t>(OLNK_BAUD_115200);
    }
}

void sanitizeVolumeLabel(const char *in, char out[12]) {
    size_t j = 0;
    if (in != nullptr) {
        for (size_t i = 0; in[i] != '\0' && j < 11; ++i) {
            unsigned char ch = static_cast<unsigned char>(in[i]);
            if (ch >= 'a' && ch <= 'z') {
                ch = static_cast<unsigned char>(ch - 'a' + 'A');
            }
            // Valid DOS FAT volume label characters
            if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
                ch == '_' || ch == '-' || ch == ' ') {
                out[j++] = static_cast<char>(ch);
            }
        }
    }
    // Trim trailing spaces
    while (j > 0 && out[j - 1] == ' ') {
        --j;
    }
    out[j] = '\0';
}

void sanitizeHostname(const char *in, char *out, size_t out_len) {
    if (out_len == 0) {
        return;
    }
    size_t j = 0;
    if (in != nullptr) {
        for (size_t i = 0; in[i] != '\0' && j + 1 < out_len; ++i) {
            unsigned char ch = static_cast<unsigned char>(in[i]);
            if (ch >= 'A' && ch <= 'Z') {
                ch = static_cast<unsigned char>(ch - 'A' + 'a');
            }
            if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-') {
                if (j == 0 && ch == '-') {
                    continue;
                }
                out[j++] = static_cast<char>(ch);
            }
        }
    }
    while (j > 0 && out[j - 1] == '-') {
        --j;
    }
    if (j == 0) {
        strncpy(out, DEFAULT_HOSTNAME, out_len - 1);
        out[out_len - 1] = '\0';
    } else {
        out[j] = '\0';
    }
}

char normalizeDriveLetter(char c) {
    if (c >= 'a' && c <= 'z') {
        c = static_cast<char>(c - 'a' + 'A');
    }
    if (c >= 'A' && c <= 'Z') {
        return c;
    }
    return DEFAULT_DRIVE_LETTER;
}

void setDefaults(AppSettings &s) {
    memset(&s, 0, sizeof(s));
    strncpy(s.hostname, DEFAULT_HOSTNAME, sizeof(s.hostname) - 1);
    s.max_baud = DEFAULT_MAX_BAUD;
    s.echo_pacing = DEFAULT_ECHO_PACING;
    s.idle_disconnect_ms = DEFAULT_IDLE_DISCONNECT_MS;
    s.read_only = DEFAULT_READ_ONLY;
    s.drive_letter = normalizeDriveLetter(DEFAULT_DRIVE_LETTER);
    sanitizeVolumeLabel(DEFAULT_VOLUME_LABEL, s.volume_label);
    s.auto_update = false;
    strncpy(s.github_repo, GITHUB_REPO, sizeof(s.github_repo) - 1);
}

void load(AppSettings &s) {
    setDefaults(s);

    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, true)) {
        return;
    }

    String ssid = prefs.getString("wifi_ssid", "");
    String pass = prefs.getString("wifi_pass", "");
    String host = prefs.getString("hostname", DEFAULT_HOSTNAME);
    String label = prefs.getString("vol_label", DEFAULT_VOLUME_LABEL);
    String repo = prefs.getString("gh_repo", GITHUB_REPO);

    strncpy(s.wifi_ssid, ssid.c_str(), sizeof(s.wifi_ssid) - 1);
    strncpy(s.wifi_pass, pass.c_str(), sizeof(s.wifi_pass) - 1);
    sanitizeHostname(host.c_str(), s.hostname, sizeof(s.hostname));

    s.max_baud = normalizeBaud(prefs.getUInt("max_baud", DEFAULT_MAX_BAUD));
    s.echo_pacing = prefs.getBool("echo_pace", DEFAULT_ECHO_PACING);
    s.idle_disconnect_ms = prefs.getUInt("idle_ms", DEFAULT_IDLE_DISCONNECT_MS);
    if (s.idle_disconnect_ms > 600000UL) {
        s.idle_disconnect_ms = 600000UL;
    }
    s.read_only = prefs.getBool("read_only", DEFAULT_READ_ONLY);
    s.drive_letter = normalizeDriveLetter(static_cast<char>(prefs.getUChar("drv_ltr", DEFAULT_DRIVE_LETTER)));
    sanitizeVolumeLabel(label.c_str(), s.volume_label);

    s.auto_update = prefs.getBool("auto_upd", false);
    if (repo.length() > 0 && repo.indexOf('/') > 0) {
        strncpy(s.github_repo, repo.c_str(), sizeof(s.github_repo) - 1);
    }

    prefs.end();
}

bool save(const AppSettings &s) {
    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, false)) {
        return false;
    }

    prefs.putString("wifi_ssid", s.wifi_ssid);
    prefs.putString("wifi_pass", s.wifi_pass);
    prefs.putString("hostname", s.hostname);
    prefs.putUInt("max_baud", normalizeBaud(s.max_baud));
    prefs.putBool("echo_pace", s.echo_pacing);
    prefs.putUInt("idle_ms", s.idle_disconnect_ms);
    prefs.putBool("read_only", s.read_only);
    prefs.putUChar("drv_ltr", static_cast<uint8_t>(normalizeDriveLetter(s.drive_letter)));
    prefs.putString("vol_label", s.volume_label);
    prefs.putBool("auto_upd", s.auto_update);
    prefs.putString("gh_repo", s.github_repo);

    prefs.end();
    return true;
}

bool saveAutoUpdate(bool enabled) {
    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, false)) {
        return false;
    }
    prefs.putBool("auto_upd", enabled);
    prefs.end();
    return true;
}

bool clearWifi(AppSettings &s) {
    s.wifi_ssid[0] = '\0';
    s.wifi_pass[0] = '\0';
    return save(s);
}

}  // namespace SettingsStore
