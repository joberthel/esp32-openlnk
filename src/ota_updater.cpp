#include "ota_updater.h"
#include "config.h"

#include <ArduinoJson.h>
#include <ArduinoOTA.h>
#include <HTTPClient.h>
#include <Update.h>
#include <WiFiClientSecure.h>

namespace {
constexpr uint32_t kBootAutoCheckDelayMs = 15000UL;
}  // namespace

void OtaUpdater::begin(AppSettings &settings, WifiManager &wifi, OpenLnkService &openlnk) {
    settings_ = &settings;
    wifi_ = &wifi;
    openlnk_ = &openlnk;

    last_check_.current_version = FW_VERSION;

    if (wifi_->isStaConnected() || wifi_->isApMode()) {
        startArduinoOta();
    }

    if (settings_->auto_update) {
        boot_auto_check_armed_ = true;
        auto_check_scheduled_ = true;
        next_auto_check_ms_ = millis() + kBootAutoCheckDelayMs;
    }
}

void OtaUpdater::startArduinoOta() {
    if (arduino_ota_started_ || settings_ == nullptr) {
        return;
    }

    ArduinoOTA.setHostname(settings_->hostname);
    if (strlen(OTA_PASSWORD) > 0) {
        ArduinoOTA.setPassword(OTA_PASSWORD);
    }

    ArduinoOTA.onStart([this]() {
        Serial.println("[ota] PlatformIO ArduinoOTA started — disabling auto_update");
        updating_ = true;
        disableAutoUpdateForManualFlash();
        if (openlnk_ != nullptr) {
            openlnk_->pauseForOta();
        }
    });

    ArduinoOTA.onEnd([this]() {
        Serial.println("\n[ota] PlatformIO ArduinoOTA complete, rebooting...");
        updating_ = false;
    });

    ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
        static uint8_t last_pct = 255;
        uint8_t pct = (total > 0) ? static_cast<uint8_t>((progress * 100U) / total) : 0;
        if (pct / 10 != last_pct / 10) {
            last_pct = pct;
            Serial.printf("[ota] Progress: %u%%\n", pct);
        }
    });

    ArduinoOTA.onError([this](ota_error_t error) {
        Serial.printf("[ota] ArduinoOTA error[%u]: %s\n",
                      static_cast<unsigned>(error),
                      Update.errorString());
        updating_ = false;
        if (openlnk_ != nullptr) {
            openlnk_->resumeAfterOta();
        }
    });

    ArduinoOTA.begin();
    arduino_ota_started_ = true;
    Serial.printf("[ota] ArduinoOTA ready on %s.local:3232\n", settings_->hostname);
}

void OtaUpdater::disableAutoUpdateForManualFlash() {
    if (settings_ != nullptr && settings_->auto_update) {
        settings_->auto_update = false;
        SettingsStore::saveAutoUpdate(false);
        Serial.println("[ota] Auto-Update automatically disabled due to manual upload");
    }
}

void OtaUpdater::scheduleAutoCheck(uint32_t delay_ms) {
    auto_check_scheduled_ = true;
    next_auto_check_ms_ = millis() + delay_ms;
}

void OtaUpdater::scheduleGithubInstall(const String &asset_url) {
    pending_gh_url_ = asset_url;
    pending_gh_install_ = true;
}

