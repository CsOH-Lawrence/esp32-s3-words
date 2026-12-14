// SPDX-License-Identifier: MIT
#include "vocab_net.hpp"
#include "vocab_store.hpp"

#include <cstdio>
#include <ctime>
#include <new>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include <cstring>

#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"

namespace vocab {
namespace {
constexpr const char *Tag = "VocabNet";
constexpr int GotIpBit = BIT0;
constexpr int DisconnectedBit = BIT1;
EventGroupHandle_t events = nullptr;
// Network actions run in worker tasks. Serialize boot initialization, scans,
// and settings changes without blocking the LVGL thread.
struct NetGuard {
    SemaphoreHandle_t mutex;
    NetGuard() { static auto lock = xSemaphoreCreateMutex(); mutex = lock; xSemaphoreTake(mutex, portMAX_DELAY); }
    ~NetGuard() { xSemaphoreGive(mutex); }
};

struct Collect {
    std::string *out;
    std::size_t max;
    bool overflow;
};

esp_err_t httpEvent(esp_http_client_event_t *ev) {
    auto *ctx = static_cast<Collect *>(ev->user_data);
    if (ev->event_id == HTTP_EVENT_ON_DATA && ctx && ctx->out && ev->data_len > 0) {
        if (ctx->out->size() + static_cast<std::size_t>(ev->data_len) > ctx->max) {
            ctx->overflow = true;
        } else {
            ctx->out->append(static_cast<const char *>(ev->data), static_cast<std::size_t>(ev->data_len));
        }
    }
    return ESP_OK;
}
}  // namespace

Net &Net::get() {
    static Net net;
    return net;
}

esp_err_t Net::begin(bool enabled) {
    NetGuard guard;
    return beginUnlocked(enabled);
}

esp_err_t Net::beginUnlocked(bool enabled) {
    if (started_) return ESP_OK;
    events = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    esp_err_t err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&init);
    if (err != ESP_OK) return err;
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &Net::eventHandler, this, nullptr);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &Net::eventHandler, this, nullptr);
    err = esp_wifi_set_mode(WIFI_MODE_STA);
    if (err != ESP_OK) return err;
    if (enabled) { err = esp_wifi_start(); if (err != ESP_OK) return err; }
    radioEnabled_ = enabled;
    started_ = true;
    esp_timer_create_args_t args = {};
    args.callback = [](void *p) { auto *self=static_cast<Net *>(p); if(self->want_ && self->radioEnabled_) esp_wifi_connect(); };
    args.arg = this;
    args.name = "wifi_retry";
    esp_timer_handle_t timer = nullptr;
    if (esp_timer_create(&args, &timer) == ESP_OK) retryTimer_ = timer;
    ESP_LOGI(Tag, "wifi station started");
    return ESP_OK;
}

esp_err_t Net::setEnabled(bool enabled) {
    NetGuard guard;
    auto err = beginUnlocked(enabled);
    if (err != ESP_OK || radioEnabled_ == enabled) return err;
    generation_.next();
    if (!enabled) {
        want_ = false;
        radioEnabled_ = false;
        if (retryTimer_) esp_timer_stop(static_cast<esp_timer_handle_t>(retryTimer_));
        esp_wifi_scan_stop();
        esp_wifi_disconnect();
        err = esp_wifi_stop();
        connected_ = false;
        ip_[0] = 0;
        if (events) xEventGroupClearBits(events, GotIpBit);
        if (events) xEventGroupSetBits(events, DisconnectedBit);
    } else {
        err = esp_wifi_start();
        if (err == ESP_OK) radioEnabled_ = true;
    }
    return err;
}

void Net::eventHandler(void *arg, esp_event_base_t base, int32_t id, void *data) {
    auto *self = static_cast<Net *>(arg);
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        // Connection is started explicitly from the UI.
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        auto *event = static_cast<wifi_event_sta_disconnected_t *>(data);
        self->connected_ = false;
        self->ip_[0] = 0;
        if (events) xEventGroupClearBits(events, GotIpBit);
        ESP_LOGW(Tag, "disconnected, reason=%d (retry %u)", event ? event->reason : -1, unsigned(self->retries_.load()));
        // Home routers reject the first handshake now and then, especially when
        // the board reboots in a loop; retry a few times before giving up.
        if (self->radioEnabled_ && self->want_ && self->retries_ < 5 && self->retryTimer_) {
            self->retries_++;
            esp_timer_stop(static_cast<esp_timer_handle_t>(self->retryTimer_));
            esp_timer_start_once(static_cast<esp_timer_handle_t>(self->retryTimer_), 3 * 1000 * 1000);
        }
        // Wake a network-switch request only after this old event has finished
        // deciding whether to retry the former association.
        if (events) xEventGroupSetBits(events, DisconnectedBit);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        if (!self->radioEnabled_ || !self->want_) { esp_wifi_disconnect(); return; }
        auto *event = static_cast<ip_event_got_ip_t *>(data);
        std::snprintf(self->ip_, sizeof(self->ip_), IPSTR, IP2STR(&event->ip_info.ip));
        self->connected_ = true;
        self->retries_ = 0;
        if (events) xEventGroupSetBits(events, GotIpBit);
        ESP_LOGI(Tag, "got ip %s", self->ip_);
    }
}

