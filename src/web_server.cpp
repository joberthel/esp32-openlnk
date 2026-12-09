#include "web_server.h"
#include "config.h"
#include "web_ui.h"

#include <ArduinoJson.h>
#include <WiFi.h>
#include <algorithm>
#include <mbedtls/base64.h>

void WebUiServer::begin(
    AppSettings &settings,
    WifiManager &wifi,
    StorageManager &storage,
    OpenLnkService &openlnk,
    OtaUpdater &ota
) {
    settings_ = &settings;
    wifi_ = &wifi;
    storage_ = &storage;
    openlnk_ = &openlnk;
    ota_ = &ota;

    server_.on("/", HTTP_GET, [this]() { handleRoot(); });

    // Captive portal probe & RFC 8908 API endpoints
    server_.on("/api/captive", HTTP_GET, [this]() { handleCaptiveApi(); });
    server_.on("/generate_204", HTTP_GET, [this]() { handleCaptiveRedirect(); });
    server_.on("/gen_204", HTTP_GET, [this]() { handleCaptiveRedirect(); });
    server_.on("/hotspot-detect.html", HTTP_GET, [this]() { handleCaptiveRedirect(); });
    server_.on("/library/test/success.html", HTTP_GET, [this]() { handleCaptiveRedirect(); });
    server_.on("/ncsi.txt", HTTP_GET, [this]() { handleCaptiveRedirect(); });
    server_.on("/connecttest.txt", HTTP_GET, [this]() { handleCaptiveRedirect(); });
    server_.on("/redirect", HTTP_GET, [this]() { handleCaptiveRedirect(); });
    server_.on("/fwlink", HTTP_GET, [this]() { handleCaptiveRedirect(); });
    server_.on("/canonical.html", HTTP_GET, [this]() { handleCaptiveRedirect(); });
    server_.on("/success.txt", HTTP_GET, [this]() { handleCaptiveRedirect(); });
    server_.on("/mobile/status.php", HTTP_GET, [this]() { handleCaptiveRedirect(); });

    // REST API
    server_.on("/api/status", HTTP_GET, [this]() { handleStatus(); });
    server_.on("/api/files", HTTP_GET, [this]() { handleListFiles(); });
    server_.on("/api/download", HTTP_GET, [this]() { handleDownload(); });
    server_.on(
        "/api/upload",
        HTTP_POST,
        [this]() { handleUploadDone(); },
        [this]() { handleUploadChunk(); }
    );
    server_.on("/api/delete", HTTP_POST, [this]() { handleDelete(); });
    server_.on("/api/move", HTTP_POST, [this]() { handleMove(); });
    server_.on("/api/mkdir", HTTP_POST, [this]() { handleMkdir(); });
    server_.on("/api/sd/remount", HTTP_POST, [this]() { handleSdRemount(); });
    server_.on("/api/sd/format", HTTP_POST, [this]() { handleSdFormat(); });

    server_.on("/api/settings", HTTP_GET, [this]() { handleGetSettings(); });
    server_.on("/api/settings", HTTP_POST, [this]() { handlePostSettings(); });
    server_.on("/api/wifi/scan", HTTP_GET, [this]() { handleWifiScan(); });

    server_.on("/api/ota/check", HTTP_GET, [this]() { handleOtaCheck(); });
    server_.on("/api/ota/github", HTTP_POST, [this]() { handleOtaGithub(); });
    server_.on(
        "/api/ota/upload",
        HTTP_POST,
        [this]() { handleOtaUploadDone(); },
        [this]() { handleOtaUploadChunk(); }
    );
    server_.on("/api/terminal/start", HTTP_POST, [this]() { handleTerminalStart(); });
    server_.on("/api/terminal/stop", HTTP_POST, [this]() { handleTerminalStop(); });
    server_.on("/api/terminal/baud", HTTP_POST, [this]() { handleTerminalBaud(); });
    server_.on("/api/terminal/read", HTTP_GET, [this]() { handleTerminalRead(); });
    server_.on("/api/terminal/write", HTTP_POST, [this]() { handleTerminalWrite(); });
    server_.on("/api/reboot", HTTP_POST, [this]() { handleReboot(); });

    server_.onNotFound([this]() { handleNotFound(); });
    const char *header_keys[] = {"If-None-Match"};
    server_.collectHeaders(header_keys, 1);
    server_.begin();
    Serial.println("[web] HTTP server listening on port 80");
}