void OtaUpdater::loop() {
    if (reboot_pending_ && static_cast<int32_t>(millis() - reboot_at_ms_) >= 0) {
        Serial.println("[ota] Rebooting now...");
        delay(100);
        ESP.restart();
    }

    if (!arduino_ota_started_ && wifi_ != nullptr &&
        (wifi_->isStaConnected() || wifi_->isApMode())) {
        startArduinoOta();
    }

    if (arduino_ota_started_) {
        ArduinoOTA.handle();
    }

    if (pending_gh_install_ && !updating_) {
        pending_gh_install_ = false;
        String url = pending_gh_url_;
        pending_gh_url_ = "";
        String err;
        if (installGithubRelease(url, err)) {
            reboot_pending_ = true;
            reboot_at_ms_ = millis() + 800;
        } else {
            Serial.printf("[ota] GitHub install failed: %s\n", err.c_str());
            last_check_.error = err;
        }
        return;
    }

    if (settings_ != nullptr && settings_->auto_update && wifi_ != nullptr &&
        wifi_->isStaConnected() && !updating_ && auto_check_scheduled_) {
        if (static_cast<int32_t>(millis() - next_auto_check_ms_) >= 0) {
            auto_check_scheduled_ = false;
            Serial.println("[ota] Running scheduled GitHub Releases check...");
            ReleaseCheckResult res;
            if (checkGithubRelease(res) && res.update_available && res.asset_url.length() > 0) {
                Serial.printf("[ota] New release %s found (current %s) — installing...\n",
                              res.latest_version.c_str(),
                              FW_VERSION);
                String err;
                if (installGithubRelease(res.asset_url, err)) {
                    reboot_pending_ = true;
                    reboot_at_ms_ = millis() + 800;
                    return;
                }
                Serial.printf("[ota] Auto-update install failed: %s\n", err.c_str());
            }
            // Schedule next periodic check
            auto_check_scheduled_ = true;
            next_auto_check_ms_ = millis() + AUTO_UPDATE_INTERVAL_MS;
        }
    }
}

bool OtaUpdater::checkGithubRelease(ReleaseCheckResult &out) {
    out = ReleaseCheckResult{};
    out.checked = true;
    out.current_version = FW_VERSION;

    if (wifi_ == nullptr || !wifi_->isStaConnected()) {
        out.error = "No Wi-Fi internet connection (STA not connected)";
        last_check_ = out;
        return false;
    }
    if (settings_ == nullptr || settings_->github_repo[0] == '\0') {
        out.error = "No GitHub repository configured";
        last_check_ = out;
        return false;
    }

    String api_url = String("https://api.github.com/repos/") + settings_->github_repo + "/releases/latest";

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(15);

    HTTPClient http;
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setTimeout(15000);
    http.setUserAgent(String("esp32-openlnk/") + FW_VERSION);

    if (!http.begin(client, api_url)) {
        out.error = "HTTPS connection to GitHub failed";
        last_check_ = out;
        return false;
    }

    http.addHeader("Accept", "application/vnd.github+json");
    int code = http.GET();
    if (code != HTTP_CODE_OK) {
        out.error = (code == 404)
                        ? "No GitHub release published yet (HTTP 404)"
                        : (String("GitHub API error: HTTP ") + String(code));
        http.end();
        last_check_ = out;
        return false;
    }

    // Filter JSON to keep RAM usage minimal on ESP32-C3
    JsonDocument filter;
    filter["tag_name"] = true;
    filter["html_url"] = true;
    filter["assets"][0]["name"] = true;
    filter["assets"][0]["browser_download_url"] = true;
    filter["assets"][0]["size"] = true;

    JsonDocument doc;
    DeserializationError jerr = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    http.end();

    if (jerr) {
        out.error = String("JSON parse error: ") + jerr.c_str();
        last_check_ = out;
        return false;
    }

    out.latest_version = doc["tag_name"] | "";
    out.release_url = doc["html_url"] | "";

    if (out.latest_version.length() == 0) {
        out.error = "Invalid GitHub release response (missing tag_name)";
        last_check_ = out;
        return false;
    }

    JsonArray assets = doc["assets"].as<JsonArray>();
    for (JsonObject asset : assets) {
        const char *name = asset["name"] | "";
        if (strcmp(name, GITHUB_RELEASE_ASSET_NAME) == 0) {
            out.asset_url = asset["browser_download_url"] | "";
            out.asset_size = asset["size"] | 0U;
            break;
        }
    }

    if (out.asset_url.length() == 0) {
        out.error = String("Release ") + out.latest_version + " has no asset '" + GITHUB_RELEASE_ASSET_NAME + "'";
        last_check_ = out;
        return false;
    }

    out.ok = true;
    out.update_available = (out.latest_version != out.current_version);
    last_check_ = out;

    Serial.printf("[ota] GitHub check OK: current=%s, latest=%s, update=%d, size=%u\n",
                  out.current_version.c_str(),
                  out.latest_version.c_str(),
                  out.update_available ? 1 : 0,
                  static_cast<unsigned>(out.asset_size));
    return true;
}