bool Net::connect(const char *ssid, const char *pass, uint32_t *requestToken) {
    NetGuard guard;
    if (requestToken) *requestToken = 0;
    if (!started_ || !radioEnabled_ || !ssid || !ssid[0]) return false;
    const uint32_t token = generation_.next();
    if (requestToken) *requestToken = token;
    if (retryTimer_) esp_timer_stop(static_cast<esp_timer_handle_t>(retryTimer_));
    // Finish the old association before replacing its configuration. Waiting
    // for DISCONNECTED also drains older IP events before arming the new one.
    const bool wasConnected = connected_;
    const bool wasTrying = want_;
    want_ = false;
    connected_ = false;
    if (events) xEventGroupClearBits(events, GotIpBit | DisconnectedBit);
    if (wasConnected || wasTrying) {
        const auto disconnected = esp_wifi_disconnect();
        if (disconnected == ESP_OK && events) {
            const auto bits = xEventGroupWaitBits(events,DisconnectedBit,pdTRUE,pdTRUE,pdMS_TO_TICKS(2000));
            if (!(bits & DisconnectedBit) && wasConnected) return false;
        } else if (wasConnected) return false;
    }
    wifi_config_t cfg{};
    std::snprintf(reinterpret_cast<char *>(cfg.sta.ssid), sizeof(cfg.sta.ssid), "%s", ssid);
    std::snprintf(reinterpret_cast<char *>(cfg.sta.password), sizeof(cfg.sta.password), "%s", pass ? pass : "");
    cfg.sta.threshold.authmode = (pass && pass[0]) ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    cfg.sta.pmf_cfg.capable = true;
    cfg.sta.pmf_cfg.required = false;
    if (esp_wifi_set_config(WIFI_IF_STA, &cfg) != ESP_OK) return false;
    want_ = true;
    retries_ = 0;
    connected_ = false;
    if (events) xEventGroupClearBits(events, GotIpBit);
    const esp_err_t err = esp_wifi_connect();
    if (err != ESP_OK) want_ = false;
    ESP_LOGI(Tag, "connection request: %s", esp_err_to_name(err));
    return err == ESP_OK;
}

void Net::disconnect() {
    NetGuard guard;
    disconnectUnlocked();
}

void Net::disconnectUnlocked() {
    generation_.next();
    if (!started_) return;
    want_ = false;
    if (retryTimer_) esp_timer_stop(static_cast<esp_timer_handle_t>(retryTimer_));
    esp_wifi_disconnect();
    connected_ = false;
    ip_[0] = 0;
    if (events) xEventGroupClearBits(events, GotIpBit);
}

bool Net::disconnectIfCurrent(uint32_t token) {
    NetGuard guard;
    if (!generation_.current(token)) return false;
    disconnectUnlocked();
    return true;
}

bool Net::saveCredentialsIfCurrent(uint32_t token, const char *ssid, const char *pass) {
    NetGuard guard;
    if (!generation_.current(token) || !connectedTo(ssid)) return false;
    auto &store = Store::get();
    std::snprintf(store.settings().ssid,sizeof(store.settings().ssid),"%.32s",ssid);
    std::snprintf(store.settings().pass,sizeof(store.settings().pass),"%.64s",pass);
    store.settings().reserved &= ~WifiDisabled;
    store.saveSettings();
    return true;
}

bool Net::waitForIp(int timeoutMs) {
    if (!events) return false;
    const EventBits_t bits = xEventGroupWaitBits(events, GotIpBit, pdFALSE, pdTRUE, pdMS_TO_TICKS(timeoutMs));
    return (bits & GotIpBit) != 0;
}

int Net::rssi() const {
    wifi_ap_record_t ap{};
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) return ap.rssi;
    return -127;
}

