// SPDX-License-Identifier: MIT
#include "words_app.hpp"
#include "../brookesia_app_science/study_panel.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "bsp/esp-bsp.h"
#include "cJSON.h"

#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>

#include "esp_crt_bundle.h"
#include "esp_tls.h"
#include "lwip/errno.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "esp_brookesia.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#if __has_include("secrets.hpp")
#include "secrets.hpp"
#endif
#ifndef VOCAB_SELFTEST
#define VOCAB_SELFTEST 0
#endif
#ifndef VOCAB_AUTO_STUDY
#define VOCAB_AUTO_STUDY 0
#endif

LV_FONT_DECLARE(font_cn_28);
LV_FONT_DECLARE(font_cn_24);
LV_FONT_DECLARE(font_cn_32);

namespace esp_brookesia::apps {
namespace {

constexpr const char *Tag = "WordsApp";

constexpr uint32_t CBg = 0xf2f4f8;
constexpr uint32_t CCard = 0xffffff;
constexpr uint32_t CInk = 0x111827;
constexpr uint32_t CMuted = 0x475569;
constexpr uint32_t CPrimary = 0x2563eb;
constexpr uint32_t CPrimaryDark = 0x1d4ed8;
constexpr uint32_t COk = 0x15803d;
constexpr uint32_t COkBg = 0xdcfce7;
constexpr uint32_t CBad = 0xb91c1c;
constexpr uint32_t CBadBg = 0xfee2e2;
constexpr uint32_t CLine = 0xe5e7eb;
constexpr uint32_t CChip = 0xe8eefc;

// Keep normal words prominent, while avoiding a single orphan letter on long words.
const lv_font_t *wordFont(const char *word, int width) {
    for (const lv_font_t *font : {&lv_font_montserrat_44, &lv_font_montserrat_40}) {
        lv_point_t size{};
        lv_text_get_size(&size, word, font, 0, 4, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        if (size.x <= width) return font;
    }
    return &lv_font_montserrat_36;
}

void readingScroll(lv_obj_t *obj) {
    lv_obj_add_flag(obj, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
    lv_obj_set_scroll_dir(obj, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(obj, LV_SCROLLBAR_MODE_AUTO);
    // card() removes theme styles, including the default scrollbar appearance.
    lv_obj_set_style_bg_color(obj, lv_color_hex(0x94a3b8), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(obj, LV_OPA_70, LV_PART_SCROLLBAR);
    lv_obj_set_style_width(obj, 3, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(obj, 2, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_right(obj, 2, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_top(obj, 6, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_bottom(obj, 6, LV_PART_SCROLLBAR);
}

constexpr const char *TtsUrl = "https://dict.youdao.com/dictvoice?audio=%s&type=2";
constexpr const char *AiUrl = "https://api.deepseek.com/chat/completions";

enum JobKind { JobNone = 0, JobSpeak, JobAi, JobDownload, JobWifiScan, JobWifiJoin, JobSelfTest };

struct Job {
    WordsApp *app;
    int kind;
    std::string arg;
};

QueueHandle_t jobQueue = nullptr;

const lv_image_dsc_t *appIcon() {
    static std::array<uint16_t, 112 * 112> pixels{};
    static lv_image_dsc_t image{};
    static bool ready = false;
    if (!ready) {
        for (int y = 0; y < 112; ++y) {
            for (int x = 0; x < 112; ++x) {
                uint32_t c = 0x1e3a8a;
                // page
                if (x > 16 && x < 96 && y > 26 && y < 88) {
                    c = 0xffffff;
                    const int spine = 56;
                    if (x >= spine - 2 && x <= spine + 1) c = 0xdbeafe;
                    else if ((y % 18) > 14 && (y % 18) < 17 && x > 24 && x < 88) c = 0x93c5fd;
                }
                // bookmark
                if (x > 74 && x < 86 && y > 26 && y < 52) c = 0xf87171;
                pixels[y * 112 + x] = ((c >> 19) << 11) | (((c >> 10) & 63) << 5) | ((c >> 3) & 31);
            }
        }
        image.header.magic = LV_IMAGE_HEADER_MAGIC;
        image.header.cf = LV_COLOR_FORMAT_RGB565;
        image.header.w = image.header.h = 112;
        image.header.stride = 224;
        image.data_size = pixels.size() * sizeof(uint16_t);
        image.data = reinterpret_cast<const uint8_t *>(pixels.data());
        ready = true;
    }
    return &image;
}

std::string trim(const std::string &s) {
    std::size_t a = 0, b = s.size();
    while (a < b && static_cast<unsigned char>(s[a]) <= ' ') ++a;
    while (b > a && static_cast<unsigned char>(s[b - 1]) <= ' ') --b;
    return s.substr(a, b - a);
}

std::string lower(std::string s) {
    for (auto &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string urlEncode(const std::string &s) {
    std::string out;
    char buf[4];
    for (unsigned char c : s) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out.push_back(static_cast<char>(c));
        else {
            std::snprintf(buf, sizeof(buf), "%%%02X", c);
            out += buf;
        }
    }
    return out;
}

void workerTask(void *param) {
    auto *app = static_cast<WordsApp *>(param);
    for (;;) {
        Job *job = nullptr;
        if (xQueueReceive(jobQueue, &job, portMAX_DELAY) != pdTRUE || !job) continue;
        app->handleJob(job->kind, job->arg);
        delete job;
    }
}

}  // namespace

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

WordsApp *WordsApp::requestInstance() {
    static WordsApp instance;
    return &instance;
}

WordsApp::WordsApp() : App("Words", appIcon(), true, false, false) {}

static void logHeap(const char *stage) {
    ESP_LOGI("WordsHeap", "%s: internal=%u dma=%u largest_dma=%u psram=%u", stage,
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_DMA)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_DMA)),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
}

bool WordsApp::init() {
    auto &store = vocab::Store::get();
    logHeap("init-enter");
    store.begin();
    bool loaded = false;
    if (std::strcmp(store.settings().bookPath, "net") == 0 && store.storageReady() && store.hasBook()) {
        auto *text = static_cast<char *>(heap_caps_malloc(768 * 1024, MALLOC_CAP_SPIRAM));
        if (text) {
            const std::size_t len = store.loadBook(text, 768 * 1024);
            if (len) loaded = bank_.loadText(text, len, "下载词库");
            free(text);
            ESP_LOGI(Tag, "stored book %u bytes, loaded=%d", static_cast<unsigned>(len), loaded);
        }
    }
    if (!loaded && !bank_.loadBuiltin()) {
        ESP_LOGE(Tag, "no word bank available");
        return false;
    }
    engine_.bind(bank_.words(), bank_.count());
    engine_.randomize(esp_random());
    engine_.allowListen(true);
    logHeap("bank-loaded");

    std::vector<uint8_t> buffer(engine_.progressBytes());
    std::size_t len = 0;
    if (store.loadProgress(buffer.data(), buffer.size(), &len)) {
        if (len == buffer.size()) {
            engine_.loadProgress(buffer.data(), buffer.size());
        } else {
            ESP_LOGW(Tag, "progress size mismatch (%u vs %u), starting fresh", static_cast<unsigned>(len),
                     static_cast<unsigned>(buffer.size()));
        }
    }

    // Wi-Fi is started a few seconds later: the first display frame needs a
    // contiguous internal DMA buffer for the SPI bounce, and Wi-Fi would take
    // that memory before the screen has drawn anything.
    xTaskCreate([](void *) {
        vTaskDelay(pdMS_TO_TICKS(3000));
        auto &settings = vocab::Store::get().settings();
        const bool enabled = !(settings.reserved & vocab::WifiDisabled);
        vocab::Net::get().begin(enabled);
        if (enabled && !(settings.reserved & vocab::WifiAutoDisabled) && settings.ssid[0]) {
            vocab::Net::get().connect(settings.ssid, settings.pass);
            vocab::Net::get().sntpStart();
        }
        logHeap("net-started");
        vTaskDelete(nullptr);
    }, "net_boot", 5120, nullptr, 3, nullptr);
    vocab::Speaker::get().setVolume(store.settings().volume);  // stored until the codec is opened

    return true;
}

bool WordsApp::run() {
    gpio_config_t keys{};
    keys.pin_bit_mask = (1ULL << GPIO_NUM_0) | (1ULL << GPIO_NUM_18);
    keys.mode = GPIO_MODE_INPUT;
    keys.pull_up_en = GPIO_PULLUP_ENABLE;
    bool ready = gpio_config(&keys) == ESP_OK;
    keys.pin_bit_mask = 1ULL << GPIO_NUM_16;
    keys.pull_up_en = GPIO_PULLUP_DISABLE;
    ready = gpio_config(&keys) == ESP_OK && ready;
    keysActive_ = ready;
    buttons_.reset();
    keyTimer_ = lv_timer_create([](lv_timer_t *t) {
        static_cast<WordsApp *>(lv_timer_get_user_data(t))->pollKeys();
    }, 20, this);
    if (jobQueue == nullptr) {
        jobQueue = xQueueCreate(4, sizeof(Job *));
        xTaskCreatePinnedToCore(workerTask, "words_job", 16384, this, 4, nullptr, 0);
    }
    uiAlive_ = true;
    buildUi();
    if (toastTimer_) lv_timer_resume(toastTimer_);
#if VOCAB_SELFTEST
    queueJob(JobSelfTest, "abandon");
#endif
    showPage(PageHome);
    refreshHome();
    return true;
}

bool WordsApp::back() { if(study::wordPanel.back())return true; return notifyCoreClosed(); }

bool WordsApp::pause() {
    keysActive_ = false;
    buttons_.reset();
    if (keyTimer_) lv_timer_pause(keyTimer_);
    if (answerTimer_) lv_timer_pause(answerTimer_);
    saveProgress();
    return true;
}

bool WordsApp::resume() {
    keysActive_ = true;
    buttons_.reset();
    if (keyTimer_) lv_timer_resume(keyTimer_);
    if (answerPending_ && answerTimer_) lv_timer_resume(answerTimer_);
    refreshHome();
    return true;
}

bool WordsApp::close() {
    study::wordPanel.close();
    keysActive_ = false;
    buttons_.reset();
    if (keyTimer_) lv_timer_pause(keyTimer_);
    if (answerTimer_) lv_timer_pause(answerTimer_);
    keyTimer_ = answerTimer_ = nullptr; // Brookesia releases recorded timers.
    answerPending_ = false;
    inputBox_ = pendingList_ = pendingTextLabel_ = nullptr;
    saveProgress();
    vocab::Store::get().flushStats();
    uiAlive_ = false;
    std::fill(std::begin(pages_), std::end(pages_), static_cast<lv_obj_t *>(nullptr));
    toastLabel_ = modalRoot_ = busyLabel_ = nullptr;
    if (toastTimer_) lv_timer_pause(toastTimer_);
    toastTimer_ = nullptr;
    studyCard_ = studyPrompt_ = studySub_ = studyMode_ = studyProgress_ = studyCount_ = nullptr;
    optionList_ = studyPlay_ = spellArea_ = spellInput_ = keyboard_ = nullptr;
    answerPanel_ = answerWord_ = answerIpa_ = answerMean_ = answerExample_ = answerVerdict_ = nullptr;
    btnSpeak_ = btnAi_ = btnContinue_ = btnHint_ = nullptr;
    for (int i = 0; i < 4; ++i) { optionBtn_[i] = nullptr; optionLabel_[i] = nullptr; }
    bookList_ = bookPageLabel_ = nullptr;
    setWifi_ = setBook_ = setUrl_ = setVolume_ = setDaily_ = setAi_ = setAudio_ = setFs_ = nullptr;
    return true;
}

void WordsApp::postUi(std::function<void()> fn) {
    bsp_display_lock(-1);
    if (uiAlive_) fn();
    bsp_display_unlock();
}

// ---------------------------------------------------------------------------
// Widget helpers
// ---------------------------------------------------------------------------

lv_obj_t *WordsApp::card(lv_obj_t *parent, int x, int y, int w, int h, uint32_t color, int radius) {
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_pad_all(obj, 0, 0);
    return obj;
}

lv_obj_t *WordsApp::label(lv_obj_t *parent, const char *text, int x, int y, const lv_font_t *font, uint32_t color) {
    lv_obj_t *obj = lv_label_create(parent);
    lv_obj_set_style_text_line_space(obj, 4, 0);
    lv_label_set_text(obj, text);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_style_text_font(obj, font ? font : &font_cn_28, 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    return obj;
}

lv_obj_t *WordsApp::wrapLabel(lv_obj_t *parent, const char *text, int x, int y, int w, const lv_font_t *font,
                              uint32_t color) {
    lv_obj_t *obj = label(parent, text, x, y, font, color);
    lv_obj_set_width(obj, w);
    lv_label_set_long_mode(obj, LV_LABEL_LONG_WRAP);
    return obj;
}

void WordsApp::bind(lv_obj_t *obj, int action, lv_event_code_t code) {
    auto *binding = new Binding{this, action};
    lv_obj_add_event_cb(obj, eventCb, code, binding);
    lv_obj_add_event_cb(obj, [](lv_event_t *event) { delete static_cast<Binding *>(lv_event_get_user_data(event)); },
                        LV_EVENT_DELETE, binding);
}

void WordsApp::eventCb(lv_event_t *event) {
    auto *binding = static_cast<Binding *>(lv_event_get_user_data(event));
    if (binding && binding->app) binding->app->handleAction(binding->action);
}

lv_obj_t *WordsApp::button(lv_obj_t *parent, const char *text, int x, int y, int w, int h, int action, uint32_t bg,
                           uint32_t fg, const lv_font_t *font) {
    lv_obj_t *obj = lv_button_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_color(obj, lv_color_hex(bg), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, 12, 0);
    lv_obj_set_style_shadow_width(obj, 0, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 4, 0);
    uint32_t pressed = bg;
    if (bg == CPrimary) pressed = CPrimaryDark;
    else pressed = 0xdfe6f2;
    lv_obj_set_style_bg_color(obj, lv_color_hex(pressed), LV_STATE_PRESSED);
    lv_obj_t *caption = lv_label_create(obj);
    lv_label_set_text(caption, text);
    lv_obj_set_style_text_font(caption, font ? font : &font_cn_28, 0);
    lv_obj_set_style_text_line_space(caption, 4, 0);
    lv_obj_set_style_text_color(caption, lv_color_hex(fg), 0);
    lv_obj_set_style_text_align(caption, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(caption, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(caption, w - 12);
    lv_obj_center(caption);
    if (action) bind(obj, action);
    return obj;
}

lv_obj_t *WordsApp::iconButton(lv_obj_t *parent, const char *symbol, int x, int y, int w, int h, int action,
                               uint32_t bg) {
    return button(parent, symbol, x, y, w, h, action, bg, CInk, &lv_font_montserrat_20);
}

const char *WordsApp::modeName(uint8_t mode) const {
    switch (mode) {
    case vocab::ModeEnCn: return "英译中";
    case vocab::ModeCnEn: return "中译英";
    case vocab::ModeSpell: return "拼写";
    case vocab::ModeListen: return "听音选词";
    default: return "";
    }
}

// ---------------------------------------------------------------------------
// Page building
// ---------------------------------------------------------------------------

void WordsApp::buildUi() {
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(CBg), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_text_font(screen, &font_cn_28, 0);

    ensurePage(PageHome);
    // toast + busy
    toastLabel_ = label(screen, "", 20, 400, &font_cn_28, 0xffffff);
    lv_obj_set_width(toastLabel_, 440);
    lv_obj_set_style_bg_color(toastLabel_, lv_color_hex(0x111827), 0);
    lv_obj_set_style_bg_opa(toastLabel_, LV_OPA_80, 0);
    lv_obj_set_style_pad_all(toastLabel_, 10, 0);
    lv_obj_set_style_radius(toastLabel_, 10, 0);
    lv_obj_set_style_text_align(toastLabel_, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(toastLabel_, LV_LABEL_LONG_WRAP);
    lv_obj_add_flag(toastLabel_, LV_OBJ_FLAG_HIDDEN);

    busyLabel_ = label(screen, "处理中…", 140, 210, &font_cn_28, 0xffffff);
    lv_obj_set_style_bg_color(busyLabel_, lv_color_hex(0x111827), 0);
    lv_obj_set_style_bg_opa(busyLabel_, LV_OPA_80, 0);
    lv_obj_set_style_pad_all(busyLabel_, 16, 0);
    lv_obj_set_style_radius(busyLabel_, 12, 0);
    lv_obj_add_flag(busyLabel_, LV_OBJ_FLAG_HIDDEN);

    modalRoot_ = nullptr;
    auto toastTick = [](lv_timer_t *t) {
        auto *self = static_cast<WordsApp *>(lv_timer_get_user_data(t));
        if (self && self->toastLabel_ && !lv_obj_has_flag(self->toastLabel_, LV_OBJ_FLAG_HIDDEN)) {
            static uint32_t hideAt = 0;
            if (hideAt == 0) hideAt = lv_tick_get() + 2600;
            if (lv_tick_get() > hideAt) {
                lv_obj_add_flag(self->toastLabel_, LV_OBJ_FLAG_HIDDEN);
                hideAt = 0;
            }
        }
    };
    if (!toastTimer_) toastTimer_ = lv_timer_create(toastTick, 400, this);
    ESP_LOGI(Tag, "ui-ready internal=%u psram=%u", static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
    // The CJK fonts are generated subsets; verify the tables really resolve a
    // common glyph before trusting what is on screen.
    {
        for (uint32_t cp : {0x5f00u, 0x5b66u, 0x8b66u}) {
            lv_font_glyph_dsc_t gd{};
            const bool ok = lv_font_get_glyph_dsc(&font_cn_28, &gd, cp, 0);
            ESP_LOGI(Tag, "font28 U+%04X ok=%d adv=%u box=%ux%u ofs=%d,%d stride=%u", static_cast<unsigned>(cp), ok,
                     static_cast<unsigned>(gd.adv_w), static_cast<unsigned>(gd.box_w),
                     static_cast<unsigned>(gd.box_h), static_cast<int>(gd.ofs_x), static_cast<int>(gd.ofs_y),
                     static_cast<unsigned>(gd.stride));
        }
        lv_font_glyph_dsc_t gd24{};
        const bool ok24 = lv_font_get_glyph_dsc(&font_cn_24, &gd24, 0x5f00, 0);
        ESP_LOGI(Tag, "font24 U+5F00 ok=%d adv=%u box=%ux%u", ok24, static_cast<unsigned>(gd24.adv_w),
                 static_cast<unsigned>(gd24.box_w), static_cast<unsigned>(gd24.box_h));
        lv_font_glyph_dsc_t gd32{};
        const bool ok32 = lv_font_get_glyph_dsc(&font_cn_32, &gd32, 0x5b66, 0);
        ESP_LOGI(Tag, "font32 U+5B66 ok=%d adv=%u box=%ux%u", ok32, static_cast<unsigned>(gd32.adv_w),
                 static_cast<unsigned>(gd32.box_w), static_cast<unsigned>(gd32.box_h));
        ESP_LOGI(Tag, "readable-ui-v1.1 fonts=28/32 word=36..44");
    }
#if VOCAB_AUTO_STUDY
    {
        lv_timer_t *boot = lv_timer_create([](lv_timer_t *t) {
            auto *self = static_cast<WordsApp *>(lv_timer_get_user_data(t));
            lv_timer_delete(t);
            ESP_LOGI("WordsApp", "autostudy: internal=%u psram=%u",
                     static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
                     static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
            self->startSession(false);
        }, 12000, this);
        lv_timer_set_repeat_count(boot, 1);
    }
#endif
}

void WordsApp::ensurePage(Page page) {
    if (pages_[page]) return;
    // Internal RAM is the scarce resource here: every page costs roughly 15 KB,
    // so the study/book/settings pages are created on first use.
    pages_[page] = card(lv_screen_active(), 0, 0, 480, 480, CBg, 0);
    lv_obj_add_flag(pages_[page], LV_OBJ_FLAG_HIDDEN);
    switch (page) {
    case PageHome: buildHomePage(); break;
    case PageStudy: buildStudyPage(); break;
    case PageBook: buildBookPage(); break;
    case PageSettings: buildSettingsPage(); break;
    default: break;
    }
}

void WordsApp::dropPage(Page page) {
    if (!pages_[page]) return;
    lv_obj_delete(pages_[page]);
    pages_[page] = nullptr;
    if (page == PageBook) { bookList_ = nullptr; bookPageLabel_ = nullptr; }
    if (page == PageSettings) { setWifi_ = setBook_ = setUrl_ = setVolume_ = setDaily_ = setAi_ = setAudio_ = setFs_ = nullptr; }
    if (page == PageStudy) { studyCard_ = studyPrompt_ = studySub_ = studyMode_ = studyProgress_ = studyCount_ = nullptr;
                             optionList_ = studyPlay_ = spellArea_ = spellInput_ = keyboard_ = nullptr;
                             answerPanel_ = answerWord_ = answerIpa_ = answerMean_ = answerExample_ = answerVerdict_ = nullptr;
                             btnSpeak_ = btnAi_ = btnContinue_ = btnHint_ = nullptr;
                             for (int i = 0; i < 4; ++i) { optionBtn_[i] = nullptr; optionLabel_[i] = nullptr; } }
}

void WordsApp::buildHomePage() {
    lv_obj_t *home = pages_[PageHome];
    homeBook_ = wrapLabel(home, "高考 3500", 20, 14, 280, &font_cn_32, CInk);
    lv_obj_set_height(homeBook_, 40);
    lv_label_set_long_mode(homeBook_, LV_LABEL_LONG_DOT);
    homeDay_ = label(home, "第 1 天", 310, 17, &font_cn_28, CMuted);
    lv_obj_set_width(homeDay_, 150);
    lv_obj_set_style_text_align(homeDay_, LV_TEXT_ALIGN_RIGHT, 0);

    lv_obj_t *todayCard = card(home, 16, 64, 448, 154, CCard, 16);
    label(todayCard, "今日任务", 20, 14, &font_cn_28, CInk);
    homeProgress_ = label(todayCard, "0/0", 248, 18, &font_cn_24, CMuted);
    lv_obj_set_width(homeProgress_, 180);
    lv_obj_set_style_text_align(homeProgress_, LV_TEXT_ALIGN_RIGHT, 0);
    label(todayCard, "新词", 20, 60, &font_cn_24, CMuted);
    homeNew_ = label(todayCard, "0", 20, 86, &lv_font_montserrat_40, CInk);
    label(todayCard, "待复习", 230, 60, &font_cn_24, CMuted);
    homeDue_ = label(todayCard, "0", 230, 86, &lv_font_montserrat_40, CPrimary);
    homeBar_ = lv_bar_create(todayCard);
    lv_obj_remove_style_all(homeBar_);
    lv_obj_set_pos(homeBar_, 20, 140);
    lv_obj_set_size(homeBar_, 408, 6);
    lv_obj_set_style_bg_color(homeBar_, lv_color_hex(CLine), 0);
    lv_obj_set_style_bg_opa(homeBar_, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(homeBar_, 3, 0);
    lv_obj_set_style_bg_color(homeBar_, lv_color_hex(CPrimary), LV_PART_INDICATOR);
    lv_obj_set_style_radius(homeBar_, 3, LV_PART_INDICATOR);
    lv_bar_set_range(homeBar_, 0, 100);
    lv_bar_set_value(homeBar_, 0, LV_ANIM_OFF);

    button(home, "开始学习", 16, 230, 448, 58, ActStart, CPrimary, 0xffffff, &font_cn_32);
    button(home, "错题本", 274, 296, 190, 46, ActNotebook, CCard, CInk, &font_cn_28);
    button(home, "只复习不学新词", 16, 296, 246, 46, ActQuickReview, CCard, CInk, &font_cn_28);
    lv_obj_t **values[] = {&homeMastered_, &homeLearning_, &homeStreak_};
    const char *captions[] = {"已掌握", "学习中", "连续天数"};
    const uint32_t colors[] = {COk, CPrimary, 0xb45309};
    for (int i = 0; i < 3; ++i) {
        lv_obj_t *tile = card(home, 16 + 154 * i, 352, 140, 64, CCard, 14);
        *values[i] = label(tile, "0", 0, 3, &lv_font_montserrat_28, colors[i]);
        lv_obj_align(*values[i], LV_ALIGN_TOP_MID, 0, 3);
        lv_obj_t *caption = label(tile, captions[i], 0, 35, &font_cn_24, CMuted);
        lv_obj_align(caption, LV_ALIGN_TOP_MID, 0, 35);
    }
    button(home, "学习", 16, 426, 140, 44, ActTabHome, CPrimary, 0xffffff);
    button(home, "词本", 170, 426, 140, 44, ActTabBook, CCard, CInk);
    button(home, "设置", 324, 426, 140, 44, ActTabSettings, CCard, CInk);
}

void WordsApp::buildStudyPage() {
    lv_obj_t *study = pages_[PageStudy];
    studyMode_ = label(study, "英译中", 20, 12, &font_cn_28, CPrimary);
    studyCount_ = label(study, "0/0", 180, 14, &font_cn_24, CMuted);
    lv_obj_set_width(studyCount_, 224);
    lv_obj_set_style_text_align(studyCount_, LV_TEXT_ALIGN_RIGHT, 0);
    iconButton(study, LV_SYMBOL_CLOSE, 424, 8, 40, 40, ActQuit, CCard);
    studyProgress_ = lv_bar_create(study);
    lv_obj_remove_style_all(studyProgress_);
    lv_obj_set_pos(studyProgress_, 16, 52);
    lv_obj_set_size(studyProgress_, 448, 4);
    lv_obj_set_style_bg_color(studyProgress_, lv_color_hex(CLine), 0);
    lv_obj_set_style_bg_opa(studyProgress_, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(studyProgress_, 2, 0);
    lv_obj_set_style_bg_color(studyProgress_, lv_color_hex(CPrimary), LV_PART_INDICATOR);
    lv_bar_set_range(studyProgress_, 0, 100);

    studyCard_ = card(study, 16, 64, 448, 124, CCard, 16);
    readingScroll(studyCard_);
    lv_obj_set_scroll_dir(studyCard_, LV_DIR_VER);
    lv_obj_remove_flag(studyCard_, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
    lv_obj_set_style_pad_bottom(studyCard_, 12, 0);
    studyPrompt_ = wrapLabel(studyCard_, "", 16, 12, 416, &lv_font_montserrat_44, CInk);
    lv_obj_set_style_text_align(studyPrompt_, LV_TEXT_ALIGN_CENTER, 0);
    studyPlay_ = button(studyCard_, "点击播放发音", 84, 58, 280, 54, ActSpeak, CPrimary, 0xffffff);
    lv_obj_add_flag(studyPlay_, LV_OBJ_FLAG_HIDDEN);

    // Long choices grow vertically; the viewport scrolls instead of shrinking text.
    optionList_ = card(study, 16, 196, 448, 272, CBg, 0);
    readingScroll(optionList_);
    lv_obj_remove_flag(optionList_, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
    lv_obj_set_scroll_dir(optionList_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(optionList_, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_pad_right(optionList_, 6, 0);
    lv_obj_set_flex_flow(optionList_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(optionList_, 8, 0);
    for (int i = 0; i < 4; ++i) {
        optionBtn_[i] = button(optionList_, "", 0, 0, 442, 62, ActAnswer0 + i, CCard, CInk);
        lv_obj_remove_flag(optionBtn_[i], LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_border_width(optionBtn_[i], 1, 0);
        lv_obj_set_style_border_color(optionBtn_[i], lv_color_hex(CLine), 0);
        optionLabel_[i] = lv_obj_get_child(optionBtn_[i], 0);
        lv_obj_set_width(optionLabel_[i], 410);
    }

    spellArea_ = card(study, 16, 196, 448, 272, CBg, 0);
    spellInput_ = lv_textarea_create(spellArea_);
    lv_obj_set_pos(spellInput_, 0, 0);
    lv_obj_set_size(spellInput_, 296, 56);
    lv_textarea_set_one_line(spellInput_, true);
    lv_textarea_set_placeholder_text(spellInput_, "输入英文单词");
    lv_obj_set_style_text_font(spellInput_, &font_cn_28, 0);
    lv_obj_set_style_pad_all(spellInput_, 8, 0);
    lv_obj_set_style_border_color(spellInput_, lv_color_hex(CPrimary), 0);
    lv_obj_set_style_border_width(spellInput_, 2, 0);
    lv_obj_set_style_radius(spellInput_, 12, 0);
    btnHint_ = button(spellArea_, "提示", 304, 0, 144, 56, ActHint, CChip, CPrimary);
    button(spellArea_, "提交", 0, 224, 448, 48, ActSpellSubmit, CPrimary, 0xffffff);
    lv_obj_add_flag(spellArea_, LV_OBJ_FLAG_HIDDEN);

    answerPanel_ = card(study, 16, 64, 448, 334, CCard, 16);
    readingScroll(answerPanel_);
    lv_obj_remove_flag(answerPanel_, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
    lv_obj_set_scroll_dir(answerPanel_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(answerPanel_, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_pad_all(answerPanel_, 20, 0);
    lv_obj_set_flex_flow(answerPanel_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(answerPanel_, 12, 0);
    answerVerdict_ = wrapLabel(answerPanel_, "", 0, 0, 408, &font_cn_24, COk);
    answerWord_ = wrapLabel(answerPanel_, "", 0, 0, 408, &lv_font_montserrat_44, CInk);
    answerIpa_ = wrapLabel(answerPanel_, "", 0, 0, 408, &font_cn_28, CMuted);
    answerMean_ = wrapLabel(answerPanel_, "", 0, 0, 408, &font_cn_32, CInk);
    answerExample_ = wrapLabel(answerPanel_, "", 0, 0, 408, &font_cn_28, CMuted);
    lv_obj_add_flag(answerPanel_, LV_OBJ_FLAG_HIDDEN);

    btnSpeak_ = button(study, "发音", 16, 412, 140, 56, ActSpeak, CCard, CInk);
    btnAi_ = button(study, "AI 助记", 170, 412, 140, 56, ActAi, CChip, CPrimary);
    btnContinue_ = button(study, "继续", 324, 412, 140, 56, ActContinue, CPrimary, 0xffffff);
    for (lv_obj_t *b : {btnSpeak_, btnAi_, btnContinue_}) lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
}

void WordsApp::buildBookPage() {
    lv_obj_t *book = pages_[PageBook];
    label(book, "词本", 20, 12, &font_cn_32, CInk);
    button(book, "返回", 352, 8, 112, 44, ActTabHome, CPrimary, 0xffffff);
    button(book, "全部", 16, 64, 140, 44, ActFilterAll, CChip, CPrimary);
    button(book, "待复习", 170, 64, 140, 44, ActFilterDue, CCard, CInk);
    button(book, "已掌握", 324, 64, 140, 44, ActFilterMastered, CCard, CInk);
    bookList_ = card(book, 16, 120, 448, 286, CCard, 16);
    readingScroll(bookList_);
    lv_obj_set_scroll_dir(bookList_, LV_DIR_VER);
    lv_obj_set_style_pad_all(bookList_, 16, 0);
    lv_obj_set_flex_flow(bookList_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(bookList_, 16, 0);
    bookPageLabel_ = wrapLabel(book, "1/1", 104, 420, 272, &font_cn_24, CMuted);
    lv_obj_set_style_text_align(bookPageLabel_, LV_TEXT_ALIGN_CENTER, 0);
    button(book, "<", 16, 416, 80, 48, ActBookPrev, CCard, CInk);
    button(book, ">", 384, 416, 80, 48, ActBookNext, CCard, CInk);
}

void WordsApp::buildSettingsPage() {
    lv_obj_t *set = pages_[PageSettings];
    label(set, "设置", 20, 12, &font_cn_32, CInk);
    button(set, "完成", 352, 8, 112, 44, ActTabHome, CPrimary, 0xffffff, &font_cn_24);
    lv_obj_t *scroll = card(set, 0, 64, 480, 416, CBg, 0);
    readingScroll(scroll);
    lv_obj_add_flag(scroll, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_scroll_dir(scroll, LV_DIR_VER);
    lv_obj_set_style_pad_all(scroll, 0, 0);

    int y = 0;
    lv_obj_t *wifiRow = card(scroll, 16, y, 448, 104, CCard, 14);
    label(wifiRow, "无线网络", 16, 10, &font_cn_28, CInk);
    setWifi_ = label(wifiRow, "未连接", 16, 58, &font_cn_28, CMuted);
    button(wifiRow, "扫描", 340, 10, 92, 44, ActScan, CChip, CPrimary);
    lv_obj_set_width(setWifi_, 416);
    lv_obj_set_height(setWifi_, 36);
    lv_label_set_long_mode(setWifi_, LV_LABEL_LONG_DOT);
    y += 116;

    lv_obj_t *bookRow = card(scroll, 16, y, 448, 104, CCard, 14);
    label(bookRow, "当前词库", 16, 10, &font_cn_28, CInk);
    setBook_ = label(bookRow, "-", 16, 58, &font_cn_28, CMuted);
    button(bookRow, "下载", 268, 10, 76, 44, ActDownload, CChip, CPrimary);
    button(bookRow, "内置", 352, 10, 76, 44, ActUseBuiltin, 0xffffff, CInk);
    lv_obj_set_width(setBook_, 416);
    lv_obj_set_height(setBook_, 36);
    lv_label_set_long_mode(setBook_, LV_LABEL_LONG_DOT);
    y += 116;

    lv_obj_t *urlRow = card(scroll, 16, y, 448, 104, CCard, 14);
    label(urlRow, "下载地址", 16, 8, &font_cn_28, CInk);
    setUrl_ = wrapLabel(urlRow, "-", 16, 58, 416, &font_cn_28, CMuted);
    lv_obj_set_height(setUrl_, 36);
    lv_label_set_long_mode(setUrl_, LV_LABEL_LONG_DOT);
    button(urlRow, "修改", 340, 10, 92, 44, ActEditUrl, 0xffffff, CInk);
    y += 116;

    lv_obj_t *newRow = card(scroll, 16, y, 448, 72, CCard, 14);
    label(newRow, "每日新词", 16, 20, &font_cn_28, CInk);
    button(newRow, "-", 248, 12, 48, 48, ActNewDown, CChip, CInk);
    setDaily_ = label(newRow, "20", 306, 22, &lv_font_montserrat_28, CInk);
    button(newRow, "+", 384, 12, 48, 48, ActNewUp, CChip, CInk);
    y += 84;

    lv_obj_t *volRow = card(scroll, 16, y, 448, 72, CCard, 14);
    label(volRow, "发音音量", 16, 20, &font_cn_28, CInk);
    button(volRow, "-", 248, 12, 48, 48, ActVolDown, CChip, CInk);
    setVolume_ = label(volRow, "70", 306, 22, &lv_font_montserrat_28, CInk);
    button(volRow, "+", 384, 12, 48, 48, ActVolUp, CChip, CInk);
    y += 84;

    lv_obj_t *audioRow = card(scroll, 16, y, 448, 72, CCard, 14);
    label(audioRow, "听音题型", 16, 20, &font_cn_28, CInk);
    setAudio_ = button(audioRow, "开", 340, 12, 92, 48, ActToggleAudio, CChip, CPrimary);
    y += 84;

    lv_obj_t *aiRow = card(scroll, 16, y, 448, 104, CCard, 14);
    label(aiRow, "AI 助记", 16, 8, &font_cn_28, CInk);
    setAi_ = button(aiRow, "开", 340, 10, 92, 44, ActToggleAi, CChip, CPrimary);
    button(aiRow, "填写 API Key", 16, 52, 200, 44, ActEditKey, 0xffffff, CPrimary, &font_cn_28);
    y += 116;

    lv_obj_t *fsRow = card(scroll, 16, y, 448, 72, CCard, 14);
    label(fsRow, "词库存储", 16, 20, &font_cn_28, CInk);
    setFs_ = wrapLabel(fsRow, "-", 160, 12, 272, &font_cn_24, CMuted);
    y += 84;

    lv_obj_t *resetRow = card(scroll, 16, y, 448, 72, CCard, 14);
    label(resetRow, "学习进度", 16, 20, &font_cn_28, CInk);
    button(resetRow, "重置", 340, 12, 92, 48, ActReset, CBadBg, CBad);
    y += 84;

    lv_obj_t *about = card(scroll, 16, y, 448, 178, CCard, 14);
    label(about, "关于", 16, 8, &font_cn_28, CInk);
    wrapLabel(about, "Words 1.1 · 高考考纲词汇 · ESP32-S3 AMOLED 2.16", 16, 46, 416, &font_cn_28, CMuted);
    wrapLabel(about, "词库来源：公开高考 3500 词表，例句来自开源词书", 16, 112, 416, &font_cn_24, CMuted);
}
void WordsApp::showPage(Page page) {
    if (page_ != page) {
        if (page_ == PageBook || page_ == PageSettings) dropPage(page_);
        else if (page_ == PageStudy && phase_ == PhaseIdle) dropPage(page_);
    }
    page_ = page;
    ensurePage(page);
    for (int i = 0; i < PageCount; ++i) {
        if (!pages_[i]) continue;
        if (i == page) lv_obj_remove_flag(pages_[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(pages_[i], LV_OBJ_FLAG_HIDDEN);
    }
    if (page == PageHome) refreshHome();
    if (page == PageBook) { bookPage_ = 0; refreshBook(bookPage_); }
    if (page == PageSettings) refreshSettings();
}

void WordsApp::refreshHome() {
    if (!homeNew_) return;
    auto &store = vocab::Store::get();
    const uint16_t today = store.today();
    const uint16_t due = engine_.dueCount(today);
    const uint16_t fresh = std::min<uint16_t>(engine_.newCount(), store.settings().dailyNew);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%u", fresh);
    lv_label_set_text(homeNew_, buf);
    std::snprintf(buf, sizeof(buf), "%u", due);
    lv_label_set_text(homeDue_, buf);
    std::snprintf(buf, sizeof(buf), "共 %u 词", engine_.size());
    lv_label_set_text(homeDay_, buf);
    lv_label_set_text(homeBook_, bank_.name());
    const uint16_t goal = static_cast<uint16_t>(fresh + due);
    const uint16_t doneToday = (store.stats().todayDay == today) ? store.stats().todayAnswered : 0;
    std::snprintf(buf, sizeof(buf), "%u/%u", doneToday, goal);
    lv_label_set_text(homeProgress_, buf);
    lv_bar_set_range(homeBar_, 0, goal ? goal : 1);
    lv_bar_set_value(homeBar_, doneToday > goal ? goal : doneToday, LV_ANIM_OFF);
    std::snprintf(buf, sizeof(buf), "%u", engine_.masteredCount());
    lv_label_set_text(homeMastered_, buf);
    std::snprintf(buf, sizeof(buf), "%u", engine_.learningCount());
    lv_label_set_text(homeLearning_, buf);
    std::snprintf(buf, sizeof(buf), "%u", store.stats().streak);
    lv_label_set_text(homeStreak_, buf);
}

void WordsApp::refreshBook(int page) {
    if (!bookList_) return;
    lv_obj_clean(bookList_);
    const uint16_t today = vocab::Store::get().today();
    std::vector<uint16_t> items;
    items.reserve(engine_.size());
    for (uint16_t i = 0; i < engine_.size(); ++i) {
        const uint8_t box = engine_.boxOf(i);
        if (bookFilter_ == 1 && !(box > 0 && engine_.dueOf(i) <= today)) continue;
        if (bookFilter_ == 2 && box < 6) continue;
        items.push_back(i);
    }
    const int perPage = 5;
    const int pages = std::max(1, static_cast<int>((items.size() + perPage - 1) / perPage));
    if (page >= pages) page = pages - 1;
    bookPage_ = page;
    for (int row = 0; row < perPage; ++row) {
        const int index = page * perPage + row;
        if (index >= static_cast<int>(items.size())) break;
        const uint16_t w = items[index];
        const vocab::Word &word = engine_.word(w);

        lv_obj_t *line = card(bookList_, 0, 0, 416, LV_SIZE_CONTENT, CCard, 0);
        lv_obj_set_style_pad_bottom(line, 12, 0);
        lv_obj_set_style_border_width(line, 1, 0);
        lv_obj_set_style_border_side(line, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_color(line, lv_color_hex(CLine), 0);
        lv_obj_t *en = wrapLabel(line, word.word, 0, 0, 366, &lv_font_montserrat_30, CInk);
        lv_obj_update_layout(en);
        wrapLabel(line, word.cn, 0, lv_obj_get_height(en) + 8, 410, &font_cn_28, CMuted);
        char badge[16];
        std::snprintf(badge, sizeof(badge), "%u", engine_.boxOf(w));
        lv_obj_t *chip = label(line, badge, 378, 2, &lv_font_montserrat_24, CPrimary);
        lv_obj_set_style_bg_color(chip, lv_color_hex(CChip), 0);
        lv_obj_set_style_bg_opa(chip, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_all(chip, 3, 0);
        lv_obj_set_style_radius(chip, 6, 0);
    }
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d/%d · %u 词", page + 1, pages, static_cast<unsigned>(items.size()));
    lv_label_set_text(bookPageLabel_, buf);
    lv_obj_update_layout(bookList_);
    lv_obj_scroll_to_y(bookList_, 0, LV_ANIM_OFF);
}

void WordsApp::refreshSettings() {
    if (!setWifi_) return;
    auto &store = vocab::Store::get();
    char buf[128];
    if (vocab::Net::get().connected()) {
        std::snprintf(buf, sizeof(buf), "已连接 %s (%d dBm)", store.settings().ssid, vocab::Net::get().rssi());
    } else if (store.settings().ssid[0]) {
        std::snprintf(buf, sizeof(buf), "未连接，已保存 %s", store.settings().ssid);
    } else {
        std::snprintf(buf, sizeof(buf), "未连接，点击扫描");
    }
    lv_label_set_text(setWifi_, buf);
    std::snprintf(buf, sizeof(buf), "%s · %u 词", bank_.name(), bank_.count());
    lv_label_set_text(setBook_, buf);
    lv_label_set_text(setUrl_, store.settings().bookUrl);
    std::snprintf(buf, sizeof(buf), "%u", store.settings().dailyNew);
    lv_label_set_text(setDaily_, buf);
    std::snprintf(buf, sizeof(buf), "%u", store.settings().volume);
    lv_label_set_text(setVolume_, buf);
    lv_obj_t *audioCaption = lv_obj_get_child(setAudio_, 0);
    lv_label_set_text(audioCaption, store.settings().audioEnabled ? "开" : "关");
    lv_obj_t *aiCaption = lv_obj_get_child(setAi_, 0);
    lv_label_set_text(aiCaption, store.settings().aiEnabled ? "开" : "关");
    std::snprintf(buf, sizeof(buf), store.storageReady() ? "已就绪（可保存下载词库）" : "未分区，下载仅存内存");
    lv_label_set_text(setFs_, buf);
}

// ---------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------

void WordsApp::handleAction(int action) {
    auto &store = vocab::Store::get();
    switch (action) {
    case ActHome: case ActTabHome: showPage(PageHome); break;
    case ActTabBook: showPage(PageBook); break;
    case ActTabSettings: showPage(PageSettings); break;
    case ActStart: reviewOnly_ = false; startSession(false); break;
    case ActNotebook: study::wordPanel.start(lv_screen_active(),2);break;
    case ActQuickReview: reviewOnly_ = true; startSession(true); break;
    case ActAnswer0: case ActAnswer1: case ActAnswer2: case ActAnswer3:
        if (phase_ == PhaseQuestion && card_.choice) {
            selectedOption_ = action - ActAnswer0;
            markSelection();
            submitChoice(selectedOption_);
        }
        break;
    case ActSpellSubmit:
        if (phase_ == PhaseQuestion) submitSpelling();
        break;
    case ActContinue:
        if (phase_ == PhaseAnswer) {
            if (engine_.sessionActive()) nextQuestion();
            else finishSession();
        }
        break;
    case ActSpeak: speakCurrent(); break;
    case ActAiRefresh:
        if (card_.index < engine_.size()) showAiPanel();
        break;
    case ActAi:
        if (!store.settings().aiEnabled) toast("已在设置中关闭 AI 助记");
        else if (!vocab::Net::get().connected()) toast("请先在设置中连接无线网络");
        else if (!store.settings().apiKey[0]) toast("请先在设置中填写 DeepSeek API Key");
        else showAiPanel();
        break;
    case ActHint:
        if (card_.index < engine_.size()) {
            const char *w = engine_.word(card_.index).word;
            char hint[8] = {w[0], 0};
            toast(hint);
        }
        break;
    case ActQuit:
        answerPending_ = false;
        if (phase_ != PhaseIdle) {
            engine_.abandonSession();
            saveProgress();
        }
        phase_ = PhaseIdle;
        showPage(PageHome);
        break;
    case ActBookPrev: if (bookPage_ > 0) refreshBook(bookPage_ - 1); break;
    case ActBookNext: refreshBook(bookPage_ + 1); break;
    case ActFilterAll: bookFilter_ = 0; refreshBook(0); break;
    case ActFilterDue: bookFilter_ = 1; refreshBook(0); break;
    case ActFilterMastered: bookFilter_ = 2; refreshBook(0); break;
    case ActScan: showWifiScan(); break;
    case ActDownload: queueJob(JobDownload, store.settings().bookUrl); break;
    case ActEditUrl: showTextInput("词库下载地址（支持 http/https）", store.settings().bookUrl, ActApplyUrl, false); break;
    case ActEditKey: showTextInput("DeepSeek API Key", store.settings().apiKey, ActApplyKey, true); break;
    case ActApplyUrl:
        if (inputBox_) pendingText_ = lv_textarea_get_text(inputBox_);
        std::snprintf(store.settings().bookUrl, sizeof(store.settings().bookUrl), "%s", pendingText_.c_str());
        store.saveSettings();
        closeModal();
        refreshSettings();
        toast("地址已保存");
        break;
    case ActApplyKey:
        if (inputBox_) pendingText_ = lv_textarea_get_text(inputBox_);
        std::snprintf(store.settings().apiKey, sizeof(store.settings().apiKey), "%s", pendingText_.c_str());
        store.saveSettings();
        closeModal();
        refreshSettings();
        toast(pendingText_.empty() ? "已清空 API Key" : "API Key 已保存");
        break;
    case ActWifiJoin: {
        vocab::Net::get().invalidatePendingRequests();
        const char *ssid = pendingText_.c_str();
        std::string pass;
        if (inputBox_) pass = lv_textarea_get_text(inputBox_);
        closeModal();
        std::snprintf(store.settings().ssid, sizeof(store.settings().ssid), "%s", ssid);
        std::snprintf(store.settings().pass, sizeof(store.settings().pass), "%s", pass.c_str());
        store.saveSettings();
        queueJob(JobWifiJoin, ssid);
        setBusy("正在连接…");
        break;
    }
    case ActWifiCancel: closeModal(); break;
    case ActModalClose: closeModal(); break;
    case ActUseBuiltin:
        std::memset(store.settings().bookPath, 0, sizeof(store.settings().bookPath));
        store.saveSettings();
        if (bank_.loadBuiltin()) {
            engine_.bind(bank_.words(), bank_.count());
            engine_.randomize(esp_random());
            refreshHome();
            refreshSettings();
            toast("已切回内置词库");
        }
        break;
    case ActReset:
        engine_.clearProgress();
        store.resetProgress();
        refreshHome();
        toast("进度已重置");
        break;
    case ActVolDown: case ActVolUp: {
        int v = store.settings().volume + (action == ActVolUp ? 10 : -10);
        if (v < 0) v = 0;
        if (v > 100) v = 100;
        store.settings().volume = static_cast<uint8_t>(v);
        vocab::Speaker::get().setVolume(static_cast<uint8_t>(v));
        store.saveSettings();
        refreshSettings();
        break;
    }
    case ActNewDown: case ActNewUp: {
        int v = store.settings().dailyNew + (action == ActNewUp ? 5 : -5);
        if (v < 5) v = 5;
        if (v > 60) v = 60;
        store.settings().dailyNew = static_cast<uint16_t>(v);
        store.saveSettings();
        refreshSettings();
        break;
    }
    case ActToggleAudio:
        store.settings().audioEnabled = !store.settings().audioEnabled;
        store.saveSettings();
        refreshSettings();
        break;
    case ActToggleAi:
        store.settings().aiEnabled = !store.settings().aiEnabled;
        store.saveSettings();
        refreshSettings();
        break;
    default: break;
    }
}

// ---------------------------------------------------------------------------
// Study flow
// ---------------------------------------------------------------------------

void WordsApp::startSession(bool reviewOnly) {
    auto &store = vocab::Store::get();
    const uint16_t today = store.today();
    engine_.allowListen(store.settings().audioEnabled == 1);
    engine_.beginSession(today, reviewOnly ? 0 : store.settings().dailyNew, reviewOnly ? 80 : 60);
    ESP_LOGI(Tag, "session begin: active=%d planned=%u dailyNew=%u", engine_.sessionActive() ? 1 : 0,
             static_cast<unsigned>(engine_.planned()), static_cast<unsigned>(store.settings().dailyNew));
    if (!engine_.sessionActive()) {
        toast("今天没有待复习的词，休息一下吧");
        return;
    }
    if (store.stats().lastStudyDay != today) {
        if (store.stats().lastStudyDay + 1 >= today) store.stats().streak += 1;
        else store.stats().streak = 1;
        store.stats().lastStudyDay = today;
        store.stats().todayDay = today;
        store.stats().todayAnswered = 0;
        store.stats().todayCorrect = 0;
        store.saveStats();
    }
    phase_ = PhaseQuestion;
    showPage(PageStudy);
    ESP_LOGI(Tag, "session page: internal=%u psram=%u", static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
    nextQuestion();
}

void WordsApp::nextQuestion() {
    if (!engine_.nextCard(card_)) {
        finishSession();
        return;
    }
    phase_ = PhaseQuestion;
    renderQuestion();
}

void WordsApp::renderQuestion() {
    if (!studyPrompt_) return;
    buttons_.reset();
    selectedOption_ = 0;
    lv_obj_add_flag(answerPanel_, LV_OBJ_FLAG_HIDDEN);
    for (lv_obj_t *b : {btnSpeak_, btnAi_, btnContinue_}) lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(studyCard_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(optionList_, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(studyMode_, modeName(card_.mode));
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%u/%u", engine_.answered() + 1, engine_.planned());
    lv_label_set_text(studyCount_, buf);
    lv_bar_set_range(studyProgress_, 0, std::max<uint16_t>(1, engine_.planned()));
    lv_bar_set_value(studyProgress_, engine_.answered(), LV_ANIM_OFF);
    const vocab::Word &word = engine_.word(card_.index);
    lv_obj_add_flag(spellArea_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(studyPlay_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_text_font(studyPrompt_, wordFont(word.word, 416), 0);

    switch (card_.mode) {
    case vocab::ModeEnCn:
        lv_label_set_text(studyPrompt_, word.word);
        break;
    case vocab::ModeCnEn:
    case vocab::ModeSpell:
        lv_obj_set_style_text_font(studyPrompt_, &font_cn_32, 0);
        lv_label_set_text(studyPrompt_, word.cn);
        if (card_.mode == vocab::ModeSpell) {
            lv_obj_add_flag(optionList_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(spellArea_, LV_OBJ_FLAG_HIDDEN);
            lv_textarea_set_text(spellInput_, "");
            if (!keyboard_) {
                keyboard_ = lv_keyboard_create(spellArea_);
                lv_obj_set_align(keyboard_, LV_ALIGN_TOP_LEFT);
                lv_obj_set_pos(keyboard_, 0, 64);
                lv_obj_set_size(keyboard_, 448, 152);
                lv_obj_set_style_text_font(keyboard_, &lv_font_montserrat_24, LV_PART_ITEMS);
            }
            lv_keyboard_set_textarea(keyboard_, spellInput_);
        }
        break;
    case vocab::ModeListen:
        lv_obj_set_style_text_font(studyPrompt_, &font_cn_32, 0);
        lv_label_set_text(studyPrompt_, "听发音");
        lv_obj_remove_flag(studyPlay_, LV_OBJ_FLAG_HIDDEN);
        break;
    default: break;
    }
    lv_obj_update_layout(studyPrompt_);
    lv_obj_set_pos(studyPrompt_, 16, card_.mode == vocab::ModeListen ? 8 :
                   std::max(12, (124 - static_cast<int>(lv_obj_get_height(studyPrompt_))) / 2));
    lv_obj_update_layout(studyCard_);
    lv_obj_scroll_to_y(studyCard_, 0, LV_ANIM_OFF);
    for (int i = 0; i < 4 && card_.choice; ++i) {
        const vocab::Word &opt = engine_.word(card_.options[i]);
        lv_label_set_text(optionLabel_[i], card_.mode == vocab::ModeEnCn ? opt.cn : opt.word);
        lv_obj_set_style_text_font(optionLabel_[i],
                                   card_.mode == vocab::ModeEnCn ? &font_cn_28 : &lv_font_montserrat_30, 0);
        lv_obj_update_layout(optionLabel_[i]);
        lv_obj_set_height(optionBtn_[i], std::max(62, static_cast<int>(lv_obj_get_height(optionLabel_[i])) + 20));
        lv_obj_center(optionLabel_[i]);
        lv_obj_set_style_bg_color(optionBtn_[i], lv_color_hex(CCard), 0);
        lv_obj_set_style_border_color(optionBtn_[i], lv_color_hex(CLine), 0);
        lv_obj_remove_state(optionBtn_[i], LV_STATE_DISABLED);
    }
    lv_obj_update_layout(optionList_);
    lv_obj_scroll_to_y(optionList_, 0, LV_ANIM_OFF);
    if (card_.choice) markSelection();
    if (card_.mode == vocab::ModeListen) speakCurrent();
}

void WordsApp::markSelection() {
    for (int i = 0; i < 4; ++i) {
        if (!optionBtn_[i]) continue;
        lv_obj_set_style_bg_color(optionBtn_[i], lv_color_hex(i == selectedOption_ ? CChip : CCard), 0);
        lv_obj_set_style_border_color(optionBtn_[i], lv_color_hex(i == selectedOption_ ? CPrimary : CLine), 0);
        lv_obj_set_style_border_width(optionBtn_[i], i == selectedOption_ ? 2 : 1, 0);
    }
    if (optionBtn_[selectedOption_]) lv_obj_scroll_to_view(optionBtn_[selectedOption_], LV_ANIM_OFF);
}

void WordsApp::pollKeys() {
    const uint8_t pressed = (gpio_get_level(GPIO_NUM_0) == 0 ? blocks::Buttons::Left : 0) |
                            (gpio_get_level(GPIO_NUM_18) == 0 ? blocks::Buttons::Right : 0) |
                            (gpio_get_level(GPIO_NUM_16) != 0 ? blocks::Buttons::Rotate : 0);
    const bool enabled = keysActive_ && uiAlive_ && !modalRoot_ && !answerPending_ &&
                         (page_ == PageHome || page_ == PageStudy);
    handleKeys(buttons_.poll(pressed, lv_tick_get(), enabled));
}

void WordsApp::handleKeys(uint8_t events) {
    if (!events) return;
    if(study::wordPanel.root){study::wordPanel.keys(events);return;}
    if (page_ == PageHome) {
        if (events & blocks::Buttons::Rotate) handleAction(ActStart);
    } else if (phase_ == PhaseQuestion) {
        if (card_.choice) {
            if (events & blocks::Buttons::Left) selectedOption_ = (selectedOption_ + 3) % 4;
            if (events & blocks::Buttons::Right) selectedOption_ = (selectedOption_ + 1) % 4;
            markSelection();
            if (events & blocks::Buttons::Rotate) handleAction(ActAnswer0 + selectedOption_);
        } else if (events & blocks::Buttons::Rotate) handleAction(ActSpellSubmit);
    } else if (phase_ == PhaseAnswer) {
        if (events & blocks::Buttons::Left) lv_obj_scroll_by(answerPanel_, 0, 110, LV_ANIM_OFF);
        if (events & blocks::Buttons::Right) lv_obj_scroll_by(answerPanel_, 0, -110, LV_ANIM_OFF);
        if (events & blocks::Buttons::Rotate) handleAction(ActContinue);
    }
}

void WordsApp::submitChoice(int slot) {
    const bool ok = slot == card_.answer;
    for (int i = 0; i < 4; ++i) {
        lv_obj_add_state(optionBtn_[i], LV_STATE_DISABLED);
        if (i == card_.answer) {
            lv_obj_set_style_bg_color(optionBtn_[i], lv_color_hex(COkBg), 0);
            lv_obj_set_style_border_color(optionBtn_[i], lv_color_hex(COk), 0);
        } else if (i == slot && !ok) {
            lv_obj_set_style_bg_color(optionBtn_[i], lv_color_hex(CBadBg), 0);
            lv_obj_set_style_border_color(optionBtn_[i], lv_color_hex(CBad), 0);
        }
    }
    engine_.submit(ok);
    updateStats(ok);
    scheduleAnswer(ok);
}

void WordsApp::submitSpelling() {
    const std::string typed = lower(trim(lv_textarea_get_text(spellInput_)));
    const std::string target = lower(engine_.word(card_.index).word);
    const bool ok = !typed.empty() && typed == target;
    engine_.submit(ok);
    updateStats(ok);
    scheduleAnswer(ok);
}

void WordsApp::scheduleAnswer(bool correct) {
    phase_ = PhaseAnswer;
    answerPending_ = true;
    answerCorrect_ = correct;
    if (!answerTimer_) {
        answerTimer_ = lv_timer_create([](lv_timer_t *t) {
            auto *self = static_cast<WordsApp *>(lv_timer_get_user_data(t));
            lv_timer_pause(t);
            if (!self->answerPending_ || !self->uiAlive_) return;
            if (self->page_ != PageStudy || self->phase_ != PhaseAnswer) { self->answerPending_ = false; return; }
            self->answerPending_ = false;
            self->renderAnswer(self->answerCorrect_);
        }, 750, this);
    }
    lv_timer_reset(answerTimer_);
    lv_timer_resume(answerTimer_);
}

void WordsApp::renderAnswer(bool correct) {
    buttons_.reset();
    phase_ = PhaseAnswer;
    const vocab::Word &word = engine_.word(card_.index);
    lv_obj_add_flag(optionList_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(spellArea_, LV_OBJ_FLAG_HIDDEN);
    if (keyboard_) { lv_obj_delete(keyboard_); keyboard_ = nullptr; }  // 40 buttons are expensive
    lv_obj_add_flag(studyCard_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(answerPanel_, LV_OBJ_FLAG_HIDDEN);

    lv_label_set_text(answerVerdict_, correct ? "回答正确" : "再接再厉");
    lv_obj_set_style_text_color(answerVerdict_, lv_color_hex(correct ? COk : CBad), 0);
    lv_label_set_text(answerWord_, word.word);
    lv_obj_set_style_text_font(answerWord_, wordFont(word.word, 408), 0);
    char buf[96];
    if (word.ipa[0]) std::snprintf(buf, sizeof(buf), "/%s/", word.ipa);
    else buf[0] = 0;
    lv_label_set_text(answerIpa_, buf);
    lv_label_set_text(answerMean_, word.cn);
    if (word.example[0]) {
        const std::string example = std::string(word.example) + "\n\n" + word.exampleCn;
        lv_label_set_text(answerExample_, example.c_str());
    } else {
        lv_label_set_text(answerExample_, "");
    }
    lv_obj_update_layout(answerPanel_);
    lv_obj_scroll_to_y(answerPanel_, 0, LV_ANIM_OFF);
    lv_label_set_text(studyMode_, modeName(card_.mode));
    std::snprintf(buf, sizeof(buf), "%u/%u", engine_.answered(), engine_.planned());
    lv_label_set_text(studyCount_, buf);
    lv_bar_set_value(studyProgress_, engine_.answered(), LV_ANIM_OFF);
    for (lv_obj_t *b : {btnSpeak_, btnAi_, btnContinue_}) lv_obj_remove_flag(b, LV_OBJ_FLAG_HIDDEN);
    if (!correct) speakCurrent();
}

void WordsApp::speakCurrent() {
    auto &store = vocab::Store::get();
    if (!store.settings().audioEnabled) { toast("已关闭发音"); return; }
    if (!vocab::Net::get().connected()) { toast("无网络，无法在线发音"); return; }
    if (card_.index >= engine_.size()) return;
    queueJob(JobSpeak, engine_.word(card_.index).word);
}

void WordsApp::updateStats(bool correct) {
    if(!correct && bank_.count()>=4){
        auto &word=engine_.word(card_.index);
        study::Quiz quiz;
        quiz.ask=std::string("选择英文  ")+word.cn;
        quiz.opt[0]=word.word;
        for(int i=1;i<4;i++)quiz.opt[i]=engine_.word((card_.index+i)%bank_.count()).word;
        quiz.why=std::string(word.word)+"  "+word.cn;
        study::book.record(quiz,false);
    }
    auto &store = vocab::Store::get();
    const uint16_t today = store.today();
    if (store.stats().todayDay != today) {
        store.stats().todayDay = today;
        store.stats().todayAnswered = 0;
        store.stats().todayCorrect = 0;
    }
    store.stats().todayAnswered++;
    if (correct) store.stats().todayCorrect++;
    store.stats().totalAnswered++;
    if (correct) store.stats().totalCorrect++;
    dirty_ = true;
    if (engine_.answered() % 10 == 0) saveProgress();
}

void WordsApp::finishSession() {
    phase_ = PhaseIdle;
    saveProgress();
    vocab::Store::get().flushStats();
    char buf[96];
    std::snprintf(buf, sizeof(buf), "本次完成 %u 题，答对 %u 题", engine_.answered(), engine_.correct());
    toast(buf);
    showPage(PageHome);
}

void WordsApp::saveProgress() {
    if (!engine_.size()) return;
    std::vector<uint8_t> buffer(engine_.progressBytes());
    const std::size_t len = engine_.saveProgress(buffer.data(), buffer.size());
    if (len) vocab::Store::get().saveProgress(buffer.data(), len);
    dirty_ = false;
}

// ---------------------------------------------------------------------------
// Modal + jobs
// ---------------------------------------------------------------------------

void WordsApp::openModal(const char *title, int height) {
    closeModal();
    modalRoot_ = card(lv_screen_active(), 0, 0, 480, 480, 0x111827, 0);
    lv_obj_set_style_bg_opa(modalRoot_, LV_OPA_50, 0);
    lv_obj_add_flag(modalRoot_, LV_OBJ_FLAG_CLICKABLE);  // swallow taps behind the dialog
    int w = 440;
    lv_obj_t *panel = card(modalRoot_, (480 - w) / 2, (480 - height) / 2, w, height, CCard, 16);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICKABLE);
    label(panel, title, 16, 12, &font_cn_28, CInk);
    lv_obj_set_width(panel, w);
    modalRoot_->user_data = panel;
}

void WordsApp::closeModal() {
    if (modalRoot_) {
        lv_obj_delete(modalRoot_);
        modalRoot_ = nullptr;
    }
    inputBox_ = nullptr;
    pendingList_ = nullptr;
    pendingTextLabel_ = nullptr;
}

void WordsApp::toast(const char *text) {
    if (!toastLabel_) return;
    lv_label_set_text(toastLabel_, text);
    lv_obj_align(toastLabel_, LV_ALIGN_BOTTOM_MID, 0, -16);
    lv_obj_remove_flag(toastLabel_, LV_OBJ_FLAG_HIDDEN);
}

void WordsApp::setBusy(const char *text) {
    if (!busyLabel_) return;
    lv_label_set_text(busyLabel_, text);
    lv_obj_set_width(busyLabel_, 400);
    lv_obj_center(busyLabel_);
    lv_obj_remove_flag(busyLabel_, LV_OBJ_FLAG_HIDDEN);
}

void WordsApp::clearBusy() {
    if (busyLabel_) lv_obj_add_flag(busyLabel_, LV_OBJ_FLAG_HIDDEN);
}

void WordsApp::queueJob(int kind, std::string arg) {
    if (!jobQueue) return;
    auto *job = new Job{this, kind, std::move(arg)};
    if (xQueueSend(jobQueue, &job, 0) != pdTRUE) {
        delete job;
        toast("上一个任务还没结束");
    }
}

void WordsApp::showTextInput(const char *title, const std::string &value, int action, bool secret) {
    openModal(title, 392);
    lv_obj_t *panel = static_cast<lv_obj_t *>(modalRoot_->user_data);
    inputBox_ = lv_textarea_create(panel);
    lv_obj_set_pos(inputBox_, 16, 60);
    lv_obj_set_size(inputBox_, 408, 56);
    lv_textarea_set_one_line(inputBox_, true);
    lv_textarea_set_text(inputBox_, value.c_str());
    lv_textarea_set_password_mode(inputBox_, secret);
    lv_obj_set_style_text_font(inputBox_, &font_cn_28, 0);
    lv_obj_set_style_pad_all(inputBox_, 8, 0);
    lv_obj_set_style_border_color(inputBox_, lv_color_hex(CPrimary), 0);
    lv_obj_set_style_border_width(inputBox_, 2, 0);

    lv_obj_t *kb = lv_keyboard_create(panel);
    lv_obj_set_align(kb, LV_ALIGN_TOP_LEFT);
    lv_obj_set_pos(kb, 8, 128);
    lv_obj_set_size(kb, 424, 184);
    lv_obj_set_style_text_font(kb, &lv_font_montserrat_24, LV_PART_ITEMS);
    lv_keyboard_set_textarea(kb, inputBox_);
    lv_obj_add_event_cb(kb, [](lv_event_t *event) {
        auto *self = static_cast<WordsApp *>(lv_event_get_user_data(event));
        if (lv_event_get_code(event) == LV_EVENT_READY) self->handleAction(self->pendingAction_);
    }, LV_EVENT_ALL, this);

    button(panel, "取消", 16, 328, 180, 48, ActModalClose, 0xffffff, CInk);
    button(panel, "确定", 244, 328, 180, 48, action, CPrimary, 0xffffff);
    pendingAction_ = action;
}

void WordsApp::showWifiScan() {
    openModal("选择无线网络", 432);
    lv_obj_t *panel = static_cast<lv_obj_t *>(modalRoot_->user_data);
    lv_obj_t *list = card(panel, 12, 60, 416, 300, CBg, 12);
    readingScroll(list);
    lv_obj_set_style_pad_all(list, 8, 0);
    button(panel, "重新扫描", 16, 372, 180, 48, ActModalClose, 0xffffff, CInk);
    button(panel, "取消", 244, 372, 180, 48, ActWifiCancel, 0xffffff, CInk);
    pendingList_ = list;
    setBusy("正在扫描 Wi-Fi…");
    queueJob(JobWifiScan, "");
}

void WordsApp::showAiPanel() {
    openModal("AI 助记", 432);
    lv_obj_t *panel = static_cast<lv_obj_t *>(modalRoot_->user_data);
    lv_obj_t *body = card(panel, 12, 60, 416, 300, CBg, 12);
    readingScroll(body);
    lv_obj_add_flag(body, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_pad_all(body, 10, 0);
    lv_obj_t *text = wrapLabel(body, "正在生成…", 0, 0, 390, &font_cn_28, CInk);
    lv_obj_set_height(text, LV_SIZE_CONTENT);
    button(panel, "关闭", 16, 372, 180, 48, ActModalClose, 0xffffff, CInk);
    button(panel, "重新生成", 244, 372, 180, 48, ActAiRefresh, CChip, CPrimary);
    pendingTextLabel_ = text;
    pendingText_.clear();
    queueJob(JobAi, engine_.size() ? engine_.word(card_.index).word : "");
}

// ---------------------------------------------------------------------------
// Worker
// ---------------------------------------------------------------------------

void WordsApp::handleJob(int kind, const std::string &arg) {
    auto &store = vocab::Store::get();
    switch (kind) {
    case JobSpeak: {
        char url[256];
        std::snprintf(url, sizeof(url), TtsUrl, urlEncode(arg).c_str());
        std::string mp3;
        if (!vocab::Net::get().fetch(url, nullptr, nullptr, mp3, 12000, 256 * 1024)) {
            postUi([this]() { toast("发音下载失败"); });
            break;
        }
        if (!vocab::Speaker::get().ready()) {
            vocab::Speaker::get().begin();
            vocab::Speaker::get().setVolume(store.settings().volume);
            logHeap("audio-ready");
        }
        const bool ok = vocab::Speaker::get().playMp3(reinterpret_cast<const uint8_t *>(mp3.data()), mp3.size());
        if (!ok) postUi([this]() { toast("音频解码失败"); });
        break;
    }
    case JobAi: {
        if (!arg.empty()) {
            const auto cached = aiCache_.find(arg);
            if (cached != aiCache_.end()) {
                const std::string text = cached->second;
                postUi([this, text]() {
                    if (pendingTextLabel_) lv_label_set_text(pendingTextLabel_, text.c_str());
                    clearBusy();
                });
                break;
            }
        }
        const vocab::Word &word = engine_.word(card_.index);
        char prompt[512];
        std::snprintf(prompt, sizeof(prompt),
                      "单词：%s，音标/%s/，释义：%s。请用中文给高中生写一句好记的助记（可拆词、联想或谐音），"
                      "再给一个简短英文例句和中文翻译。格式：第一行“助记：”，第二行“例句：”，第三行“翻译：”。不要多余内容。",
                      word.word, word.ipa, word.cn);
        std::string escaped;
        for (const char *p = prompt; *p; ++p) {
            if (*p == '"' || *p == '\\') { escaped += '\\'; escaped += *p; }
            else if (*p == '\n') escaped += "\\n";
            else escaped += *p;
        }
        std::string body = "{\"model\":\"deepseek-chat\",\"messages\":[{\"role\":\"system\",\"content\":\"你是高中英语老师，回答简洁、口语化。\"},{\"role\":\"user\",\"content\":\"" + escaped + "\"}],\"max_tokens\":260,\"temperature\":0.8}";
        std::string response;
        if (!vocab::Net::get().fetch(AiUrl, body.c_str(), store.settings().apiKey, response, 30000, 32 * 1024)) {
            postUi([this]() { toast("AI 请求失败，请检查 Key 与网络"); });
            break;
        }
        std::string content;
        cJSON *root = cJSON_ParseWithLength(response.c_str(), response.size());
        if (root) {
            cJSON *choices = cJSON_GetObjectItem(root, "choices");
            if (cJSON_IsArray(choices)) {
                cJSON *first = cJSON_GetArrayItem(choices, 0);
                cJSON *message = cJSON_GetObjectItem(first, "message");
                cJSON *text = cJSON_GetObjectItem(message, "content");
                if (cJSON_IsString(text)) content = text->valuestring;
            }
            cJSON_Delete(root);
        }
        if (content.empty()) {
            postUi([this, response]() {
                if (pendingTextLabel_) lv_label_set_text(pendingTextLabel_, ("解析失败：" + response).c_str());
            });
            break;
        }
        const std::string wordKey = arg;
        postUi([this, content, wordKey]() mutable {
            if (!wordKey.empty()) aiCache_[wordKey] = content;
            if (pendingTextLabel_) lv_label_set_text(pendingTextLabel_, content.c_str());
            clearBusy();
        });
        break;
    }
    case JobDownload: {
        std::string text;
        if (!vocab::Net::get().fetch(arg.c_str(), nullptr, nullptr, text, 30000, 3 * 1024 * 1024)) {
            postUi([this]() { clearBusy(); toast("下载失败，请检查网络或地址"); });
            break;
        }
        postUi([this, text]() {
            clearBusy();
            auto &st = vocab::Store::get();
            bool saved = false;
            if (st.storageReady() && st.saveBook(text.data(), text.size())) {
                auto *buffer = static_cast<char *>(heap_caps_malloc(768 * 1024, MALLOC_CAP_SPIRAM));
                if (buffer) {
                    const std::size_t len = st.loadBook(buffer, 768 * 1024);
                    saved = len && bank_.loadText(buffer, len, "下载词库");
                    free(buffer);
                }
            }
            if (saved) {
                std::snprintf(st.settings().bookPath, sizeof(st.settings().bookPath), "net");
                st.saveSettings();
                engine_.bind(bank_.words(), bank_.count());
                engine_.randomize(esp_random());
                refreshHome();
                refreshSettings();
                char buf[64];
                std::snprintf(buf, sizeof(buf), "已切换：%u 词", bank_.count());
                toast(buf);
            } else if (bank_.loadText(text.data(), text.size(), "下载词库")) {
                engine_.bind(bank_.words(), bank_.count());
                engine_.randomize(esp_random());
                refreshHome();
                refreshSettings();
                toast("已加载到内存（重启后失效）");
            } else {
                toast("词库格式无法识别");
            }
        });
        break;
    }
    case JobSelfTest:
#if VOCAB_SELFTEST
        {
        ESP_LOGI(Tag, "selftest: wifi=%d heap internal=%u psram=%u", vocab::Net::get().connected(),
                 static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
                 static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
        if (!vocab::Net::get().connected()) {
            ESP_LOGW(Tag, "selftest: no wifi, skipping network checks");
            break;
        }
        {
            struct addrinfo hints{}, *res = nullptr;
            hints.ai_family = AF_INET;
            hints.ai_socktype = SOCK_STREAM;
            const int rc = getaddrinfo("dict.youdao.com", "443", &hints, &res);
            if (rc == 0 && res) {
                char ip[32] = {0};
                inet_ntoa_r(reinterpret_cast<struct sockaddr_in *>(res->ai_addr)->sin_addr, ip, sizeof(ip));
                const int sock = socket(AF_INET, SOCK_STREAM, 0);
                const int cr = sock >= 0 ? connect(sock, res->ai_addr, res->ai_addrlen) : -1;
                ESP_LOGI(Tag, "selftest: dns=%s tcp=%d errno=%d", ip, cr, errno);
                if (sock >= 0) ::close(sock);
                freeaddrinfo(res);
            } else {
                ESP_LOGW(Tag, "selftest: dns failed rc=%d", rc);
            }
            std::string plain;
            const bool http = vocab::Net::get().fetch("http://connect.rom.miui.com/generate_204", nullptr, nullptr,
                                                      plain, 8000, 4096);
            ESP_LOGI(Tag, "selftest: plain http=%d bytes=%u heap=%u", http, static_cast<unsigned>(plain.size()),
                     static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
        }
        {
            esp_log_level_set("mbedtls", ESP_LOG_DEBUG);
            esp_log_level_set("esp-tls", ESP_LOG_DEBUG);
            esp_tls_cfg_t tcfg = {};
            tcfg.crt_bundle_attach = esp_crt_bundle_attach;
            esp_tls_t *tls = esp_tls_init();
            if (tls) {
                const int rc = esp_tls_conn_new_sync("dict.youdao.com", std::strlen("dict.youdao.com"), 443, &tcfg, tls);
                int code = 0, flags = 0;
                esp_tls_error_handle_t eh = nullptr;
                if (esp_tls_get_error_handle(tls, &eh) == ESP_OK && eh) {
                    code = eh->esp_tls_error_code;
                    flags = eh->esp_tls_flags;
                }
                ESP_LOGI(Tag, "selftest: tls=%d tls_code=%d verify_flags=0x%x largest_dma=%u", rc, code, flags,
                         static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)));
                esp_tls_conn_destroy(tls);
            }
        }
        char url[256];
        std::snprintf(url, sizeof(url), TtsUrl, urlEncode(arg).c_str());
        std::string mp3;
        const bool fetched = vocab::Net::get().fetch(url, nullptr, nullptr, mp3, 15000, 256 * 1024);
        ESP_LOGI(Tag, "selftest: after tts heap=%u", static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
        ESP_LOGI(Tag, "selftest: tts fetch=%d bytes=%u", fetched, static_cast<unsigned>(mp3.size()));
        if (fetched) {
            if (!vocab::Speaker::get().ready()) {
                const bool opened = vocab::Speaker::get().begin();
                vocab::Speaker::get().setVolume(store.settings().volume);
                ESP_LOGI(Tag, "selftest: speaker open=%d internal=%u", opened,
                         static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
            }
            const bool played = vocab::Speaker::get().playMp3(reinterpret_cast<const uint8_t *>(mp3.data()), mp3.size());
            ESP_LOGI(Tag, "selftest: playback=%d", played);
        }
        std::string response;
        const char *body = "{\"model\":\"deepseek-chat\",\"messages\":[{\"role\":\"user\",\"content\":\"reply with OK only\"}],\"max_tokens\":8}";
        const bool ai = vocab::Net::get().fetch(AiUrl, body, store.settings().apiKey, response, 30000, 8 * 1024);
        ESP_LOGI(Tag, "selftest: deepseek=%d body=%.120s", ai, response.c_str());
        postUi([this, ai]() { toast(ai ? "自检通过" : "自检：AI 请求失败"); });
        break;
    }
#else
        break;
#endif

    case JobWifiScan: {
        std::array<vocab::ApInfo, 16> aps{};
        const int count = vocab::Net::get().scan(aps.data(), 16);
        postUi([this, count, aps]() {
            clearBusy();
            if (!pendingList_) return;
            lv_obj_clean(pendingList_);
            if (count <= 0) {
                label(pendingList_, "没有扫描到网络", 12, 12, &font_cn_28, CMuted);
                return;
            }
            for (int i = 0; i < count; ++i) {
                lv_obj_t *row = card(pendingList_, 0, i * 60, 392, 56, CCard, 10);
                lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
                char text[64];
                std::snprintf(text, sizeof(text), "%s  %d", aps[i].ssid, aps[i].rssi);
                lv_obj_t *nameLabel = wrapLabel(row, text, 10, 12, 372, &font_cn_28, CInk);
                lv_obj_set_height(nameLabel, 36);
                lv_label_set_long_mode(nameLabel, LV_LABEL_LONG_DOT);
                auto *name = new std::string(aps[i].ssid);
                lv_obj_add_event_cb(row, [](lv_event_t *event) {
                    auto *self = static_cast<WordsApp *>(lv_event_get_user_data(event));
                    auto *ssidPtr = static_cast<std::string *>(lv_obj_get_user_data(static_cast<lv_obj_t *>(lv_event_get_target(event))));
                    if (!ssidPtr) return;
                    self->showWifiPassword(ssidPtr->c_str());
                }, LV_EVENT_CLICKED, this);
                lv_obj_set_user_data(row, name);
                lv_obj_add_event_cb(row, [](lv_event_t *event) {
                    auto *ptr = static_cast<std::string *>(lv_obj_get_user_data(static_cast<lv_obj_t *>(lv_event_get_target(event))));
                    delete ptr;
                }, LV_EVENT_DELETE, nullptr);
            }
        });
        break;
    }
    case JobWifiJoin: {
        store.settings().reserved &= ~(vocab::WifiDisabled | vocab::WifiAutoDisabled);
        store.saveSettings();
        vocab::Net::get().setEnabled(true);
        vocab::Net::get().connect(store.settings().ssid, store.settings().pass);
        const bool ok = vocab::Net::get().waitForIp(15000);
        if (ok) vocab::Net::get().sntpStart();
        postUi([this, ok]() {
            clearBusy();
            refreshSettings();
            toast(ok ? "Wi-Fi 连接成功" : "Wi-Fi 连接失败");
        });
        break;
    }
    default: break;
    }
}

void WordsApp::showWifiPassword(const char *ssid) {
    pendingText_ = ssid;
    showTextInput(ssid, "", ActWifiJoin, true);
}

ESP_UTILS_REGISTER_PLUGIN_WITH_CONSTRUCTOR(systems::base::App, WordsApp, "Words", []() {
    return std::shared_ptr<WordsApp>(WordsApp::requestInstance(), [](WordsApp *) {});
})

}  // namespace esp_brookesia::apps
