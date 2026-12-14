// SPDX-License-Identifier: MIT
#include "blocks_app.hpp"
#include "esp_brookesia.hpp"
#include "esp_random.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include <cstdio>
#include <memory>

namespace {
constexpr uint32_t Colors[] = {0x14222d, 0x43d9e9, 0xffd365, 0xbb8dff, 0x71de9a, 0xff788c, 0x649dff, 0xffad62};
constexpr gpio_num_t LeftKey = GPIO_NUM_0, RightKey = GPIO_NUM_18, RotateKey = GPIO_NUM_16;
lv_obj_t *label(lv_obj_t *parent, const char *text, int x, int y, uint32_t color = 0xe9f4fa) {
    auto *obj = lv_label_create(parent); lv_label_set_text(obj, text); lv_obj_set_pos(obj, x, y);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0); return obj;
}
lv_obj_t *tile(lv_obj_t *parent, int x, int y, int size) {
    auto *obj = lv_obj_create(parent); lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y); lv_obj_set_size(obj, size - 2, size - 2);
    lv_obj_set_style_radius(obj, 3, 0); lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    return obj;
}
const lv_image_dsc_t *icon() {
    static std::array<uint16_t, 112 * 112> pixels{};
    static lv_image_dsc_t image{};
    static bool initialized = false;
    if (!initialized) {
        for (int y = 0; y < 112; ++y) for (int x = 0; x < 112; ++x) {
            uint32_t c = 0x132d3f;
            const int tx = (x - 14) / 21, ty = (y - 14) / 21;
            if (x >= 14 && y >= 14 && x < 98 && y < 98 && (x - 14) % 21 < 18 && (y - 14) % 21 < 18) {
                if ((ty == 0 && tx == 1) || (ty == 1 && tx <= 2)) c = Colors[3];
                if (ty == 3 || (ty == 2 && tx == 3)) c = Colors[1];
            }
            pixels[y * 112 + x] = ((c >> 19) << 11) | (((c >> 10) & 63) << 5) | ((c >> 3) & 31);
        }
        image.header.magic = LV_IMAGE_HEADER_MAGIC; image.header.cf = LV_COLOR_FORMAT_RGB565;
        image.header.w = image.header.h = 112; image.header.stride = 224;
        image.data_size = pixels.size() * sizeof(uint16_t);
        image.data = reinterpret_cast<const uint8_t *>(pixels.data()); initialized = true;
    }
    return &image;
}
}

