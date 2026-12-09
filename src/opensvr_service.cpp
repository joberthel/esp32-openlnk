#include "opensvr_service.h"
#include "config.h"

#include <string.h>

namespace {
// MUST live in static BSS (~9.4 KiB total) — never on a FreeRTOS task stack!
static olnk_esp32_uart_t g_uart;
static olnk_esp32_server_t g_server;

uint32_t baudIdxToRate(uint8_t idx) {
    static const uint32_t kRates[8] = {
        1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200
    };
    return (idx < 8U) ? kRates[idx] : 9600UL;
}
}  // namespace

bool OpenSvrService::begin(StorageManager &storage, const AppSettings &settings) {
    storage_ = &storage;
    active_settings_ = settings;

    if (log_mutex_ == nullptr) {
        log_mutex_ = xSemaphoreCreateMutexStatic(&log_mutex_buf_);
    }

    olnk_esp32_uart_cfg_t ucfg;
    olnk_esp32_uart_cfg_default(
        &ucfg,
        OPENSVR_UART_PORT,
        OPENSVR_UART_TX_PIN,
        OPENSVR_UART_RX_PIN
    );

    if (olnk_esp32_uart_init(&g_uart, &ucfg, nullptr, &transport_) != OLNK_OK) {
        Serial.println("[opensvr] ERROR: UART1 init failed!");
        return false;
    }
    uart_initialized_ = true;

    return startServerLocked(settings);
}

bool OpenSvrService::startServerLocked(const AppSettings &settings) {
    if (!uart_initialized_ || storage_ == nullptr) {
        return false;
    }

    olnk_esp32_server_cfg_t scfg;
    olnk_esp32_server_cfg_default(&scfg);
    scfg.max_baud_idx = SettingsStore::baudToOpenlnkIdx(settings.max_baud);
    scfg.local_requires_echo = settings.echo_pacing;
    scfg.idle_disconnect_ms = settings.idle_disconnect_ms;
    scfg.poll_timeout_ms = 10U;
    scfg.on_event = onOpenlnkEvent;
    scfg.on_event_user_data = this;

    if (olnk_esp32_server_init(
            &g_server,
            transport_,
            storage_->openlnkStorageOps(),
            &scfg) != OLNK_OK) {
        Serial.println("[opensvr] ERROR: Server init failed!");
        return false;
    }

    // 6 KiB stack gives generous headroom for SDSPI + mutex + event logging
    if (olnk_esp32_server_start_task(&g_server, "opensvr", 6144U, 5U, -1) != OLNK_OK) {
        Serial.println("[opensvr] ERROR: Failed to start FreeRTOS server task!");
        return false;
    }

    active_settings_ = settings;
    paused_ = false;
    Serial.printf("[opensvr] Server task running (max_baud=%lu, echo=%d, idle=%lu ms, ro=%d, drive=%c:)\n",
                  static_cast<unsigned long>(settings.max_baud),
                  settings.echo_pacing ? 1 : 0,
                  static_cast<unsigned long>(settings.idle_disconnect_ms),
                  settings.read_only ? 1 : 0,
                  settings.drive_letter);
    pushEvent("SERVER_START", settings.max_baud, static_cast<uint32_t>(settings.drive_letter));
    return true;
}

void OpenSvrService::stopServerLocked() {
    if (g_server.running || g_server.task_handle != nullptr) {
        olnk_esp32_server_stop(&g_server, 1500U);
    }
    if (uart_initialized_) {
        olnk_esp32_uart_flush_rx(&g_uart);
    }
}

bool OpenSvrService::isValidBaud(uint32_t baud) {
    static const uint32_t kRates[8] = {
        1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200
    };
    for (uint32_t r : kRates) {
        if (r == baud) {
            return true;
        }
    }
    return false;
}

bool OpenSvrService::applySettings(const AppSettings &settings) {
    if (!uart_initialized_ || storage_ == nullptr) {
        return false;
    }
    terminal_mode_ = false;
    stopServerLocked();
    storage_->setReadOnly(settings.read_only);
    storage_->setDriveLetter(settings.drive_letter);
    return startServerLocked(settings);
}

