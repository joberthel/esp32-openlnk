#pragma once

#include "app_settings.h"
#include "opensvr_service.h"
#include "wifi_manager.h"

#include <Arduino.h>

struct ReleaseCheckResult {
    bool checked = false;
    bool ok = false;
    bool update_available = false;
    String current_version;
    String latest_version;
    String asset_url;
    String release_url;
    size_t asset_size = 0;
    String error;
};

class OtaUpdater {
public:
    void begin(AppSettings &settings, WifiManager &wifi, OpenSvrService &opensvr);
    void loop();

    // Trigger an automatic check & install (only executes if auto_update == true & STA connected)
    void scheduleAutoCheck(uint32_t delay_ms = 2000);

    // GitHub Releases API check & HTTPS OTA flash
    bool checkGithubRelease(ReleaseCheckResult &out);
    bool installGithubRelease(const String &asset_url, String &err);
    void scheduleGithubInstall(const String &asset_url);

    // Manual Web .bin upload helpers (auto-disables auto_update)
    bool beginWebUpload(size_t total_size, String &err);
    bool writeWebUploadChunk(const uint8_t *data, size_t len, String &err);
    bool endWebUpload(bool abort_upload, String &err);

    const ReleaseCheckResult &lastCheck() const { return last_check_; }
    bool isUpdating() const { return updating_; }

private:
    void disableAutoUpdateForManualFlash();
    void startArduinoOta();

    AppSettings *settings_ = nullptr;
    WifiManager *wifi_ = nullptr;
    OpenSvrService *opensvr_ = nullptr;

    bool arduino_ota_started_ = false;
    bool updating_ = false;
    bool reboot_pending_ = false;
    uint32_t reboot_at_ms_ = 0;

    bool auto_check_scheduled_ = false;
    uint32_t next_auto_check_ms_ = 0;
    bool boot_auto_check_armed_ = false;

    bool pending_gh_install_ = false;
    String pending_gh_url_;

    ReleaseCheckResult last_check_;
};
