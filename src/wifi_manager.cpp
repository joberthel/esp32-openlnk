#include "wifi_manager.h"
#include "config.h"

#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include "esp_netif.h"
#include "esp_wifi.h"

namespace {
DNSServer g_dns_server;
constexpr uint16_t kDnsPort = 53;
constexpr uint32_t kStaDropFallbackMs = 30000UL;
constexpr uint32_t kResetHoldMs = 5000UL;
bool g_events_registered = false;

void onWifiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
    switch (event) {
        case ARDUINO_EVENT_WIFI_AP_STACONNECTED:
            Serial.printf("[wifi] AP client connected (%02x:%02x:%02x:%02x:%02x:%02x)\n",
                          info.wifi_ap_staconnected.mac[0],
                          info.wifi_ap_staconnected.mac[1],
                          info.wifi_ap_staconnected.mac[2],
                          info.wifi_ap_staconnected.mac[3],
                          info.wifi_ap_staconnected.mac[4],
                          info.wifi_ap_staconnected.mac[5]);
            break;
        case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED:
            Serial.printf("[wifi] AP client disconnected (%02x:%02x:%02x:%02x:%02x:%02x, reason=%d)\n",
                          info.wifi_ap_stadisconnected.mac[0],
                          info.wifi_ap_stadisconnected.mac[1],
                          info.wifi_ap_stadisconnected.mac[2],
                          info.wifi_ap_stadisconnected.mac[3],
                          info.wifi_ap_stadisconnected.mac[4],
                          info.wifi_ap_stadisconnected.mac[5],
                          info.wifi_ap_stadisconnected.reason);
            break;
        case ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED:
            Serial.printf("[wifi] AP DHCP assigned IP: %s\n",
                          IPAddress(info.wifi_ap_staipassigned.ip.addr).toString().c_str());
            break;
        case ARDUINO_EVENT_WIFI_STA_GOT_IP:
            Serial.printf("[wifi] STA got IP: %s\n",
                          IPAddress(info.got_ip.ip_info.ip.addr).toString().c_str());
            break;
        default:
            break;
    }
}
}  // namespace

void WifiManager::begin(AppSettings &settings) {
    settings_ = &settings;

#if OPENLNK_RESET_BTN_PIN >= 0
    pinMode(OPENLNK_RESET_BTN_PIN, INPUT_PULLUP);
#endif

    if (!g_events_registered) {
        WiFi.onEvent(onWifiEvent);
        g_events_registered = true;
    }

    WiFi.persistent(false);
    WiFi.setAutoReconnect(true);

    if (settings.wifi_ssid[0] != '\0') {
        if (tryConnectSta(settings)) {
            return;
        }
        Serial.println("[wifi] STA connect failed, falling back to open AP mode");
    } else {
        Serial.println("[wifi] No WiFi configured, starting open AP mode");
    }

    startApMode(settings);
}

