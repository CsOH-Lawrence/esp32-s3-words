// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <string>
#include <atomic>
#include "net_request.hpp"

#include "esp_err.h"
#include "esp_event.h"

namespace vocab {

struct ApInfo {
    char ssid[33];
    int8_t rssi;
    uint8_t secure;
};

class Net {
public:
    static Net &get();

    esp_err_t begin(bool enabled = true);
    esp_err_t setEnabled(bool enabled);
    bool enabled() const { return radioEnabled_; }
    bool connected() const { return connected_; }
    bool connectedTo(const char *ssid) const;
    int rssi() const;
    const char *ip() const { return ip_; }
    bool connect(const char *ssid, const char *pass, uint32_t *requestToken = nullptr);
    void disconnect();
    bool isCurrentRequest(uint32_t token) const { return generation_.current(token); }
    // GUI editors invalidate completions before writing a newly chosen network
    // and queuing its worker. No network operation or blocking lock here.
    void invalidatePendingRequests() { generation_.next(); }
    bool disconnectIfCurrent(uint32_t token);
    // Caller already holds the GUI lock. This never waits for that lock while
    // holding NetGuard, and atomically checks the request before persisting it.
    bool saveCredentialsIfCurrent(uint32_t token, const char *ssid, const char *pass);
    int scan(ApInfo *out, int max); // -1 on scan failure; 0 means no visible APs.
    bool waitForIp(int timeoutMs);
    void sntpStart();

    // Blocking HTTP(S). Returns the body in `out` when the status is 2xx.
    bool fetch(const char *url, const char *body, const char *bearer, std::string &out, int timeoutMs,
               std::size_t maxBytes, int *status = nullptr);

private:
    Net() = default;
    esp_err_t beginUnlocked(bool enabled);
    void disconnectUnlocked();
    static void eventHandler(void *arg, esp_event_base_t base, int32_t id, void *data);

    bool started_ = false;
    volatile bool connected_ = false;
    bool sntp_ = false;
    std::atomic<bool> radioEnabled_{false};
    std::atomic<bool> want_{false}; // stay connected: used for automatic retries
    std::atomic<uint8_t> retries_{0};
    RequestGeneration generation_;
    void *retryTimer_ = nullptr;
    char ip_[20] = {0};
};

}  // namespace vocab
