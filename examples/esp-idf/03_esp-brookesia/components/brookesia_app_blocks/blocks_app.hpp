// SPDX-License-Identifier: MIT
#pragma once
#include "systems/phone/esp_brookesia_phone_app.hpp"
#include "blocks_engine.hpp"
#include "blocks_buttons.hpp"

namespace esp_brookesia::apps {
class BlocksApp : public systems::phone::App {
public:
    static BlocksApp *requestInstance();
protected:
    BlocksApp();
    bool init() override;
    bool run() override;
    bool back() override;
    bool pause() override;
    bool resume() override;
    bool close() override;
private:
    static void timerCallback(lv_timer_t *timer);
    static void inputCallback(lv_event_t *event);
    void input(int action);
    void render();
    void restart();
    void pollButtons(uint32_t now);
    lv_obj_t *button(lv_obj_t *parent, const char *text, int x, int y, int w, int h, int action);
    blocks::Engine game_;
    blocks::Buttons buttons_;
    bool buttons_ready_ = false;
    lv_obj_t *cells_[20][10]{};
    lv_obj_t *preview_[4][4]{};
    lv_obj_t *score_ = nullptr, *stats_ = nullptr, *overlay_ = nullptr, *pause_label_ = nullptr;
    lv_timer_t *timer_ = nullptr;
    uint32_t last_tick_ = 0, accumulated_ = 0;
    int best_ = 0;
    bool started_ = false;
    struct Binding { BlocksApp *app; int action; } bindings_[8]{};
};
}
