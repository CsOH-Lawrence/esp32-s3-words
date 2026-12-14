#ifdef MUSIC_DESKTOP_PREVIEW
#include "math_app.hpp"
#include <cstdlib>
#else
#include "esp_brookesia.hpp"
#include "systems/phone/esp_brookesia_phone_app.hpp"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <dirent.h>
#include <sys/stat.h>
#include <strings.h>
#endif
#include "vocab_audio.hpp"
#include <algorithm>
#include <vector>
#include <memory>
#include <cstdio>
#include <new>
extern "C" {
LV_FONT_DECLARE(font_cn_28);
LV_FONT_DECLARE(font_science_extra_28);
}
namespace esp_brookesia::apps {
namespace {
const lv_image_dsc_t *musicIcon() {
    static lv_image_dsc_t image{};
    if (image.data)
        return &image;
#ifdef MUSIC_DESKTOP_PREVIEW
    static uint16_t pixels[112 * 112];
#else
    auto pixels =
        static_cast<uint16_t *>(heap_caps_malloc(112 * 112 * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!pixels)
        return nullptr;
#endif
    for (int y = 0; y < 112; y++)
        for (int x = 0; x < 112; x++) {
            bool note = (x >= 36 && x <= 44 && y >= 31 && y <= 77) ||
                        (x >= 74 && x <= 82 && y >= 23 && y <= 68) ||
                        (x >= 36 && x <= 82 && y + x / 5 >= 37 && y + x / 5 <= 49) ||
                        (x - 31) * (x - 31) + (y - 77) * (y - 77) < 155 ||
                        (x - 69) * (x - 69) + (y - 69) * (y - 69) < 155;
            pixels[y * 112 + x] = note ? 0xffff : uint16_t(((23 + y / 16) << 11) | ((10 + y / 6) << 5) | 21);
        }
    image.header.magic = LV_IMAGE_HEADER_MAGIC;
    image.header.cf = LV_COLOR_FORMAT_RGB565;
    image.header.w = 112;
    image.header.h = 112;
    image.header.stride = 224;
    image.data_size = 112 * 112 * 2;
    image.data = reinterpret_cast<uint8_t *>(pixels);
    return &image;
}
} // namespace
class MusicApp final : public systems::phone::App {
    using Speaker = vocab::Speaker;
    struct Job {
        MusicApp *app;
        std::string file;
        unsigned ticket;
    };
    lv_obj_t *root = nullptr, *list = nullptr, *status = nullptr, *title = nullptr, *toggle = nullptr;
    lv_timer_t *timer = nullptr;
    lv_font_t font{};
    std::vector<std::string> files;
    int current = 0;
    bool playing = false, failed = false;
    std::atomic<unsigned> done{0}, error{0};
    std::atomic<bool> busy{false};
    bool pending = false;
    unsigned ticket = 0;
#ifndef MUSIC_DESKTOP_PREVIEW
    static void worker(void *arg) {
        auto job = static_cast<Job *>(arg);
        bool ok = Speaker::get().playFile(job->file, job->ticket);
        if (ok)
            job->app->done = job->ticket;
        else
            job->app->error = job->ticket;
        job->app->busy = false;
        delete job;
        vTaskDelete(nullptr);
    }
#endif
    void stop() {
        ++Speaker::get().generation;
        Speaker::get().paused = false;
        playing = false;
        pending = false;
    }
    void play(int i) {
        if (files.empty())
            return;
        stop();
        auto &s = Speaker::get();
        current = (i + int(files.size())) % int(files.size());
        s.seconds = 0;
        ticket = s.generation.load();
        if (busy) {
            pending = true;
            return;
        }
#ifdef MUSIC_DESKTOP_PREVIEW
        playing = true;
#else
        busy = true;
        auto job = new (std::nothrow) Job{this, files[current], ticket};
        playing = job && xTaskCreatePinnedToCore(worker, "music", 8192, job, 4, nullptr, 0) == pdPASS;
        if (!playing) {
            delete job;
            busy = false;
        }
#endif
        failed = !playing;
        refresh();
    }
    void refresh() {
        if (!root)
            return;
        if (pending && !busy) {
            play(current);
            return;
        }
        auto &s = Speaker::get();
        if (playing && error == ticket) {
            playing = false;
            failed = true;
        }
        if (playing && done == ticket) {
            playing = false;
            if (current + 1 < int(files.size())) {
                play(current + 1);
                return;
            }
        }
        unsigned seconds = s.seconds;
        char buf[96];
        snprintf(buf, sizeof buf, "%d / %d     %02u:%02u", files.empty() ? 0 : current + 1, int(files.size()),
                 seconds / 60, seconds % 60);
        lv_label_set_text(status, failed ? "MP3 读取失败" : buf);
        lv_label_set_text(toggle, playing && !s.paused ? "暂停" : "播放");
        if (!files.empty()) {
            auto name = files[current].substr(files[current].find_last_of('/') + 1);
            if (name != lv_label_get_text(title))
                lv_label_set_text(title, name.c_str());
        } else
            lv_label_set_text(title, "SD  /MUSIC/*.mp3");
    }
    lv_obj_t *label(lv_obj_t *p, const char *s, int x, int y, int w) {
        auto l = lv_label_create(p);
        lv_obj_set_pos(l, x, y);
        lv_obj_set_width(l, w);
        lv_obj_set_style_text_font(l, &font, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(0x192b45), 0);
        lv_label_set_long_mode(l, LV_LABEL_LONG_CLIP);
        lv_obj_set_height(l, 42);
        lv_label_set_text(l, s);
        return l;
    }
    lv_obj_t *button(lv_obj_t *p, const char *s, int x, int y, int w, int action) {
        auto b = lv_button_create(p);
        lv_obj_remove_style_all(b);
        lv_obj_set_pos(b, x, y);
        lv_obj_set_size(b, w, 54);
        lv_obj_set_style_bg_opa(b, 255, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(action == -2 ? 0xffbfd0 : 0xffffff), 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(0xe0e8fa), LV_STATE_PRESSED);
        lv_obj_set_style_radius(b, 15, 0);
        auto l = label(b, s, 0, 0, w - 16);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(l);
        lv_obj_set_user_data(b, reinterpret_cast<void *>(intptr_t(action)));
        lv_obj_add_event_cb(
            b,
            [](lv_event_t *e) {
                auto app = static_cast<MusicApp *>(lv_event_get_user_data(e));
                auto obj = static_cast<lv_obj_t *>(lv_event_get_current_target(e));
                app->act(int(intptr_t(lv_obj_get_user_data(obj))));
            },
            LV_EVENT_CLICKED, this);
        return l;
    }
    void act(int id) {
        if (id == -5) {
            back();
            return;
        }
        if (id == -4) {
            scan();
            return;
        }
        if (id == -2 && playing) {
            auto &s = Speaker::get();
            s.paused = !s.paused;
            refresh();
            return;
        }
        play(id >= 0 ? id : current + (id == -1 ? -1 : id == -3 ? 1 : 0));
    }
    void scan() {
        stop();
        failed = false;
        current = 0;
        files.clear();
        lv_obj_clean(list);
        Speaker::get().seconds = 0;
#ifdef MUSIC_DESKTOP_PREVIEW
        files = previewFiles;
#else
        mkdir("/sdcard/MUSIC", 0775);
        for (auto path : {"/sdcard/MUSIC", "/sdcard"}) {
            auto d = opendir(path);
            if (!d)
                continue;
            while (files.size() < 128) {
                auto e = readdir(d);
                if (!e)
                    break;
                std::string name = e->d_name;
                if (e->d_type != DT_DIR && name.size() > 4 && name[0] != '.' &&
                    !strcasecmp(name.c_str() + name.size() - 4, ".mp3"))
                    files.emplace_back(std::string(path) + "/" + name);
            }
            closedir(d);
        }
#endif
        std::sort(files.begin(), files.end());
        for (int i = 0; i < int(files.size()); i++) {
            auto name = files[i].substr(files[i].find_last_of('/') + 1);
            button(list, name.c_str(), 0, 60 * i, 432, i);
        }
        if (files.empty()) {
            label(list, "SD 卡中没有 MP3", 12, 18, 410);
            label(list, "请放入 MUSIC 文件夹", 12, 70, 410);
        }
        lv_obj_scroll_to_y(list, 0, LV_ANIM_OFF);
        refresh();
    }

