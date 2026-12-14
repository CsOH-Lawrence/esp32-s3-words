#define MUSIC_DESKTOP_PREVIEW
#include "../examples/esp-idf/03_esp-brookesia/components/brookesia_app_words/music_app.cpp"
#include <cassert>
#include <array>
#include <cstring>
#ifdef _MSC_VER
#include <crtdbg.h>
#endif
namespace vocab {
Speaker &Speaker::get() {
    static Speaker s;
    return s;
}
} // namespace vocab
static std::array<uint8_t, 480 * 480 * 3> pixels;
static bool find(lv_obj_t *o, const char *s, bool press = false) {
    if (lv_obj_check_type(o, &lv_label_class) &&
        (!press || lv_obj_check_type(lv_obj_get_parent(o), &lv_button_class)) &&
        !strcmp(lv_label_get_text(o), s)) {
        if (press)
            lv_obj_send_event(lv_obj_get_parent(o), LV_EVENT_CLICKED, nullptr);
        return true;
    }
    for (unsigned i = 0; i < lv_obj_get_child_count(o); i++)
        if (find(lv_obj_get_child(o, i), s, press))
            return true;
    return false;
}
int main() {
#ifdef _MSC_VER
    _set_error_mode(_OUT_TO_STDERR);
#endif
    lv_init();
    auto d = lv_display_create(480, 480);
    lv_display_set_color_format(d, LV_COLOR_FORMAT_RGB888);
    lv_display_set_buffers(d, pixels.data(), nullptr, pixels.size(), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(d,
                            [](lv_display_t *d, const lv_area_t *, uint8_t *) { lv_display_flush_ready(d); });
    auto s = lv_screen_active();
    esp_brookesia::apps::MusicApp app;
    assert(app.run());
    assert(find(s, "SD 卡中没有 MP3"));
    app.previewFiles = {"/MUSIC/01 晴天.mp3", "/MUSIC/02 Piano.mp3", "/MUSIC/03 Night.mp3",
                        "/MUSIC/04 Morning.mp3"};
    assert(find(s, "刷新", true));
    assert(find(s, "01 晴天.mp3", true));
    assert(find(s, "暂停", true));
    assert(vocab::Speaker::get().paused);
    assert(find(s, "播放", true));
    app.finishTrack();
    assert(find(s, "2 / 4     00:00"));
    assert(find(s, "上一首", true));
    assert(find(s, "上一首", true));
    assert(find(s, "4 / 4     00:00"));
    assert(find(s, "下一首", true));
    assert(find(s, "1 / 4     00:00"));
    lv_obj_update_layout(s);
    lv_refr_now(d);
    auto f = fopen("music-preview.ppm", "wb");
    assert(f);
    fprintf(f, "P6\n480 480\n255\n");
    for (size_t i = 0; i < pixels.size(); i += 3) {
        fputc(pixels[i + 2], f);
        fputc(pixels[i + 1], f);
        fputc(pixels[i], f);
    }
    fclose(f);
    assert(app.pause());
    assert(app.resume());
    assert(find(s, "播放"));
    assert(app.close());
    assert(!lv_obj_get_child_count(s));
    puts("PASS: empty card, refresh, selection, pause, resume, automatic advance, wrap and exit");
}