namespace esp_brookesia::apps {
BlocksApp *BlocksApp::requestInstance() { static BlocksApp instance; return &instance; }
BlocksApp::BlocksApp() : App("Blocks", icon(), true, false, false) {}

bool BlocksApp::init() {
    gpio_config_t config{};
    config.pin_bit_mask = (1ULL << LeftKey) | (1ULL << RightKey);
    config.mode = GPIO_MODE_INPUT;
    config.pull_up_en = GPIO_PULLUP_ENABLE;
    config.pull_down_en = GPIO_PULLDOWN_DISABLE;
    config.intr_type = GPIO_INTR_DISABLE;
    esp_err_t result = gpio_config(&config);
    if (result == ESP_OK) {
        // PWRON drives a BSS138 inverter; SYS_OUT/GPIO16 is HIGH when pressed.
        // Use input only, relying on the board's external resistor/transistor.
        config.pin_bit_mask = 1ULL << RotateKey;
        config.pull_up_en = GPIO_PULLUP_DISABLE;
        result = gpio_config(&config);
    }
    buttons_ready_ = result == ESP_OK;
    if (buttons_ready_) {
        ESP_LOGI("BlocksKeys", "Ready: BOOT(GPIO0)=LEFT, KEY3(GPIO18)=RIGHT, PWR(GPIO16 HIGH)=ROTATE");
        ESP_LOGI("BlocksKeys", "Idle levels: GPIO0=%d GPIO18=%d GPIO16=%d", gpio_get_level(LeftKey),
                 gpio_get_level(RightKey), gpio_get_level(RotateKey));
    } else ESP_LOGW("BlocksKeys", "GPIO setup failed (%s); touch controls available", esp_err_to_name(result));
    return true;
}

void BlocksApp::pollButtons(uint32_t now) {
    if (!buttons_ready_) return;
    const uint8_t pressed = (gpio_get_level(LeftKey) == 0 ? blocks::Buttons::Left : 0) |
                            (gpio_get_level(RightKey) == 0 ? blocks::Buttons::Right : 0) |
                            (gpio_get_level(RotateKey) != 0 ? blocks::Buttons::Rotate : 0);
    const uint8_t events = buttons_.poll(pressed, now, game_.active());
    if (events & blocks::Buttons::Left) input(0);
    if (events & blocks::Buttons::Right) input(1);
    if (events & blocks::Buttons::Rotate) input(2);
}

lv_obj_t *BlocksApp::button(lv_obj_t *parent, const char *text, int x, int y, int w, int h, int action) {
    auto *obj = lv_button_create(parent); lv_obj_set_pos(obj, x, y); lv_obj_set_size(obj, w, h);
    lv_obj_set_style_radius(obj, 12, 0); lv_obj_set_style_bg_color(obj, lv_color_hex(0x203d50), 0);
    lv_obj_set_style_shadow_width(obj, 0, 0); lv_obj_set_style_border_width(obj, 0, 0);
    auto *caption = label(obj, text, 0, 0); lv_obj_center(caption);
    bindings_[action] = {this, action};
    lv_obj_add_event_cb(obj, inputCallback, LV_EVENT_ALL, &bindings_[action]); return obj;
}
bool BlocksApp::run() {
    auto *screen = lv_screen_active(); lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x0b1822), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_set_style_text_font(screen, &lv_font_montserrat_16, 0);
    auto *title = label(screen, "BLOCKS", 24, 21, 0x71de9a);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    button(screen, LV_SYMBOL_HOME, 410, 10, 48, 38, 7);
    for (int y = 0; y < 20; ++y) for (int x = 0; x < 10; ++x)
        cells_[y][x] = tile(screen, 24 + x * 18, 64 + y * 18, 18);
    label(screen, "SCORE", 228, 66, 0x839baa); score_ = label(screen, "0", 228, 89);
    lv_obj_set_style_text_font(score_, &lv_font_montserrat_28, 0);
    stats_ = label(screen, "", 228, 123, 0x839baa);
    label(screen, "NEXT", 228, 159, 0x839baa);
    for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x)
        preview_[y][x] = tile(screen, 228 + x * 18, 185 + y * 18, 18);
    label(screen, "BOOT<  18>  PWR:ROT", 228, 265, 0x839baa);
    button(screen, LV_SYMBOL_LEFT, 224, 291, 110, 55, 0);
    button(screen, LV_SYMBOL_RIGHT, 346, 291, 110, 55, 1);
    button(screen, "ROTATE", 224, 357, 110, 55, 2);
    button(screen, "DROP", 346, 357, 110, 55, 3);
    auto *pause_button = button(screen, "PLAY", 224, 423, 110, 38, 4);
    pause_label_ = lv_obj_get_child(pause_button, 0);
    button(screen, "NEW", 346, 423, 110, 38, 5);
    overlay_ = label(screen, "TAP PLAY", 38, 225); lv_obj_set_width(overlay_, 150);
    lv_obj_set_style_text_align(overlay_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_bg_color(overlay_, lv_color_hex(0x0b1822), 0);
    lv_obj_set_style_bg_opa(overlay_, LV_OPA_90, 0); lv_obj_set_style_pad_ver(overlay_, 16, 0);
    started_ = false; restart();
    timer_ = lv_timer_create(timerCallback, 20, this);
    return timer_ != nullptr;
}
void BlocksApp::restart() {
    game_.reset(esp_random()); buttons_.reset(); accumulated_ = 0; last_tick_ = lv_tick_get(); started_ = false; render();
}
void BlocksApp::inputCallback(lv_event_t *event) {
    auto *binding = static_cast<Binding *>(lv_event_get_user_data(event));
    auto code = lv_event_get_code(event);
    const bool repeat = binding->action < 2;
    if ((repeat && (code == LV_EVENT_PRESSED || code == LV_EVENT_LONG_PRESSED_REPEAT)) ||
        (!repeat && code == LV_EVENT_CLICKED)) binding->app->input(binding->action);
}
void BlocksApp::input(int action) {
    switch (action) {
    case 0: game_.move(-1); break;
    case 1: game_.move(1); break;
    case 2: game_.rotate(); break;
    case 3: game_.drop(); accumulated_ = 0; break;
    case 4:
        if (game_.over()) restart();
        buttons_.reset();
        started_ = true; game_.setPaused(!game_.paused()); accumulated_ = 0; last_tick_ = lv_tick_get(); break;
    case 5: restart(); break;
    case 7: back(); return;
    default: break;
    }
    render();
}
void BlocksApp::timerCallback(lv_timer_t *timer) {
    auto *self = static_cast<BlocksApp *>(lv_timer_get_user_data(timer));
    uint32_t now = lv_tick_get(); uint32_t elapsed = now - self->last_tick_; self->last_tick_ = now;
    self->pollButtons(now);
    if (!self->game_.active()) return;
    self->accumulated_ += std::min(elapsed, uint32_t{200});
    if (self->accumulated_ >= static_cast<uint32_t>(self->game_.interval())) {
        self->accumulated_ = 0; self->game_.step(); self->render();
    }
}
void BlocksApp::render() {
    if (!score_) return;
    best_ = std::max(best_, game_.score());
    char text[96]; std::snprintf(text, sizeof(text), "%d", game_.score()); lv_label_set_text(score_, text);
    std::snprintf(text, sizeof(text), "LV %d  /  LINES %d\nBEST %d", game_.level(), game_.lines(), best_);
    lv_label_set_text(stats_, text);
    auto mask = blocks::Engine::shape(game_.type(), game_.rotation()); const int ghost = game_.ghostY();
    for (int y = 0; y < 20; ++y) for (int x = 0; x < 10; ++x) {
        int color = game_.board()[y][x]; bool ghost_cell = false;
        if (!game_.over()) {
            int cx = x - game_.x(), cy = y - ghost;
            ghost_cell = cx >= 0 && cx < 4 && cy >= 0 && cy < 4 && (mask & (1u << (cy * 4 + cx)));
            cy = y - game_.y();
            if (cx >= 0 && cx < 4 && cy >= 0 && cy < 4 && (mask & (1u << (cy * 4 + cx)))) color = game_.type() + 1;
        }
        auto *cell = cells_[y][x];
        lv_obj_set_style_bg_color(cell, lv_color_hex(Colors[color]), 0);
        lv_obj_set_style_border_width(cell, (!color && ghost_cell) ? 1 : 0, 0);
        lv_obj_set_style_border_color(cell, lv_color_hex(0x658493), 0);
    }
    auto next_mask = blocks::Engine::shape(game_.next(), 0);
    for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x)
        lv_obj_set_style_bg_color(preview_[y][x], lv_color_hex(Colors[(next_mask & (1u << (y * 4 + x))) ? game_.next() + 1 : 0]), 0);
    if (game_.over() || game_.paused()) {
        lv_obj_remove_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(overlay_, game_.over() ? "GAME OVER" : (started_ ? "PAUSED" : "TAP PLAY"));
    } else lv_obj_add_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(pause_label_, game_.over() ? "RETRY" : (game_.paused() ? "PLAY" : "PAUSE"));
}
bool BlocksApp::back() { return notifyCoreClosed(); }
bool BlocksApp::pause() {
    buttons_.reset();
    game_.setPaused(true);
    if (timer_) lv_timer_pause(timer_);
    render();
    return true;
}
bool BlocksApp::resume() {
    buttons_.reset();
    last_tick_ = lv_tick_get(); accumulated_ = 0;
    if (timer_) lv_timer_resume(timer_);
    render();
    return true;
}
bool BlocksApp::close() {
    buttons_.reset();
    // Brookesia owns and destroys the recorded screen/timer after this hook.
    if (timer_) lv_timer_pause(timer_);
    timer_ = nullptr; score_ = stats_ = overlay_ = pause_label_ = nullptr; return true;
}
ESP_UTILS_REGISTER_PLUGIN_WITH_CONSTRUCTOR(systems::base::App, BlocksApp, "Blocks", []() {
    return std::shared_ptr<BlocksApp>(BlocksApp::requestInstance(), [](BlocksApp *) {});
})
}