void WebUiServer::loop() {
    server_.handleClient();
    if (reboot_pending_ && static_cast<int32_t>(millis() - reboot_at_ms_) >= 0) {
        delay(100);
        ESP.restart();
    }
}

bool WebUiServer::requireAuth() {
    if (strlen(WEB_AUTH_PASSWORD) == 0) {
        return true;
    }
    if (!server_.authenticate(WEB_AUTH_USER, WEB_AUTH_PASSWORD)) {
        server_.requestAuthentication(BASIC_AUTH, "ESP32 OpenLNK");
        return false;
    }
    return true;
}

void WebUiServer::sendJsonError(int code, const String &msg) {
    JsonDocument doc;
    doc["error"] = msg;
    String out;
    serializeJson(doc, out);
    server_.send(code, "application/json", out);
}

void WebUiServer::handleRoot() {
    if (wifi_ != nullptr && wifi_->isApMode()) {
        String host = server_.hostHeader();
        int colon = host.indexOf(':');
        if (colon >= 0) {
            host = host.substring(0, colon);
        }
        String mdns_host = String(settings_->hostname) + ".local";
        if (host.length() > 0 && host != wifi_->ipAddress() && !host.equalsIgnoreCase(mdns_host)) {
            handleCaptiveRedirect();
            return;
        }
    }
    if (!requireAuth()) {
        return;
    }
    String etag = String("\"openlnk-") + FW_VERSION + "-" +
                  String(static_cast<unsigned long>(WEB_UI_HTML_GZ_LEN)) + "\"";
    if (server_.header("If-None-Match") == etag) {
        server_.sendHeader("ETag", etag);
        server_.sendHeader("Cache-Control", "no-cache");
        server_.send(304, "text/plain", "");
        return;
    }

    server_.setContentLength(WEB_UI_HTML_GZ_LEN);
    server_.sendHeader("Content-Encoding", "gzip");
    server_.sendHeader("ETag", etag);
    server_.sendHeader("Cache-Control", "no-cache");
    server_.send(200, "text/html; charset=utf-8", "");

    WiFiClient client = server_.client();
    client.setNoDelay(true);
    size_t offset = 0;
    uint32_t last_progress = millis();
    while (offset < WEB_UI_HTML_GZ_LEN && client.connected()) {
        size_t chunk = WEB_UI_HTML_GZ_LEN - offset;
        if (chunk > 1436U) {
            chunk = 1436U;
        }
        size_t written = client.write(WEB_UI_HTML_GZ + offset, chunk);
        if (written > 0U) {
            offset += written;
            last_progress = millis();
        } else {
            if ((millis() - last_progress) > 5000UL) {
                Serial.printf("[web] UI stream timeout at %u/%u bytes\n",
                              static_cast<unsigned>(offset),
                              static_cast<unsigned>(WEB_UI_HTML_GZ_LEN));
                break;
            }
            delay(5);
        }
        delay(1);
    }
}

void WebUiServer::handleCaptiveApi() {
    server_.sendHeader("Cache-Control", "private, no-store");
    if (wifi_ != nullptr && wifi_->isApMode()) {
        String body = String("{\"captive\":true,\"user-portal-url\":\"http://") +
                      wifi_->ipAddress() + "/\"}";
        server_.send(200, "application/captive+json", body);
        return;
    }
    server_.send(200, "application/captive+json", "{\"captive\":false}");
}

void WebUiServer::handleCaptiveRedirect() {
    if (wifi_ != nullptr && wifi_->isApMode()) {
        server_.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
        server_.sendHeader("Pragma", "no-cache");
        server_.sendHeader("Location", String("http://") + wifi_->ipAddress() + "/", true);
        server_.send(302, "text/plain", "");
        return;
    }
    server_.send(204, "text/plain", "");
}