bool Net::connectedTo(const char *ssid) const {
    if (!connected_ || !ssid) return false;
    wifi_ap_record_t ap{};
    return esp_wifi_sta_get_ap_info(&ap) == ESP_OK &&
           std::strncmp(reinterpret_cast<const char *>(ap.ssid), ssid, sizeof(ap.ssid)) == 0;
}

int Net::scan(ApInfo *out, int max) {
    NetGuard guard;
    if (!started_ || !radioEnabled_ || !out || max <= 0) return -1;
    wifi_scan_config_t cfg{};
    cfg.show_hidden = false;
    if (esp_wifi_scan_start(&cfg, true) != ESP_OK) return -1;
    uint16_t count = 0;
    if (esp_wifi_scan_get_ap_num(&count) != ESP_OK) return -1;
    if (count == 0) return 0;
    if (count > 24) count = 24;
    auto *records = new (std::nothrow) wifi_ap_record_t[count];
    if (!records) return -1;
    if (esp_wifi_scan_get_ap_records(&count, records) != ESP_OK) { delete[] records; return -1; }
    int written = 0;
    for (uint16_t i = 0; i < count && written < max; ++i) {
        if (!records[i].ssid[0]) continue;
        bool duplicate = false;
        for (int k = 0; k < written; ++k) {
            if (std::strcmp(out[k].ssid, reinterpret_cast<const char *>(records[i].ssid)) == 0) {
                if (records[i].rssi > out[k].rssi) out[k].rssi = records[i].rssi;
                duplicate = true;
                break;
            }
        }
        if (duplicate) continue;
        std::snprintf(out[written].ssid, sizeof(out[written].ssid), "%s", reinterpret_cast<const char *>(records[i].ssid));
        out[written].rssi = records[i].rssi;
        out[written].secure = records[i].authmode != WIFI_AUTH_OPEN;
        ++written;
    }
    delete[] records;
    return written;
}

void Net::sntpStart() {
    if (sntp_) return;
    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "ntp.aliyun.com");
    esp_sntp_init();
    sntp_ = true;
    ESP_LOGI(Tag, "sntp started");
}

bool Net::fetch(const char *url, const char *body, const char *bearer, std::string &out, int timeoutMs,
                std::size_t maxBytes, int *status) {
    out.clear();
    if (!url) return false;
    if (std::strncmp(url, "https://", 8) == 0) {
        // X.509 validity is checked against the system clock; without SNTP the
        // device sits in 1970 and every handshake fails.
        for (int i = 0; i < 40 && std::time(nullptr) < 1700000000; ++i) vTaskDelay(pdMS_TO_TICKS(150));
        if (std::time(nullptr) < 1700000000) {
            ESP_LOGW(Tag, "clock not synced, https may fail");
        }
    }
    Collect collect{&out, maxBytes, false};
    esp_http_client_config_t cfg{};
    cfg.url = url;
    cfg.event_handler = httpEvent;   // without this the body is never collected
    cfg.user_data = &collect;
    cfg.timeout_ms = timeoutMs;
    cfg.buffer_size = 4096;
    cfg.buffer_size_tx = 2048;
    cfg.max_redirection_count = 3;
    cfg.user_agent = "ESP32-Words/1.0";
    if (std::strncmp(url, "https://", 8) == 0) cfg.crt_bundle_attach = esp_crt_bundle_attach;

    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (!client) return false;
    esp_http_client_set_header(client, "User-Agent", "ESP32-Words/1.0");
    if (bearer && bearer[0]) {
        std::string auth = std::string("Bearer ") + bearer;
        esp_http_client_set_header(client, "Authorization", auth.c_str());
    }
    if (body) {
        esp_http_client_set_method(client, HTTP_METHOD_POST);
        esp_http_client_set_header(client, "Content-Type", "application/json");
        esp_http_client_set_post_field(client, body, static_cast<int>(std::strlen(body)));
    }
    esp_err_t err = esp_http_client_perform(client);
    if (err != ESP_OK) {
        const int errno_code = esp_http_client_get_errno(client);
        ESP_LOGW(Tag, "perform failed: %s errno=%d clock_ok=%d (%s)", esp_err_to_name(err), errno_code,
                 std::time(nullptr) > 1700000000, url);
        esp_http_client_cleanup(client);
        return false;
    }
    const int code = esp_http_client_get_status_code(client);
    if (status) *status = code;
    esp_http_client_cleanup(client);
    if (code < 200 || code >= 300 || collect.overflow) {
        ESP_LOGW(Tag, "http %d overflow=%d (%s)", code, collect.overflow, url);
        return false;
    }
    ESP_LOGI(Tag, "http %d, %u bytes", code, static_cast<unsigned>(out.size()));
    return true;
}

}  // namespace vocab
