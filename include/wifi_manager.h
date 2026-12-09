#pragma once

#include "app_settings.h"
#include <Arduino.h>

enum class WifiModeState {
    DISCONNECTED,
    STA_CONNECTED,
    AP_SETUP,
};

class WifiManager {
public:
    void begin(AppSettings &settings);
    void loop();

    WifiModeState state() const { return state_; }
    bool isApMode() const { return state_ == WifiModeState::AP_SETUP; }
    bool isStaConnected() const { return state_ == WifiModeState::STA_CONNECTED; }

    String ipAddress() const;
    String activeSsid() const;
    int32_t rssi() const;

    // Trigger asynchronous or immediate reconnect with updated settings
    void scheduleReconnect(uint32_t delay_ms = 800);

private:
    bool tryConnectSta(const AppSettings &settings);
    void startApMode(const AppSettings &settings);
    void startMdns(const char *hostname);
    void pollResetButton();

    AppSettings *settings_ = nullptr;
    WifiModeState state_ = WifiModeState::DISCONNECTED;
    bool mdns_started_ = false;
    bool dns_started_ = false;
    bool reconnect_scheduled_ = false;
    uint32_t reconnect_at_ms_ = 0;
    uint32_t last_sta_check_ms_ = 0;
    uint32_t sta_lost_since_ms_ = 0;
    bool sta_rescan_attempted_ = false;
    uint32_t reset_btn_pressed_ms_ = 0;
};