void WebUiServer::handleNotFound() {
    if (wifi_ != nullptr && wifi_->isApMode()) {
        handleCaptiveRedirect();
        return;
    }
    sendJsonError(404, "Not found");
}

void WebUiServer::handleStatus() {
    if (!requireAuth()) {
        return;
    }

    StorageStats sd = storage_->getStats();
    OpenLnkStatus srv = openlnk_->getStatus();
    auto events = openlnk_->getRecentEvents();

    JsonDocument doc;
    doc["fw_version"] = FW_VERSION;
    doc["uptime_ms"] = millis();
    doc["heap_free"] = ESP.getFreeHeap();

    JsonObject w = doc["wifi"].to<JsonObject>();
    w["mode"] = wifi_->isStaConnected() ? "sta" : (wifi_->isApMode() ? "ap" : "off");
    w["ssid"] = wifi_->activeSsid();
    w["ip"] = wifi_->ipAddress();
    w["rssi"] = wifi_->rssi();
    w["hostname"] = settings_->hostname;

    JsonObject s = doc["sd"].to<JsonObject>();
    s["backend"] = (sd.backend == StorageBackend::SD_CARD)
                       ? "sd"
                       : ((sd.backend == StorageBackend::INTERNAL_FLASH) ? "flash" : "none");
    s["health"] = (sd.health == SdHealth::READY)
                      ? "ready"
                      : ((sd.health == SdHealth::NOT_FAT16) ? "not_fat16" : "no_card");
    s["card_present"] = sd.card_present;
    s["fat16_ready"] = sd.fat16_ready;
    s["read_only"] = sd.read_only;
    s["card_bytes"] = sd.card_bytes;
    s["total_bytes"] = sd.volume_total_bytes;
    s["free_bytes"] = sd.volume_free_bytes;
    s["label"] = sd.volume_label;
    s["filesystem"] = sd.filesystem_type;
    char drv_buf[2] = {sd.drive_letter, '\0'};
    s["drive_letter"] = drv_buf;

    JsonObject o = doc["openlnk"].to<JsonObject>();
    o["running"] = srv.running;
    o["paused"] = srv.paused;
    o["terminal_mode"] = srv.terminal_mode;
    o["link_state"] = srv.link_state;
    o["current_baud"] = srv.current_baud;
    o["max_baud"] = srv.max_baud;
    o["frames_rx_ok"] = srv.frames_rx_ok;
    o["frames_rx_err"] = srv.frames_rx_err;
    o["frames_tx_ok"] = srv.frames_tx_ok;
    o["keepalives_ok"] = srv.keepalives_ok;
    o["baud_switches"] = srv.baud_switches;
    o["terminal_rx_bytes"] = srv.terminal_rx_bytes;
    o["terminal_tx_bytes"] = srv.terminal_tx_bytes;

    JsonArray ev_arr = o["events"].to<JsonArray>();
    for (const auto &ev : events) {
        JsonObject item = ev_arr.add<JsonObject>();
        item["t"] = ev.uptime_ms;
        item["msg"] = ev.text;
    }

    const ReleaseCheckResult &rc = ota_->lastCheck();
    JsonObject u = doc["ota"].to<JsonObject>();
    u["auto_update"] = settings_->auto_update;
    u["updating"] = ota_->isUpdating();
    u["checked"] = rc.checked;
    u["ok"] = rc.ok;
    u["update_available"] = rc.update_available;
    u["latest_version"] = rc.latest_version;
    u["asset_url"] = rc.asset_url;
    u["asset_size"] = rc.asset_size;
    u["error"] = rc.error;

    String out;
    serializeJson(doc, out);
    server_.send(200, "application/json", out);
}

void WebUiServer::handleListFiles() {
    if (!requireAuth()) {
        return;
    }

    String path = server_.hasArg("path") ? server_.arg("path") : "/";
    std::vector<FileEntry> entries;
    String err;
    if (!storage_->listDirectory(path, entries, err)) {
        sendJsonError(400, err);
        return;
    }

    JsonDocument doc;
    doc["path"] = path;
    JsonArray arr = doc["entries"].to<JsonArray>();
    for (const auto &e : entries) {
        JsonObject item = arr.add<JsonObject>();
        item["name"] = e.name;
        item["is_dir"] = e.is_dir;
        item["size"] = e.size;
    }

    String out;
    serializeJson(doc, out);
    server_.send(200, "application/json", out);
}