  public:
#ifdef MUSIC_DESKTOP_PREVIEW
    std::vector<std::string> previewFiles;
    void finishTrack() {
        done = ticket;
        refresh();
    }
#endif
    MusicApp() : App("Music", musicIcon(), true, false, false) {}
    bool init() override { return true; }
    bool run() override {
        if (root)
            return true;
        font = font_cn_28;
        font.fallback = &font_science_extra_28;
        root = lv_obj_create(lv_screen_active());
        lv_obj_remove_style_all(root);
        lv_obj_set_size(root, 480, 480);
        lv_obj_set_style_bg_opa(root, 255, 0);
        lv_obj_set_style_bg_color(root, lv_color_hex(0xf4f5fa), 0);
        lv_obj_remove_flag(root, LV_OBJ_FLAG_SCROLLABLE);
        label(root, "Music", 20, 18, 150);
        button(root, "刷新", 230, 10, 104, -4);
        button(root, "返回", 348, 10, 110, -5);
        title = label(root, "", 20, 77, 438);
        lv_label_set_long_mode(title, LV_LABEL_LONG_SCROLL_CIRCULAR);
        status = label(root, "", 20, 121, 440);
        button(root, "上一首", 18, 166, 136, -1);
        toggle = button(root, "播放", 165, 166, 150, -2);
        button(root, "下一首", 326, 166, 136, -3);
        list = lv_obj_create(root);
        lv_obj_remove_style_all(list);
        lv_obj_set_pos(list, 18, 236);
        lv_obj_set_size(list, 446, 224);
        lv_obj_set_scroll_dir(list, LV_DIR_VER);
        scan();
        timer = lv_timer_create(
            [](lv_timer_t *t) { static_cast<MusicApp *>(lv_timer_get_user_data(t))->refresh(); }, 400, this);
        return true;
    }
    bool pause() override {
        stop();
        if (timer)
            lv_timer_pause(timer);
        return true;
    }
    bool resume() override {
        if (timer)
            lv_timer_resume(timer);
        refresh();
        return true;
    }
    bool back() override {
        stop();
        return notifyCoreClosed();
    }
    bool close() override {
        pause();
        timer = nullptr;
        if (root)
            lv_obj_delete(root);
        root = nullptr;
        files.clear();
        return true;
    }
};
#ifndef MUSIC_DESKTOP_PREVIEW
ESP_UTILS_REGISTER_PLUGIN_WITH_CONSTRUCTOR(systems::base::App, MusicApp, "Music", []() {
    static MusicApp app;
    return std::shared_ptr<MusicApp>(&app, [](MusicApp *) {});
})
#endif
} // namespace esp_brookesia::apps