void OpenSvrService::pauseForOta() {
    if (paused_) {
        return;
    }
    paused_ = true;
    if (terminal_mode_) {
        terminal_mode_ = false;
        pushEvent("TERM_STOP", 0, 0);
    }
    stopServerLocked();
    pushEvent("OTA_PAUSE", 0, 0);
}

void OpenSvrService::resumeAfterOta() {
    if (!paused_) {
        return;
    }
    startServerLocked(active_settings_);
}

bool OpenSvrService::enterTerminalMode(uint32_t baud) {
    if (!uart_initialized_ || paused_ || !isValidBaud(baud)) {
        return false;
    }
    if (!terminal_mode_) {
        stopServerLocked();
        terminal_mode_ = true;
        terminal_rx_bytes_ = 0;
        terminal_tx_bytes_ = 0;
        pushEvent("TERM_START", baud, 0);
    }
    return setTerminalBaud(baud);
}

bool OpenSvrService::exitTerminalMode() {
    if (!terminal_mode_) {
        return true;
    }
    terminal_mode_ = false;
    if (uart_initialized_) {
        olnk_esp32_uart_flush_rx(&g_uart);
    }
    pushEvent("TERM_STOP", 0, 0);
    if (!paused_) {
        return startServerLocked(active_settings_);
    }
    return true;
}

bool OpenSvrService::setTerminalBaud(uint32_t baud) {
    if (!uart_initialized_ || !terminal_mode_ || paused_ || !isValidBaud(baud)) {
        return false;
    }
    if (g_uart.ops.wait_tx_done != nullptr) {
        g_uart.ops.wait_tx_done(g_uart.uart_port, 50U, g_uart.ops.ctx);
    }
    if (g_uart.ops.set_baudrate == nullptr ||
        g_uart.ops.set_baudrate(g_uart.uart_port, baud, g_uart.ops.ctx) != 0) {
        return false;
    }
    g_uart.current_baud = baud;
    terminal_baud_ = baud;
    olnk_esp32_uart_flush_rx(&g_uart);
    return true;
}

size_t OpenSvrService::terminalRead(uint8_t *buf, size_t max_len) {
    if (!uart_initialized_ || !terminal_mode_ || paused_ || buf == nullptr || max_len == 0) {
        return 0;
    }
    size_t to_read = max_len;
    if (g_uart.ops.rx_buffered_len != nullptr) {
        size_t avail = 0;
        if (g_uart.ops.rx_buffered_len(g_uart.uart_port, &avail, g_uart.ops.ctx) != 0 || avail == 0) {
            return 0;
        }
        if (avail < to_read) {
            to_read = avail;
        }
    }
    if (g_uart.ops.read_bytes == nullptr) {
        return 0;
    }
    int n = g_uart.ops.read_bytes(g_uart.uart_port, buf, to_read, 0U, g_uart.ops.ctx);
    if (n <= 0) {
        return 0;
    }
    last_activity_ms_ = millis();
    terminal_rx_bytes_ += static_cast<uint32_t>(n);
    return static_cast<size_t>(n);
}

size_t OpenSvrService::terminalWrite(const uint8_t *buf, size_t len) {
    if (!uart_initialized_ || !terminal_mode_ || paused_ || buf == nullptr || len == 0) {
        return 0;
    }
    if (g_uart.ops.write_bytes == nullptr) {
        return 0;
    }
    int n = g_uart.ops.write_bytes(g_uart.uart_port, buf, len, g_uart.ops.ctx);
    if (n <= 0) {
        return 0;
    }
    last_activity_ms_ = millis();
    terminal_tx_bytes_ += static_cast<uint32_t>(n);
    return static_cast<size_t>(n);
}

