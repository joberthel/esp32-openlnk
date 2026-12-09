#pragma once

#include "app_settings.h"
#include "storage_manager.h"

#include <Arduino.h>
#include <openlnk_esp32.h>
#include <vector>

struct OpenSvrEvent {
    uint32_t uptime_ms;
    String text;
};

struct OpenSvrStatus {
    bool running = false;
    bool paused = false;
    bool terminal_mode = false;
    uint8_t link_state = 0;  // 0=DISCONNECTED, 1=SYNCING, 2=CONNECTED
    uint32_t current_baud = 9600;
    uint32_t max_baud = 115200;
    uint32_t frames_rx_ok = 0;
    uint32_t frames_rx_err = 0;
    uint32_t frames_tx_ok = 0;
    uint32_t keepalives_ok = 0;
    uint32_t baud_switches = 0;
    uint32_t last_activity_ms = 0;
    uint32_t terminal_rx_bytes = 0;
    uint32_t terminal_tx_bytes = 0;
};

class OpenSvrService {
public:
    bool begin(StorageManager &storage, const AppSettings &settings);
    bool applySettings(const AppSettings &settings);
    void pauseForOta();
    void resumeAfterOta();

    bool enterTerminalMode(uint32_t baud);
    bool exitTerminalMode();
    bool setTerminalBaud(uint32_t baud);
    bool isTerminalMode() const { return terminal_mode_; }
    uint32_t terminalBaud() const { return terminal_baud_; }
    size_t terminalRead(uint8_t *buf, size_t max_len);
    size_t terminalWrite(const uint8_t *buf, size_t len);

    OpenSvrStatus getStatus() const;
    std::vector<OpenSvrEvent> getRecentEvents() const;
    bool hadRecentActivity(uint32_t within_ms = 400) const;

private:
    static bool isValidBaud(uint32_t baud);
    bool startServerLocked(const AppSettings &settings);
    void stopServerLocked();
    void pushEvent(const char *event_name, uint32_t arg1, uint32_t arg2);

    static void onOpenlnkEvent(const char *event_name, uint32_t arg1, uint32_t arg2, void *user_data);

    StorageManager *storage_ = nullptr;
    AppSettings active_settings_{};
    olnk_transport_t transport_{};
    bool uart_initialized_ = false;
    bool paused_ = false;
    bool terminal_mode_ = false;
    uint32_t terminal_baud_ = 9600;
    uint32_t terminal_rx_bytes_ = 0;
    uint32_t terminal_tx_bytes_ = 0;

    mutable StaticSemaphore_t log_mutex_buf_{};
    mutable SemaphoreHandle_t log_mutex_ = nullptr;

    static constexpr size_t kMaxEvents = 24;
    OpenSvrEvent events_[kMaxEvents];
    size_t event_head_ = 0;
    size_t event_count_ = 0;
    volatile uint32_t last_activity_ms_ = 0;
};
