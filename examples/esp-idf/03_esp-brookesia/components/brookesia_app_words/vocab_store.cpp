// SPDX-License-Identifier: MIT
#include "vocab_store.hpp"

#include <cstdio>
#include <cstring>
#include <ctime>

#include "esp_log.h"
#include "esp_partition.h"
#include "esp_timer.h"
#include "nvs.h"
#include "nvs_flash.h"

#if __has_include("secrets.hpp")
#include "secrets.hpp"
#endif
#ifndef VOCAB_DEFAULT_SSID
#define VOCAB_DEFAULT_SSID ""
#define VOCAB_DEFAULT_PASS ""
#define VOCAB_DEFAULT_KEY ""
#endif

namespace vocab {
namespace {
constexpr const char *Tag = "VocabStore";
constexpr const char *Ns = "vocab";
constexpr uint32_t SettingsMagic = 0x53435631;  // "SCV1"
constexpr uint32_t StatsMagic = 0x53545631;     // "STV1"
constexpr const char *DefaultUrl = "https://cdn.jsdelivr.net/gh/pluto0x0/word3500@master/3500.txt";
constexpr time_t Epoch2020 = 1577836800;
constexpr char BookMagic[4] = {'V', 'B', 'K', '1'};
constexpr std::size_t BookHeaderSize = 16;

struct BookHeader {
    char magic[4];
    uint32_t length;
    uint32_t crc;
    uint32_t reserved;
};
}  // namespace

Store &Store::get() {
    static Store store;
    return store;
}

void Store::defaults() {
    std::memset(&settings_, 0, sizeof(settings_));
    settings_.magic = SettingsMagic;
    settings_.version = 2;
    settings_.dailyNew = 20;
    settings_.volume = 70;
    settings_.audioEnabled = 1;
    settings_.aiEnabled = 1;
    std::snprintf(settings_.bookUrl, sizeof(settings_.bookUrl), "%s", DefaultUrl);
    std::snprintf(settings_.ssid, sizeof(settings_.ssid), "%s", VOCAB_DEFAULT_SSID);
    std::snprintf(settings_.pass, sizeof(settings_.pass), "%s", VOCAB_DEFAULT_PASS);
    std::snprintf(settings_.apiKey, sizeof(settings_.apiKey), "%s", VOCAB_DEFAULT_KEY);
    std::memset(&stats_, 0, sizeof(stats_));
    stats_.magic = StatsMagic;
}

bool Store::begin() {
    if (ready_) return true;
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(Tag, "nvs re-init (%s)", esp_err_to_name(err));
        nvs_flash_erase();
        err = nvs_flash_init();
    }
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) ESP_LOGW(Tag, "nvs init: %s", esp_err_to_name(err));

    defaults();
    nvs_handle_t h;
    if (nvs_open(Ns, NVS_READONLY, &h) == ESP_OK) {
        Settings tmp{};
        std::size_t len = sizeof(tmp);
        if (nvs_get_blob(h, "cfg", &tmp, &len) == ESP_OK && len == sizeof(Settings) && tmp.magic == SettingsMagic &&
            tmp.version == 2) {
            settings_ = tmp;
        }
        Stats st{};
        len = sizeof(st);
        if (nvs_get_blob(h, "stats", &st, &len) == ESP_OK && len == sizeof(Stats) && st.magic == StatsMagic) {
            stats_ = st;
        }
        nvs_close(h);
    }
    if (settings_.dailyNew < 5) settings_.dailyNew = 5;
    if (settings_.dailyNew > 60) settings_.dailyNew = 60;
    if (settings_.volume > 100) settings_.volume = 70;

    const esp_partition_t *part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, static_cast<esp_partition_subtype_t>(0x40), "worddata");
    part_ = const_cast<esp_partition_t *>(part);
    if (!part_) ESP_LOGW(Tag, "book partition missing; downloads stay in RAM");
    ready_ = true;
    ESP_LOGI(Tag, "ready: dailyNew=%u vol=%u storage=%s", settings_.dailyNew, settings_.volume, part_ ? "yes" : "no");
    return true;
}