void WebUiServer::handleDownload() {
    if (!requireAuth()) {
        return;
    }

    String path = server_.hasArg("path") ? server_.arg("path") : "";
    FILE *fp = nullptr;
    uint64_t fsize = 0;
    String err;
    if (!storage_->beginDownload(path, &fp, &fsize, err)) {
        sendJsonError(404, err);
        return;
    }

    int slash = path.lastIndexOf('/');
    String fname = (slash >= 0) ? path.substring(slash + 1) : path;
    fname.replace("\"", "");

    server_.setContentLength(static_cast<size_t>(fsize));
    server_.sendHeader("Content-Disposition", String("attachment; filename=\"") + fname + "\"");
    server_.send(200, "application/octet-stream", "");

    WiFiClient client = server_.client();
    uint8_t buf[2048];
    while (client.connected()) {
        size_t n = fread(buf, 1, sizeof(buf), fp);
        if (n == 0) {
            break;
        }
        size_t sent = 0;
        while (sent < n && client.connected()) {
            size_t w = client.write(buf + sent, n - sent);
            if (w == 0) {
                delay(1);
                continue;
            }
            sent += w;
        }
    }

    storage_->endDownload(fp);
}

void WebUiServer::handleUploadChunk() {
    HTTPUpload &upload = server_.upload();
    if (upload.status == UPLOAD_FILE_START) {
        upload_ok_ = false;
        upload_err_ = "";
        upload_final_name_ = "";

        if (strlen(WEB_AUTH_PASSWORD) > 0 && !server_.authenticate(WEB_AUTH_USER, WEB_AUTH_PASSWORD)) {
            upload_err_ = "Unauthorized";
            return;
        }

        String dir = server_.hasArg("path") ? server_.arg("path") : "/";
        upload_ok_ = storage_->beginUpload(dir, upload.filename, upload_final_name_, upload_err_);
        if (upload_ok_) {
            Serial.printf("[web] Upload start: '%s' -> '%s' in '%s'\n",
                          upload.filename.c_str(),
                          upload_final_name_.c_str(),
                          dir.c_str());
        }
    } else if (upload.status == UPLOAD_FILE_WRITE) {
        if (upload_ok_) {
            upload_ok_ = storage_->writeUploadChunk(upload.buf, upload.currentSize, upload_err_);
        }
    } else if (upload.status == UPLOAD_FILE_END) {
        String end_err;
        bool ok = storage_->endUpload(!upload_ok_, end_err);
        if (upload_ok_ && !ok) {
            upload_ok_ = false;
            upload_err_ = end_err;
        }
        Serial.printf("[web] Upload end: ok=%d (%u bytes)\n",
                      upload_ok_ ? 1 : 0,
                      static_cast<unsigned>(upload.totalSize));
    } else if (upload.status == UPLOAD_FILE_ABORTED) {
        String end_err;
        storage_->endUpload(true, end_err);
        upload_ok_ = false;
        upload_err_ = "Upload aborted";
    }
}

void WebUiServer::handleUploadDone() {
    if (!requireAuth()) {
        return;
    }
    if (!upload_ok_) {
        sendJsonError(500, upload_err_.length() ? upload_err_ : "Upload failed");
        return;
    }
    JsonDocument doc;
    doc["ok"] = true;
    doc["filename"] = upload_final_name_;
    String out;
    serializeJson(doc, out);
    server_.send(200, "application/json", out);
}

void WebUiServer::handleDelete() {
    if (!requireAuth()) {
        return;
    }

    JsonDocument doc;
    if (deserializeJson(doc, server_.arg("plain"))) {
        sendJsonError(400, "Invalid JSON");
        return;
    }
    String path = doc["path"] | "";
    String err;
    if (!storage_->deletePath(path, err)) {
        sendJsonError(400, err);
        return;
    }
    server_.send(200, "application/json", "{\"ok\":true}");
}

