/*
 * SPDX-FileCopyrightText: 2023-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include "bsp/esp-bsp.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// Debug helper: open the Words app automatically so its UI path can be checked
// from the serial log without touching the screen. Keep 0 for releases.
#ifndef VOCAB_DEBUG_AUTOSTART
#define VOCAB_DEBUG_AUTOSTART 0
#endif
#ifndef VOCAB_AUTOSTART_APP_ID
#define VOCAB_AUTOSTART_APP_ID 3
#endif
#include "esp_brookesia.hpp"
#include "device_resources.hpp"
#include "systems/phone/stylesheets/esp_brookesia_phone_stylesheets.hpp"
#include "boost/thread.hpp"
#ifdef ESP_UTILS_LOG_TAG
#   undef ESP_UTILS_LOG_TAG
#endif
#define ESP_UTILS_LOG_TAG "Main"
#include "esp_lib_utils.h"

using namespace esp_brookesia;
using namespace esp_brookesia::gui;
using namespace esp_brookesia::systems::phone;

constexpr bool EXAMPLE_SHOW_MEM_INFO = false;
void start_side_back_key(Phone *phone);

extern "C" void app_main(void)
{
    ESP_UTILS_LOGI("Display ESP-Brookesia phone demo");
    ESP_UTILS_CHECK_NULL_EXIT(bsp_display_start(), "Start display failed");
    // This BSP sets brightness to 100% before starting its LVGL task. Sending
    // the same SPI command again here races the first asynchronous frame.
    // Later brightness changes run under the GUI lock in Settings.
    ESP_UTILS_LOGI("Display started; preparing SD resources");

    /* Configure GUI lock */
    LvLock::registerCallbacks([](int timeout_ms) {
        esp_err_t ret = bsp_display_lock(timeout_ms);
        ESP_UTILS_CHECK_FALSE_RETURN(ret == ESP_OK, false, "Lock failed (timeout_ms: %d)", timeout_ms);

        return true;
    }, []() {
        bsp_display_unlock();
        return true;
    });

    lv_obj_t *startup = nullptr;
    {
        LvLockGuard gui_guard;
        startup = lv_label_create(lv_screen_active());
        lv_label_set_text(startup, "Preparing SD card...");
        lv_obj_set_style_text_font(startup, &lv_font_montserrat_24, 0);
        lv_obj_center(startup);
    }
    ESP_UTILS_LOGI("Startup label ready; checking SD resources");
    const bool resources_ready = device_resources::init();
#ifdef DEVICE_PROVISIONING
    {
        LvLockGuard gui_guard;
        lv_label_set_text(startup, resources_ready ? "SD files verified\nInstalling desktop next..." : "SD card unavailable\nYour files were not erased");
        lv_obj_center(startup);
    }
    ESP_UTILS_LOGI("SD_PROVISION_DONE ready=%d", resources_ready);
    while (true) vTaskDelay(pdMS_TO_TICKS(1000));
#else
    const bool fonts_ready = device_resources::loadFonts();
    {
        LvLockGuard gui_guard;
        lv_obj_delete(startup);
    }
    if (!resources_ready || !fonts_ready) ESP_UTILS_LOGW("SD assets incomplete; using reduced built-in fallback");
#endif

    /* Create a phone object */
    Phone *phone = new (std::nothrow) Phone();
    ESP_UTILS_CHECK_NULL_EXIT(phone, "Create phone failed");
    ESP_UTILS_CHECK_FALSE_EXIT(phone->addStylesheet(ESP_BROOKESIA_PHONE_480_480_DARK_STYLESHEET()), "Register desktop layout failed");

    {
        // When operating on non-GUI tasks, should acquire a lock before operating on LVGL
        LvLockGuard gui_guard;

        /* Begin the phone */
        ESP_UTILS_CHECK_FALSE_EXIT(phone->begin(), "Begin failed");
        // assert(phone->getDisplay().showContainerBorder() && "Show container border failed");

        /* Init and install apps from registry */
        std::vector<systems::base::Manager::RegistryAppInfo> inited_apps;
        ESP_UTILS_CHECK_FALSE_EXIT(phone->initAppFromRegistry(inited_apps), "Init app registry failed");
        ESP_UTILS_CHECK_FALSE_EXIT(phone->installAppFromRegistry(inited_apps), "Install app registry failed");
        start_side_back_key(phone);

        /* Create a timer to update the clock */
        lv_timer_create([](lv_timer_t *t) {
            time_t now;
            struct tm timeinfo;
            Phone *phone = (Phone *)t->user_data;

            ESP_UTILS_CHECK_NULL_EXIT(phone, "Invalid phone");

            time(&now);
            localtime_r(&now, &timeinfo);

            ESP_UTILS_CHECK_FALSE_EXIT(
                phone->getDisplay().getStatusBar()->setClock(timeinfo.tm_hour, timeinfo.tm_min),
                "Refresh status bar failed"
            );
        }, 1000, phone);
    }

#if VOCAB_DEBUG_AUTOSTART
    vTaskDelay(pdMS_TO_TICKS(4000));
    {
        LvLockGuard gui_guard;
        ESP_UTILS_LOGI("Autostart app id %d (debug build)", VOCAB_AUTOSTART_APP_ID);
        ESP_UTILS_CHECK_FALSE_EXIT(phone->getManager().launchApp(VOCAB_AUTOSTART_APP_ID), "Start app failed");
    }
#endif

    if constexpr (EXAMPLE_SHOW_MEM_INFO) {
        esp_utils::thread_config_guard thread_config({
            .name = "mem_info",
            .stack_size = 4096,
        });
        boost::thread([ = ]() {
            char buffer[128];    /* Make sure buffer is enough for `sprintf` */
            size_t internal_free = 0;
            size_t internal_total = 0;
            size_t external_free = 0;
            size_t external_total = 0;

            while (1) {
                internal_free = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
                internal_total = heap_caps_get_total_size(MALLOC_CAP_INTERNAL);
                external_free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
                external_total = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
                sprintf(buffer,
                        "\t           Biggest /     Free /    Total\n"
                        "\t  SRAM : [%8d / %8d / %8d]\n"
                        "\t PSRAM : [%8d / %8d / %8d]",
                        heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL), internal_free, internal_total,
                        heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM), external_free, external_total);
                ESP_UTILS_LOGI("\n%s", buffer);

                {
                    LvLockGuard gui_guard;
                    ESP_UTILS_CHECK_FALSE_EXIT(
                        phone->getDisplay().getRecentsScreen()->setMemoryLabel(
                            internal_free / 1024, internal_total / 1024, external_free / 1024, external_total / 1024
                        ), "Set memory label failed"
                    );
                }

                boost::this_thread::sleep_for(boost::chrono::seconds(5));
            }
        }).detach();
    }
}