void Store::saveSettings() {
    nvs_handle_t h;
    if (nvs_open(Ns, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "cfg", &settings_, sizeof(settings_));
    nvs_commit(h);
    nvs_close(h);
}

void Store::saveStats() {
    const int64_t now = esp_timer_get_time();
    if (now - lastStatsSaveUs_ < 2000000) {
        statsDirty_ = true;
        return;
    }
    lastStatsSaveUs_ = now;
    statsDirty_ = false;
    nvs_handle_t h;
    if (nvs_open(Ns, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "stats", &stats_, sizeof(stats_));
    nvs_commit(h);
    nvs_close(h);
}

void Store::flushStats() {
    if (!statsDirty_) return;
    statsDirty_ = false;
    lastStatsSaveUs_ = esp_timer_get_time();
    nvs_handle_t h;
    if (nvs_open(Ns, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "stats", &stats_, sizeof(stats_));
    nvs_commit(h);
    nvs_close(h);
}

bool Store::loadProgress(uint8_t *out, std::size_t capacity, std::size_t *len) {
    nvs_handle_t h;
    if (nvs_open(Ns, NVS_READONLY, &h) != ESP_OK) return false;
    std::size_t size = capacity;
    const esp_err_t err = nvs_get_blob(h, "prog", out, &size);
    nvs_close(h);
    if (err != ESP_OK) return false;
    if (len) *len = size;
    return true;
}

bool Store::saveProgress(const uint8_t *data, std::size_t len) {
    nvs_handle_t h;
    if (nvs_open(Ns, NVS_READWRITE, &h) != ESP_OK) return false;
    const esp_err_t err = nvs_set_blob(h, "prog", data, len);
    if (err == ESP_OK) nvs_commit(h);
    nvs_close(h);
    if (err != ESP_OK) ESP_LOGW(Tag, "save progress failed: %s", esp_err_to_name(err));
    return err == ESP_OK;
}

void Store::resetProgress() {
    nvs_handle_t h;
    if (nvs_open(Ns, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_erase_key(h, "prog");
    nvs_commit(h);
    nvs_close(h);
}

bool Store::saveBook(const char *data, std::size_t len) {
    auto *part = static_cast<esp_partition_t *>(part_);
    if (!part || !data || len == 0 || BookHeaderSize + len > part->size) return false;
    BookHeader header{};
    std::memcpy(header.magic, BookMagic, 4);
    header.length = static_cast<uint32_t>(len);
    header.crc = 0;
    for (std::size_t i = 0; i < len; ++i) header.crc = header.crc * 31u + static_cast<uint8_t>(data[i]);
    const std::size_t total = BookHeaderSize + len;
    const std::size_t sectors = (total + 4095) / 4096;
    if (esp_partition_erase_range(part, 0, sectors * 4096) != ESP_OK) return false;
    if (esp_partition_write(part, 0, &header, sizeof(header)) != ESP_OK) return false;
    if (esp_partition_write(part, BookHeaderSize, data, len) != ESP_OK) return false;
    ESP_LOGI(Tag, "book saved: %u bytes", static_cast<unsigned>(len));
    return true;
}

bool Store::hasBook() const {
    auto *part = static_cast<esp_partition_t *>(part_);
    if (!part) return false;
    BookHeader header{};
    if (esp_partition_read(part, 0, &header, sizeof(header)) != ESP_OK) return false;
    return std::memcmp(header.magic, BookMagic, 4) == 0 && header.length > 1024;
}

std::size_t Store::loadBook(char *out, std::size_t capacity) {
    auto *part = static_cast<esp_partition_t *>(part_);
    if (!part || !out) return 0;
    BookHeader header{};
    if (esp_partition_read(part, 0, &header, sizeof(header)) != ESP_OK) return 0;
    if (std::memcmp(header.magic, BookMagic, 4) != 0 || header.length == 0 || header.length > capacity) return 0;
    if (esp_partition_read(part, BookHeaderSize, out, header.length) != ESP_OK) return 0;
    uint32_t crc = 0;
    for (std::size_t i = 0; i < header.length; ++i) crc = crc * 31u + static_cast<uint8_t>(out[i]);
    if (crc != header.crc) {
        ESP_LOGW(Tag, "stored book crc mismatch");
        return 0;
    }
    return header.length;
}

void Store::clearBook() {
    auto *part = static_cast<esp_partition_t *>(part_);
    if (part) esp_partition_erase_range(part, 0, 4096);
}

bool Store::clockSynced() const {
    return std::time(nullptr) > Epoch2020 + 86400;
}

uint16_t Store::today() {
    if (!dayResolved_) {
        if (clockSynced()) {
            day_ = static_cast<uint16_t>((std::time(nullptr) - Epoch2020) / 86400);
        } else {
            // No clock yet: count one day per cold start so the schedule still moves.
            const uint16_t base = stats_.fallbackDay ? stats_.fallbackDay : stats_.lastStudyDay;
            day_ = static_cast<uint16_t>(base + 1);
            if (day_ < 1) day_ = 1;
            stats_.fallbackDay = day_;
            saveStats();
        }
        dayResolved_ = true;
    }
    return day_;
}

}  // namespace vocab