void WebUiServer::handleMove() {
    if (!requireAuth()) {
        return;
    }

    JsonDocument doc;
    if (deserializeJson(doc, server_.arg("plain"))) {
        sendJsonError(400, "Invalid JSON");
        return;
    }
    String from = doc["from"] | "";
    String to = doc["to"] | "";
    String err;
    if (!storage_->movePath(from, to, err)) {
        sendJsonError(400, err);
        return;
    }
    server_.send(200, "application/json", "{\"ok\":true}");
}

void WebUiServer::handleMkdir() {
    if (!requireAuth()) {
        return;
    }

    JsonDocument doc;
    if (deserializeJson(doc, server_.arg("plain"))) {
        sendJsonError(400, "Invalid JSON");
        return;
    }
    String path = doc["path"] | "";
    String err;
    if (!storage_->createDirectory(path, err)) {
        sendJsonError(400, err);
        return;
    }
    server_.send(200, "application/json", "{\"ok\":true}");
}

void WebUiServer::handleSdRemount() {
    if (!requireAuth()) {
        return;
    }
    bool ok = storage_->reinitCard(settings_->drive_letter, settings_->read_only);
    if (!ok) {
        sendJsonError(500, "No SD card detected");
        return;
    }
    server_.send(200, "application/json", "{\"ok\":true}");
}

void WebUiServer::handleSdFormat() {
    if (!requireAuth()) {
        return;
    }

    JsonDocument doc;
    if (deserializeJson(doc, server_.arg("plain")) || !(doc["confirm"] | false)) {
        sendJsonError(400, "Confirmation required");
        return;
    }

    const char *lbl = doc["label"] | settings_->volume_label;
    uint32_t size_mb = doc["size_mb"] | 0U;
    String err;
    if (!storage_->formatAsFat16(lbl, err, size_mb)) {
        sendJsonError(500, err);
        return;
    }

    SettingsStore::sanitizeVolumeLabel(lbl, settings_->volume_label);
    SettingsStore::save(*settings_);
    server_.send(200, "application/json", "{\"ok\":true}");
}

void WebUiServer::handleGetSettings() {
    if (!requireAuth()) {
        return;
    }

    JsonDocument doc;
    doc["wifi_ssid"] = settings_->wifi_ssid;
    doc["wifi_pass_set"] = (settings_->wifi_pass[0] != '\0');
    doc["hostname"] = settings_->hostname;
    doc["max_baud"] = settings_->max_baud;
    doc["echo_pacing"] = settings_->echo_pacing;
    doc["idle_disconnect_ms"] = settings_->idle_disconnect_ms;
    doc["read_only"] = settings_->read_only;
    char drv_buf[2] = {settings_->drive_letter, '\0'};
    doc["drive_letter"] = drv_buf;
    doc["volume_label"] = settings_->volume_label;
    doc["auto_update"] = settings_->auto_update;
    doc["github_repo"] = settings_->github_repo;

    String out;
    serializeJson(doc, out);
    server_.send(200, "application/json", out);
}