bool WifiManager::tryConnectSta(const AppSettings &settings) {
    if (dns_started_) {
        g_dns_server.stop();
        dns_started_ = false;
    }
    if (mdns_started_) {
        MDNS.end();
        mdns_started_ = false;
    }

    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(true);
    WiFi.setMinSecurity(WIFI_AUTH_WPA_PSK);
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
    WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
    WiFi.setHostname(settings.hostname);

    Serial.printf("[wifi] Connecting to SSID '%s'...\n", settings.wifi_ssid);
    WiFi.begin(settings.wifi_ssid, settings.wifi_pass);

    // Must be called AFTER WiFi.begin() once STA has started
    WiFi.setTxPower(OPENLNK_WIFI_TX_POWER);
    WiFi.setSleep(false);
    Serial.printf("[wifi] TX power set to %d (quarter-dBm)\n",
                  static_cast<int>(WiFi.getTxPower()));

    uint32_t half_timeout = WIFI_CONNECT_TIMEOUT_MS / 2UL;
    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start) < half_timeout) {
        delay(200);
    }

    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[wifi] Retrying with PMF disabled + WPA3 H2E compatibility...");
        wifi_config_t conf {};
        if (esp_wifi_get_config(WIFI_IF_STA, &conf) == ESP_OK) {
            conf.sta.pmf_cfg.capable = false;
            conf.sta.pmf_cfg.required = false;
            conf.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
            conf.sta.threshold.authmode = WIFI_AUTH_WPA_PSK;
            esp_wifi_disconnect();
            esp_wifi_set_config(WIFI_IF_STA, &conf);
            esp_wifi_connect();
        }
        uint32_t retry_start = millis();
        while (WiFi.status() != WL_CONNECTED && (millis() - retry_start) < half_timeout) {
            delay(200);
        }
    }

    if (WiFi.status() == WL_CONNECTED) {
        state_ = WifiModeState::STA_CONNECTED;
        sta_lost_since_ms_ = 0;
        Serial.printf("[wifi] Connected! IP: %s (BSSID %s, ch %d, RSSI %d dBm)\n",
                      WiFi.localIP().toString().c_str(),
                      WiFi.BSSIDstr().c_str(),
                      WiFi.channel(),
                      WiFi.RSSI());
        startMdns(settings.hostname);
        return true;
    }

    WiFi.disconnect(true);
    state_ = WifiModeState::DISCONNECTED;
    return false;
}

void WifiManager::startApMode(const AppSettings &settings) {
    if (mdns_started_) {
        MDNS.end();
        mdns_started_ = false;
    }

    // Prevent STA background scan/channel-hopping while SoftAP is active
    WiFi.setAutoReconnect(false);
    if (WiFi.STA.started()) {
        WiFi.disconnect(true, false);
    }

    // Use AP_STA so the Web UI can still scan nearby WiFi networks while serving AP clients
    WiFi.mode(WIFI_AP_STA);
    WiFi.setSleep(false);

    IPAddress ap_ip(192, 168, 4, 1);
    IPAddress ap_gw(192, 168, 4, 1);
    IPAddress ap_mask(255, 255, 255, 0);
    WiFi.softAPConfig(ap_ip, ap_gw, ap_mask);

    bool ok = false;
    if (strlen(DEFAULT_AP_PASSWORD) >= 8) {
        ok = WiFi.softAP(DEFAULT_AP_SSID, DEFAULT_AP_PASSWORD);
    } else {
        ok = WiFi.softAP(DEFAULT_AP_SSID);  // Open WiFi
    }

    if (ok) {
        WiFi.setTxPower(OPENLNK_WIFI_TX_POWER);
        WiFi.setSleep(false);
        Serial.printf("[wifi] AP TX power set to %d (quarter-dBm)\n",
                      static_cast<int>(WiFi.getTxPower()));
        // Advertise Captive Portal API URI via DHCP Option 114 (RFC 8910)
        static char kCaptiveUri[] = "http://192.168.4.1/api/captive";
        esp_netif_t *ap_netif = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
        if (ap_netif != nullptr) {
            esp_err_t stop_err = esp_netif_dhcps_stop(ap_netif);
            esp_err_t opt_err = esp_netif_dhcps_option(
                ap_netif,
                ESP_NETIF_OP_SET,
                ESP_NETIF_CAPTIVEPORTAL_URI,
                kCaptiveUri,
                strlen(kCaptiveUri)
            );
            esp_err_t start_err = esp_netif_dhcps_start(ap_netif);
            if (opt_err == ESP_OK && start_err == ESP_OK) {
                Serial.printf("[wifi] DHCP Option 114 (Captive Portal) active: %s\n", kCaptiveUri);
            } else {
                Serial.printf("[wifi] WARNING: DHCP Option 114 failed (stop=%d, opt=%d, start=%d)\n",
                              stop_err, opt_err, start_err);
            }
        }

        g_dns_server.setErrorReplyCode(DNSReplyCode::NoError);
        g_dns_server.start(kDnsPort, "*", ap_ip);
        dns_started_ = true;
        state_ = WifiModeState::AP_SETUP;
        Serial.printf("[wifi] Open AP started: SSID='%s' IP=%s\n",
                      DEFAULT_AP_SSID,
                      WiFi.softAPIP().toString().c_str());
        startMdns(settings.hostname);
    } else {
        state_ = WifiModeState::DISCONNECTED;
        Serial.println("[wifi] ERROR: Failed to start SoftAP");
    }
}

