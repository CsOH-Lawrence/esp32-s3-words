// SPDX-License-Identifier: MIT
#pragma once
#include <cstddef>
#include <cstdint>

namespace vocab {
// Keep the saved v2 Settings layout intact. Zero preserves existing behavior.
constexpr uint8_t WifiDisabled = 1u << 0;
constexpr uint8_t WifiAutoDisabled = 1u << 1;

struct Settings {
    uint32_t magic;
    uint16_t version;
    uint16_t dailyNew;
    uint8_t volume;
    uint8_t audioEnabled;
    uint8_t aiEnabled;
    uint8_t reserved;
    char ssid[33];
    char pass[65];
    char apiKey[100];
    char bookUrl[220];
    char bookPath[8];   // "" = builtin, "net" = downloaded book in the raw partition
};

struct Stats {
    uint32_t magic;
    uint16_t lastStudyDay;
    uint16_t streak;
    uint16_t todayDay;
    uint16_t todayAnswered;
    uint16_t todayCorrect;
    uint32_t totalAnswered;
    uint32_t totalCorrect;
    uint16_t fallbackDay;   // used before SNTP has ever synced
};

class Store {
public:
    static Store &get();

    bool begin();
    Settings &settings() { return settings_; }
    void saveSettings();

    Stats &stats() { return stats_; }
    // Writes are throttled: every answer used to hit NVS, which stalls the LVGL
    // task (flash is not reachable while the cache is off) for tens of ms.
    void saveStats();
    void flushStats();

    bool loadProgress(uint8_t *out, std::size_t capacity, std::size_t *len);
    bool saveProgress(const uint8_t *data, std::size_t len);
    void resetProgress();

    // One downloaded word book, kept in a raw partition (no filesystem, so no
    // first-boot format delay and no FAT corruption risk).
    bool storageReady() const { return part_ != nullptr; }
    bool saveBook(const char *data, std::size_t len);
    bool hasBook() const;
    // Returns bytes written, 0 on failure.
    std::size_t loadBook(char *out, std::size_t capacity);
    void clearBook();

    // Days since 2020-01-01 once SNTP has run, otherwise a monotonic counter
    // that advances once per cold start so schedules keep moving without Wi-Fi.
    uint16_t today();
    bool clockSynced() const;

private:
    Store() = default;
    void defaults();

    Settings settings_{};
    Stats stats_{};
    void *part_ = nullptr;
    bool statsDirty_ = false;
    int64_t lastStatsSaveUs_ = 0;
    bool ready_ = false;
    bool dayResolved_ = false;
    uint16_t day_ = 1;
};

}  // namespace vocab