void WebUiServer::handlePostSettings() {
    if (!requireAuth()) {
        return;
    }

    JsonDocument doc;
    if (deserializeJson(doc, server_.arg("plain"))) {
        sendJsonError(400, "Invalid JSON");
        return;
    }

    bool wifi_changed = false;
    bool dos_changed = false;
    bool label_changed = false;
    bool auto_update_enabled_now = false;

    if (doc["wifi_ssid"].is<const char *>()) {
        const char *ssid = doc["wifi_ssid"].as<const char *>();
        if (strcmp(settings_->wifi_ssid, ssid) != 0) {
            strncpy(settings_->wifi_ssid, ssid, sizeof(settings_->wifi_ssid) - 1);
            settings_->wifi_ssid[sizeof(settings_->wifi_ssid) - 1] = '\0';
            wifi_changed = true;
        }
    }
    if (doc["wifi_pass"].is<const char *>()) {
        const char *pass = doc["wifi_pass"].as<const char *>();
        strncpy(settings_->wifi_pass, pass, sizeof(settings_->wifi_pass) - 1);
        settings_->wifi_pass[sizeof(settings_->wifi_pass) - 1] = '\0';
        wifi_changed = true;
    }
    if (doc["hostname"].is<const char *>()) {
        char clean_host[33] = {0};
        SettingsStore::sanitizeHostname(doc["hostname"].as<const char *>(), clean_host, sizeof(clean_host));
        if (strcmp(settings_->hostname, clean_host) != 0) {
            strncpy(settings_->hostname, clean_host, sizeof(settings_->hostname) - 1);
            wifi_changed = true;
        }
    }

    if (doc["max_baud"].is<uint32_t>()) {
        uint32_t b = SettingsStore::normalizeBaud(doc["max_baud"].as<uint32_t>());
        if (b != settings_->max_baud) {
            settings_->max_baud = b;
            dos_changed = true;
        }
    }
    if (doc["echo_pacing"].is<bool>()) {
        bool e = doc["echo_pacing"].as<bool>();
        if (e != settings_->echo_pacing) {
            settings_->echo_pacing = e;
            dos_changed = true;
        }
    }
    if (doc["idle_disconnect_ms"].is<uint32_t>()) {
        uint32_t idle = doc["idle_disconnect_ms"].as<uint32_t>();
        if (idle > 600000UL) {
            idle = 600000UL;
        }
        if (idle != settings_->idle_disconnect_ms) {
            settings_->idle_disconnect_ms = idle;
            dos_changed = true;
        }
    }
    if (doc["read_only"].is<bool>()) {
        bool ro = doc["read_only"].as<bool>();
        if (ro != settings_->read_only) {
            settings_->read_only = ro;
            dos_changed = true;
        }
    }
    if (doc["drive_letter"].is<const char *>()) {
        const char *dl = doc["drive_letter"].as<const char *>();
        if (dl[0] != '\0') {
            char c = SettingsStore::normalizeDriveLetter(dl[0]);
            if (c != settings_->drive_letter) {
                settings_->drive_letter = c;
                dos_changed = true;
            }
        }
    }
    if (doc["volume_label"].is<const char *>()) {
        char clean_lbl[12] = {0};
        SettingsStore::sanitizeVolumeLabel(doc["volume_label"].as<const char *>(), clean_lbl);
        if (strcmp(settings_->volume_label, clean_lbl) != 0) {
            strncpy(settings_->volume_label, clean_lbl, sizeof(settings_->volume_label) - 1);
            settings_->volume_label[sizeof(settings_->volume_label) - 1] = '\0';
            label_changed = true;
        }
    }

    if (doc["auto_update"].is<bool>()) {
        bool au = doc["auto_update"].as<bool>();
        if (au && !settings_->auto_update) {
            auto_update_enabled_now = true;
        }
        settings_->auto_update = au;
    }
    if (doc["github_repo"].is<const char *>()) {
        const char *repo = doc["github_repo"].as<const char *>();
        if (strchr(repo, '/') != nullptr) {
            strncpy(settings_->github_repo, repo, sizeof(settings_->github_repo) - 1);
            settings_->github_repo[sizeof(settings_->github_repo) - 1] = '\0';
        }
    }

    if (!SettingsStore::save(*settings_)) {
        sendJsonError(500, "Failed to save NVS settings");
        return;
    }

    if (label_changed && storage_->isCardPresent()) {
        String err;
        storage_->setVolumeLabel(settings_->volume_label, err);
    }

    if (dos_changed) {
        openlnk_->applySettings(*settings_);
    }

    if (auto_update_enabled_now) {
        ota_->scheduleAutoCheck(1500);
    }

    if (wifi_changed) {
        wifi_->scheduleReconnect(800);
    }

    server_.send(200, "application/json", "{\"ok\":true}");
}