void WifiManager::startMdns(const char *hostname) {
    if (MDNS.begin(hostname)) {
        MDNS.addService("http", "tcp", 80);
        mdns_started_ = true;
        Serial.printf("[wifi] mDNS active: http://%s.local/\n", hostname);
    } else {
        Serial.println("[wifi] WARNING: mDNS start failed");
    }
}

void WifiManager::scheduleReconnect(uint32_t delay_ms) {
    reconnect_scheduled_ = true;
    reconnect_at_ms_ = millis() + delay_ms;
}

void WifiManager::pollResetButton() {
#if OPENLNK_RESET_BTN_PIN >= 0
    if (digitalRead(OPENLNK_RESET_BTN_PIN) == LOW) {
        if (reset_btn_pressed_ms_ == 0) {
            reset_btn_pressed_ms_ = millis();
        } else if ((millis() - reset_btn_pressed_ms_) >= kResetHoldMs) {
            Serial.println("[wifi] BOOT button held 5s — clearing WiFi credentials and rebooting...");
            if (settings_ != nullptr) {
                SettingsStore::clearWifi(*settings_);
            }
            delay(200);
            ESP.restart();
        }
    } else {
        reset_btn_pressed_ms_ = 0;
    }
#endif
}

void WifiManager::loop() {
    pollResetButton();

    if (dns_started_) {
        g_dns_server.processNextRequest();
    }

    if (reconnect_scheduled_ && static_cast<int32_t>(millis() - reconnect_at_ms_) >= 0) {
        reconnect_scheduled_ = false;
        if (settings_ != nullptr) {
            if (settings_->wifi_ssid[0] != '\0') {
                if (!tryConnectSta(*settings_)) {
                    startApMode(*settings_);
                }
            } else {
                startApMode(*settings_);
            }
        }
        return;
    }

    if (state_ == WifiModeState::STA_CONNECTED && (millis() - last_sta_check_ms_) >= 2000UL) {
        last_sta_check_ms_ = millis();
        if (WiFi.status() != WL_CONNECTED) {
            if (sta_lost_since_ms_ == 0) {
                sta_lost_since_ms_ = millis();
                Serial.println("[wifi] STA connection lost, retrying...");
                WiFi.reconnect();
            } else if ((millis() - sta_lost_since_ms_) >= kStaDropFallbackMs) {
                Serial.println("[wifi] STA unreachable for 30s, switching to AP fallback");
                if (settings_ != nullptr) {
                    startApMode(*settings_);
                }
            }
        } else {
            sta_lost_since_ms_ = 0;
        }
    }
}

String WifiManager::ipAddress() const {
    if (state_ == WifiModeState::STA_CONNECTED) {
        return WiFi.localIP().toString();
    }
    if (state_ == WifiModeState::AP_SETUP) {
        return WiFi.softAPIP().toString();
    }
    return "0.0.0.0";
}

String WifiManager::activeSsid() const {
    if (state_ == WifiModeState::STA_CONNECTED) {
        return WiFi.SSID();
    }
    if (state_ == WifiModeState::AP_SETUP) {
        return DEFAULT_AP_SSID;
    }
    return "";
}

int32_t WifiManager::rssi() const {
    if (state_ == WifiModeState::STA_CONNECTED) {
        return WiFi.RSSI();
    }
    return 0;
}
