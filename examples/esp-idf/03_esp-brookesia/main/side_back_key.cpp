#include "side_back_key.hpp"
#include "study_panel.hpp"
#include "driver/gpio.h"
#include "esp_brookesia.hpp"
#include "esp_log.h"

// Called while holding the GUI lock, after the desktop and app registry exist.
void start_side_back_key(esp_brookesia::systems::phone::Phone *phone) {
    gpio_config_t config{};
    config.pin_bit_mask = 1ULL << GPIO_NUM_18;
    config.mode = GPIO_MODE_INPUT;
    config.pull_up_en = GPIO_PULLUP_ENABLE;
    config.pull_down_en = GPIO_PULLDOWN_DISABLE;
    config.intr_type = GPIO_INTR_DISABLE;
    if (gpio_config(&config) != ESP_OK) {
        ESP_LOGE("SideBack", "KEY3 input initialization failed");
        return;
    }
    config.pin_bit_mask = 1ULL << GPIO_NUM_0;
    gpio_config(&config);
    config.pin_bit_mask = 1ULL << GPIO_NUM_16;
    config.pull_up_en = GPIO_PULLUP_DISABLE;
    gpio_config(&config);
    lv_timer_create(
        [](lv_timer_t *timer) {
            static navigation::SideBackKey key;
            auto *phone = static_cast<esp_brookesia::systems::phone::Phone *>(lv_timer_get_user_data(timer));
            auto *app = phone->getManager().getActiveApp();
            auto *recents = phone->getDisplay().getRecentsScreen();
            const bool in_recents = recents && recents->checkVisible();
            const void *context = in_recents ? static_cast<void *>(recents) : static_cast<void *>(app);
            static blocks::Buttons buttons;
            auto &panel = study::chemPanel;
            auto &timerPanel = study::physicsPanel;
            bool quiz = !in_recents && app && !strcmp(app->getName(), "Chemistry") && panel.mode == 4 &&
                        panel.root && !lv_obj_has_flag(panel.root, LV_OBJ_FLAG_HIDDEN) &&
                        panel.index < int(panel.queue.size());
            bool timing = !in_recents && app && !strcmp(app->getName(), "Physics") && timerPanel.mode == 3;
            auto pressed = (gpio_get_level(GPIO_NUM_0) == 0 ? 1 : 0) |
                           (gpio_get_level(GPIO_NUM_18) == 0 ? 2 : 0) | (gpio_get_level(GPIO_NUM_16) ? 4 : 0);
            auto k = buttons.poll(pressed, lv_tick_get(), quiz || timing);
            if (k)
                (quiz ? panel : timerPanel).keys(k);
            static uint32_t last = 0;
            if (lv_tick_get() - last >= 250) {
                last = lv_tick_get();
                auto &c = study::clock;
                bool was = c.running;
                c.tick(last);
                if (timing)
                    timerPanel.update();
                if (was && c.alarm) {
                    if (timerPanel.mode == 3)
                        timerPanel.timer();
                    auto alert = lv_button_create(lv_layer_top());
                    lv_obj_set_size(alert, 400, 86);
                    lv_obj_align(alert, LV_ALIGN_TOP_MID, 0, 28);
                    auto l = lv_label_create(alert);
                    static lv_font_t alertFont = font_cn_28;
                    alertFont.fallback = &font_science_extra_28;
                    lv_obj_set_style_text_font(l, &alertFont, 0);
                    lv_label_set_text(l, "时间到，点击关闭");
                    lv_obj_center(l);
                    lv_obj_add_event_cb(
                        alert,
                        [](lv_event_t *e) { lv_obj_delete(static_cast<lv_obj_t *>(lv_event_get_target(e))); },
                        LV_EVENT_CLICKED, nullptr);
                }
            }
            const bool enabled = !quiz && (in_recents || (app && !navigation::ownsSideKey(app->getName())));
            if (key.poll(gpio_get_level(GPIO_NUM_18) == 0, lv_tick_get(), context, enabled)) {
                phone->sendNavigateEvent(esp_brookesia::systems::base::Manager::NavigateType::BACK);
            }
        },
        20, phone);
    ESP_LOGI("SideBack", "KEY3 back enabled; Words and Blocks retain ownership");
}