void WebUiServer::handleWifiScan() {
    if (!requireAuth()) {
        return;
    }

    int n = WiFi.scanNetworks(false, false);
    JsonDocument doc;
    JsonArray arr = doc["networks"].to<JsonArray>();
    if (n > 0) {
        int limit = std::min(n, 20);
        for (int i = 0; i < limit; ++i) {
            String ssid = WiFi.SSID(i);
            if (ssid.length() == 0) {
                continue;
            }
            JsonObject item = arr.add<JsonObject>();
            item["ssid"] = ssid;
            item["rssi"] = WiFi.RSSI(i);
            item["enc"] = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
        }
    }
    WiFi.scanDelete();

    String out;
    serializeJson(doc, out);
    server_.send(200, "application/json", out);
}

void WebUiServer::handleOtaCheck() {
    if (!requireAuth()) {
        return;
    }

    ReleaseCheckResult res;
    ota_->checkGithubRelease(res);

    JsonDocument doc;
    doc["ok"] = res.ok;
    doc["update_available"] = res.update_available;
    doc["current_version"] = res.current_version;
    doc["latest_version"] = res.latest_version;
    doc["asset_url"] = res.asset_url;
    doc["release_url"] = res.release_url;
    doc["asset_size"] = res.asset_size;
    doc["error"] = res.error;

    String out;
    serializeJson(doc, out);
    server_.send(200, "application/json", out);
}

void WebUiServer::handleOtaGithub() {
    if (!requireAuth()) {
        return;
    }

    JsonDocument doc;
    if (deserializeJson(doc, server_.arg("plain"))) {
        sendJsonError(400, "Invalid JSON");
        return;
    }
    String url = doc["url"] | "";
    if (url.length() == 0) {
        url = ota_->lastCheck().asset_url;
    }
    if (url.length() == 0 || !url.startsWith("https://")) {
        sendJsonError(400, "Invalid download URL");
        return;
    }

    ota_->scheduleGithubInstall(url);
    server_.send(200, "application/json", "{\"ok\":true}");
}

void WebUiServer::handleOtaUploadChunk() {
    HTTPUpload &upload = server_.upload();
    if (upload.status == UPLOAD_FILE_START) {
        ota_upload_ok_ = false;
        ota_upload_err_ = "";
        if (strlen(WEB_AUTH_PASSWORD) > 0 && !server_.authenticate(WEB_AUTH_USER, WEB_AUTH_PASSWORD)) {
            ota_upload_err_ = "Unauthorized";
            return;
        }
        ota_upload_ok_ = ota_->beginWebUpload(0, ota_upload_err_);
    } else if (upload.status == UPLOAD_FILE_WRITE) {
        if (ota_upload_ok_) {
            ota_upload_ok_ = ota_->writeWebUploadChunk(upload.buf, upload.currentSize, ota_upload_err_);
        }
    } else if (upload.status == UPLOAD_FILE_END) {
        String end_err;
        bool ok = ota_->endWebUpload(!ota_upload_ok_, end_err);
        if (ota_upload_ok_ && !ok) {
            ota_upload_ok_ = false;
            ota_upload_err_ = end_err;
        }
    } else if (upload.status == UPLOAD_FILE_ABORTED) {
        String end_err;
        ota_->endWebUpload(true, end_err);
        ota_upload_ok_ = false;
        ota_upload_err_ = "OTA upload aborted";
    }
}

void WebUiServer::handleOtaUploadDone() {
    if (!requireAuth()) {
        return;
    }
    if (!ota_upload_ok_) {
        sendJsonError(500, ota_upload_err_.length() ? ota_upload_err_ : "OTA failed");
        return;
    }
    server_.send(200, "application/json", "{\"ok\":true}");
}

void WebUiServer::handleTerminalStart() {
    if (!requireAuth()) {
        return;
    }

    uint32_t baud = 9600;
    if (server_.hasArg("plain") && server_.arg("plain").length() > 0) {
        JsonDocument doc;
        if (!deserializeJson(doc, server_.arg("plain"))) {
            baud = doc["baud"] | 9600UL;
        }
    }

    if (!openlnk_->enterTerminalMode(baud)) {
        sendJsonError(409, "Unable to enter terminal mode (invalid baud or OTA in progress)");
        return;
    }

    JsonDocument res;
    res["ok"] = true;
    res["active"] = true;
    res["baud"] = openlnk_->terminalBaud();
    String out;
    serializeJson(res, out);
    server_.send(200, "application/json", out);
}