void OpenSvrService::onOpenlnkEvent(
    const char *event_name,
    uint32_t arg1,
    uint32_t arg2,
    void *user_data
) {
    auto *self = static_cast<OpenSvrService *>(user_data);
    if (self == nullptr || event_name == nullptr) {
        return;
    }

    self->last_activity_ms_ = millis();

    // Avoid spamming log ring buffer with every single RPC packet
    if (strcmp(event_name, "RPC") == 0) {
        return;
    }

    Serial.printf("[opensvr] %s (%lu, %lu)\n",
                  event_name,
                  static_cast<unsigned long>(arg1),
                  static_cast<unsigned long>(arg2));
    self->pushEvent(event_name, arg1, arg2);
}

void OpenSvrService::pushEvent(const char *event_name, uint32_t arg1, uint32_t arg2) {
    if (log_mutex_ == nullptr || xSemaphoreTake(log_mutex_, pdMS_TO_TICKS(50)) != pdTRUE) {
        return;
    }

    char buf[96];
    if (strcmp(event_name, "BAUD_SWITCH") == 0) {
        snprintf(buf, sizeof(buf), "Baud -> %lu bps", static_cast<unsigned long>(arg1));
    } else if (strcmp(event_name, "SERVER_START") == 0) {
        snprintf(buf, sizeof(buf), "Server ready (max %lu bps, %c:)",
                 static_cast<unsigned long>(arg1), static_cast<char>(arg2));
    } else if (strcmp(event_name, "TERM_START") == 0) {
        snprintf(buf, sizeof(buf), "Terminal mode (%lu bps)", static_cast<unsigned long>(arg1));
    } else if (strcmp(event_name, "TERM_STOP") == 0) {
        snprintf(buf, sizeof(buf), "Terminal mode stopped");
    } else if (arg1 == 0 && arg2 == 0) {
        snprintf(buf, sizeof(buf), "%s", event_name);
    } else {
        snprintf(buf, sizeof(buf), "%s (%lu, %lu)",
                 event_name, static_cast<unsigned long>(arg1), static_cast<unsigned long>(arg2));
    }

    events_[event_head_].uptime_ms = millis();
    events_[event_head_].text = String(buf);
    event_head_ = (event_head_ + 1) % kMaxEvents;
    if (event_count_ < kMaxEvents) {
        event_count_++;
    }

    xSemaphoreGive(log_mutex_);
}

OpenSvrStatus OpenSvrService::getStatus() const {
    OpenSvrStatus st;
    st.running = g_server.running;
    st.paused = paused_;
    st.terminal_mode = terminal_mode_;
    st.link_state = g_server.server.link.link_state;
    st.current_baud = terminal_mode_
                          ? terminal_baud_
                          : ((g_uart.current_baud > 0)
                                 ? g_uart.current_baud
                                 : baudIdxToRate(g_server.server.link.current_baud_idx));
    st.max_baud = active_settings_.max_baud;
    st.frames_rx_ok = g_server.server.link.frames_rx_ok;
    st.frames_rx_err = g_server.server.link.frames_rx_err;
    st.frames_tx_ok = g_server.server.link.frames_tx_ok;
    st.keepalives_ok = g_server.server.link.keepalives_ok;
    st.baud_switches = g_server.server.link.baud_switches;
    st.last_activity_ms = last_activity_ms_;
    st.terminal_rx_bytes = terminal_rx_bytes_;
    st.terminal_tx_bytes = terminal_tx_bytes_;
    return st;
}

std::vector<OpenSvrEvent> OpenSvrService::getRecentEvents() const {
    std::vector<OpenSvrEvent> out;
    if (log_mutex_ == nullptr || xSemaphoreTake(log_mutex_, pdMS_TO_TICKS(100)) != pdTRUE) {
        return out;
    }

    out.reserve(event_count_);
    size_t start = (event_count_ == kMaxEvents) ? event_head_ : 0;
    for (size_t i = 0; i < event_count_; ++i) {
        size_t idx = (start + i) % kMaxEvents;
        out.push_back(events_[idx]);
    }

    xSemaphoreGive(log_mutex_);
    return out;
}

bool OpenSvrService::hadRecentActivity(uint32_t within_ms) const {
    uint32_t last = last_activity_ms_;
    return last != 0 && (millis() - last) <= within_ms;
}