bool OtaUpdater::installGithubRelease(const String &asset_url, String &err) {
    if (asset_url.length() == 0) {
        err = "No download URL provided";
        return false;
    }
    if (updating_) {
        err = "Update already in progress";
        return false;
    }

    updating_ = true;
    if (openlnk_ != nullptr) {
        openlnk_->pauseForOta();
    }

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(20);

    HTTPClient http;
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setTimeout(25000);
    http.setUserAgent(String("esp32-openlnk/") + FW_VERSION);

    Serial.printf("[ota] Downloading firmware: %s\n", asset_url.c_str());
    if (!http.begin(client, asset_url)) {
        err = "Failed to start HTTPS download";
        updating_ = false;
        if (openlnk_ != nullptr) {
            openlnk_->resumeAfterOta();
        }
        return false;
    }

    int code = http.GET();
    if (code != HTTP_CODE_OK) {
        err = String("Download failed: HTTP ") + String(code);
        http.end();
        updating_ = false;
        if (openlnk_ != nullptr) {
            openlnk_->resumeAfterOta();
        }
        return false;
    }

    int content_len = http.getSize();
    size_t update_size = (content_len > 0) ? static_cast<size_t>(content_len) : UPDATE_SIZE_UNKNOWN;

    if (!Update.begin(update_size, U_FLASH)) {
        err = String("Update.begin failed: ") + Update.errorString();
        http.end();
        updating_ = false;
        if (openlnk_ != nullptr) {
            openlnk_->resumeAfterOta();
        }
        return false;
    }

    auto *stream = http.getStreamPtr();
    size_t written = Update.writeStream(*stream);
    http.end();

    if (content_len > 0 && written != static_cast<size_t>(content_len)) {
        Update.abort();
        err = String("Incomplete download (") + String(written) + "/" + String(content_len) + " B)";
        updating_ = false;
        if (openlnk_ != nullptr) {
            openlnk_->resumeAfterOta();
        }
        return false;
    }

    if (!Update.end(true)) {
        err = String("Update.end failed: ") + Update.errorString();
        updating_ = false;
        if (openlnk_ != nullptr) {
            openlnk_->resumeAfterOta();
        }
        return false;
    }

    Serial.printf("[ota] GitHub firmware flashed successfully (%u bytes)\n", static_cast<unsigned>(written));
    updating_ = false;
    return true;
}

bool OtaUpdater::beginWebUpload(size_t total_size, String &err) {
    if (updating_) {
        err = "Update already in progress";
        return false;
    }

    updating_ = true;
    disableAutoUpdateForManualFlash();
    if (openlnk_ != nullptr) {
        openlnk_->pauseForOta();
    }

    size_t sz = (total_size > 0) ? total_size : UPDATE_SIZE_UNKNOWN;
    if (!Update.begin(sz, U_FLASH)) {
        err = String("Update.begin failed: ") + Update.errorString();
        updating_ = false;
        if (openlnk_ != nullptr) {
            openlnk_->resumeAfterOta();
        }
        return false;
    }

    Serial.println("[ota] Web firmware upload started — auto_update disabled");
    return true;
}

bool OtaUpdater::writeWebUploadChunk(const uint8_t *data, size_t len, String &err) {
    if (!updating_) {
        err = "No active update";
        return false;
    }
    if (len == 0) {
        return true;
    }
    if (Update.write(const_cast<uint8_t *>(data), len) != len) {
        err = String("Update.write failed: ") + Update.errorString();
        return false;
    }
    return true;
}

bool OtaUpdater::endWebUpload(bool abort_upload, String &err) {
    if (!updating_) {
        return false;
    }

    if (abort_upload) {
        Update.abort();
        updating_ = false;
        if (openlnk_ != nullptr) {
            openlnk_->resumeAfterOta();
        }
        err = "Upload aborted";
        return false;
    }

    if (!Update.end(true)) {
        err = String("Update.end failed: ") + Update.errorString();
        updating_ = false;
        if (openlnk_ != nullptr) {
            openlnk_->resumeAfterOta();
        }
        return false;
    }

    Serial.println("[ota] Web firmware upload complete — reboot scheduled");
    updating_ = false;
    reboot_pending_ = true;
    reboot_at_ms_ = millis() + 800;
    return true;
}