void WebUiServer::handleTerminalStop() {
    if (!requireAuth()) {
        return;
    }
    openlnk_->exitTerminalMode();
    server_.send(200, "application/json", "{\"ok\":true,\"active\":false}");
}

void WebUiServer::handleTerminalBaud() {
    if (!requireAuth()) {
        return;
    }
    JsonDocument doc;
    if (deserializeJson(doc, server_.arg("plain"))) {
        sendJsonError(400, "Invalid JSON");
        return;
    }
    uint32_t baud = doc["baud"] | 0UL;
    if (!openlnk_->setTerminalBaud(baud)) {
        sendJsonError(400, "Invalid baud rate or terminal mode inactive");
        return;
    }
    JsonDocument res;
    res["ok"] = true;
    res["baud"] = openlnk_->terminalBaud();
    String out;
    serializeJson(res, out);
    server_.send(200, "application/json", out);
}

void WebUiServer::handleTerminalRead() {
    if (!requireAuth()) {
        return;
    }
    server_.sendHeader("Cache-Control", "no-store");

    OpenLnkStatus srv = openlnk_->getStatus();
    JsonDocument res;
    res["active"] = srv.terminal_mode;
    res["baud"] = srv.terminal_mode ? openlnk_->terminalBaud() : 0;
    res["rx_bytes"] = srv.terminal_rx_bytes;
    res["tx_bytes"] = srv.terminal_tx_bytes;

    if (!srv.terminal_mode) {
        res["data"] = "";
        String out;
        serializeJson(res, out);
        server_.send(200, "application/json", out);
        return;
    }

    uint8_t rx_buf[1024];
    size_t got = openlnk_->terminalRead(rx_buf, sizeof(rx_buf));
    if (got > 0) {
        unsigned char b64_buf[1400];
        size_t b64_len = 0;
        if (mbedtls_base64_encode(b64_buf, sizeof(b64_buf) - 1, &b64_len, rx_buf, got) == 0) {
            b64_buf[b64_len] = '\0';
            res["data"] = reinterpret_cast<const char *>(b64_buf);
        } else {
            res["data"] = "";
        }
    } else {
        res["data"] = "";
    }

    String out;
    serializeJson(res, out);
    server_.send(200, "application/json", out);
}

void WebUiServer::handleTerminalWrite() {
    if (!requireAuth()) {
        return;
    }
    if (!openlnk_->isTerminalMode()) {
        sendJsonError(409, "Terminal mode is not active");
        return;
    }

    JsonDocument doc;
    if (deserializeJson(doc, server_.arg("plain"))) {
        sendJsonError(400, "Invalid JSON");
        return;
    }

    size_t written = 0;
    if (doc["data"].is<const char *>()) {
        const char *b64 = doc["data"] | "";
        size_t b64_len = strlen(b64);
        if (b64_len > 0) {
            uint8_t raw[512];
            size_t raw_len = 0;
            if (mbedtls_base64_decode(raw, sizeof(raw), &raw_len,
                                      reinterpret_cast<const unsigned char *>(b64),
                                      b64_len) != 0) {
                sendJsonError(400, "Invalid base64 payload");
                return;
            }
            if (raw_len > 0) {
                written = openlnk_->terminalWrite(raw, raw_len);
            }
        }
    } else if (doc["text"].is<const char *>()) {
        const char *txt = doc["text"] | "";
        size_t txt_len = strlen(txt);
        if (txt_len > 0) {
            written = openlnk_->terminalWrite(reinterpret_cast<const uint8_t *>(txt), txt_len);
        }
    } else {
        sendJsonError(400, "Missing data or text field");
        return;
    }

    JsonDocument res;
    res["ok"] = true;
    res["written"] = written;
    String out;
    serializeJson(res, out);
    server_.send(200, "application/json", out);
}

void WebUiServer::handleReboot() {
    if (!requireAuth()) {
        return;
    }
    server_.send(200, "application/json", "{\"ok\":true}");
    reboot_pending_ = true;
    reboot_at_ms_ = millis() + 500;
}
