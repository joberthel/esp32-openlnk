#pragma once

#include "app_settings.h"
#include "opensvr_service.h"
#include "ota_updater.h"
#include "storage_manager.h"
#include "wifi_manager.h"

#include <Arduino.h>
#include <WebServer.h>

class WebUiServer {
public:
    void begin(
        AppSettings &settings,
        WifiManager &wifi,
        StorageManager &storage,
        OpenSvrService &opensvr,
        OtaUpdater &ota
    );
    void loop();

private:
    bool requireAuth();
    void sendJsonError(int code, const String &msg);

    // Handlers
    void handleRoot();
    void handleCaptiveApi();
    void handleCaptiveRedirect();
    void handleNotFound();
    void handleStatus();
    void handleListFiles();
    void handleDownload();
    void handleUploadDone();
    void handleUploadChunk();
    void handleDelete();
    void handleMove();
    void handleMkdir();
    void handleSdRemount();
    void handleSdFormat();
    void handleGetSettings();
    void handlePostSettings();
    void handleWifiScan();
    void handleOtaCheck();
    void handleOtaGithub();
    void handleOtaUploadDone();
    void handleOtaUploadChunk();
    void handleTerminalStart();
    void handleTerminalStop();
    void handleTerminalBaud();
    void handleTerminalRead();
    void handleTerminalWrite();
    void handleReboot();

    WebServer server_{80};
    AppSettings *settings_ = nullptr;
    WifiManager *wifi_ = nullptr;
    StorageManager *storage_ = nullptr;
    OpenSvrService *opensvr_ = nullptr;
    OtaUpdater *ota_ = nullptr;

    // Upload state
    bool upload_ok_ = false;
    String upload_err_;
    String upload_final_name_;

    // OTA upload state
    bool ota_upload_ok_ = false;
    String ota_upload_err_;

    bool reboot_pending_ = false;
    uint32_t reboot_at_ms_ = 0;
};
