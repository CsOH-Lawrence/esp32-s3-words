"""Prepare a native LVGL preview from the actual Words UI builders.

No device configuration, network implementation, or credentials are included.
Build desktop/build/words-ui with CMake, then run words_ui_preview there.
"""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
COMP = ROOT / 'examples/esp-idf/03_esp-brookesia/components/brookesia_app_words'
LVGL = ROOT / 'examples/esp-idf/03_esp-brookesia/managed_components/lvgl__lvgl'
OUT = ROOT / 'desktop/build/words-ui'
OUT.mkdir(parents=True, exist_ok=True)
source = (COMP / 'words_app.cpp').read_text('utf-8')
header = (COMP / 'words_app.hpp').read_text('utf-8')

names = ['card', 'label', 'wrapLabel', 'button', 'iconButton', 'modeName',
         'buildHomePage', 'buildStudyPage', 'buildBookPage', 'buildSettingsPage',
         'renderQuestion', 'renderAnswer', 'refreshBook', 'markSelection', 'handleKeys']
functions = []
prototypes = []
for name in names:
    # Match complete top-level methods, not arbitrary includes or settings.
    match = re.search(r'^([^\n]+WordsApp::' + name + r'\([^\n]*(?:\n[^\n]*)*?\n\})', source, re.M)
    if not match:
        raise RuntimeError('UI method missing: ' + name)
    text = match.group(1)
    functions.append(text)
    signature = text[:text.index('{')].strip().replace('WordsApp::', '')
    if name == 'button':
        signature = signature.replace('const lv_font_t *font)', 'const lv_font_t *font = nullptr)')
    prototypes.append(signature + ';')

enums = header[header.index('    enum Page'):header.index('    struct Binding')]
widgets = header[header.index('    // home widgets'):header.index('    Page page_')]
colors = source[source.index('constexpr uint32_t CBg'):source.index('constexpr const char *TtsUrl')]
prelude = r'''
#include "lvgl.h"
#include "vocab_engine.hpp"
#include "../brookesia_app_blocks/blocks_buttons.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
extern "C" {
LV_FONT_DECLARE(font_cn_24);
LV_FONT_DECLARE(font_cn_28);
LV_FONT_DECLARE(font_cn_32);
}
namespace vocab {
struct Store { static Store &get() { static Store x; return x; } uint16_t today() const { return 1; } };
}
'''
cls = '\nclass WordsApp { public:\n' + enums + '\n' + '\n'.join(prototypes) + r'''
    int lastAction = -1;
    Page page_ = PageHome;
    void handleAction(int action) { lastAction = action; }
    void bind(lv_obj_t *, int) {}
    void speakCurrent() {} // Preview never accesses the network or speaker.
    vocab::Engine engine_;
    vocab::Card card_{};
    lv_obj_t *pages_[PageCount]{};
    Phase phase_ = PhaseIdle;
''' + widgets + '\n};\n'
main = r'''
static std::array<uint8_t, 480 * 480 * 3> frame;
static std::array<uint8_t, 480 * 480 * 3> draw;
static uint32_t ticks = 0;
static uint32_t tick() { return ticks; }
static void checkGlyphs(lv_obj_t *obj) {
    if (lv_obj_check_type(obj, &lv_label_class)) {
        const unsigned char *p = reinterpret_cast<const unsigned char *>(lv_label_get_text(obj));
        const lv_font_t *font = lv_obj_get_style_text_font(obj, LV_PART_MAIN);
        while (*p) {
            uint32_t cp = *p++;
            int extra = 0;
            if ((cp & 0xe0) == 0xc0) { cp &= 0x1f; extra = 1; }
            else if ((cp & 0xf0) == 0xe0) { cp &= 0x0f; extra = 2; }
            else if ((cp & 0xf8) == 0xf0) { cp &= 7; extra = 3; }
            for (int i = 0; i < extra && *p; ++i) cp = (cp << 6) | (*p++ & 0x3f);
            lv_font_glyph_dsc_t gd{};
            if (cp > 31 && !lv_font_get_glyph_dsc(font, &gd, cp, 0)) {
                std::fprintf(stderr, "FAILED: missing glyph U+%04X at font height %u\n", cp, font->line_height);
                std::exit(1);
            }
        }
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i) checkGlyphs(lv_obj_get_child(obj, i));
}
static void flush(lv_display_t *display, const lv_area_t *a, uint8_t *data) {
    const int width = a->x2 - a->x1 + 1;
    for (int y = a->y1; y <= a->y2; ++y) {
        std::memcpy(frame.data() + (y * 480 + a->x1) * 3,
                    data + (y - a->y1) * width * 3, width * 3);
    }
    lv_display_flush_ready(display);
}
static void capture(const char *name) {
    ticks += 1000;
    lv_obj_update_layout(lv_screen_active());
    checkGlyphs(lv_screen_active());
    lv_refr_now(nullptr);
    const std::string file = std::string(name) + ".ppm";
    FILE *f = std::fopen(file.c_str(), "wb");
    assert(f);
    std::fprintf(f, "P6\n480 480\n255\n");
    for (size_t i = 0; i < frame.size(); i += 3) {
        const uint8_t rgb[] = {frame[i+2], frame[i+1], frame[i]};
        std::fwrite(rgb, 1, 3, f);
    }
    std::fclose(f);
    std::printf("Rendered %s\n", name);
}
static void visible(WordsApp &app, int page) {
    for (int i = 0; i < WordsApp::PageCount; ++i) {
        if (i == page) lv_obj_remove_flag(app.pages_[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(app.pages_[i], LV_OBJ_FLAG_HIDDEN);
    }
}
static void require(bool ok, const char *message) {
    if (!ok) { std::fprintf(stderr, "FAILED: %s\n", message); std::exit(1); }
}
int main() {
    lv_init();
    lv_tick_set_cb(tick);
    lv_display_t *display = lv_display_create(480, 480);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB888);
    lv_display_set_buffers(display, draw.data(), nullptr, draw.size(), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, flush);
    lv_obj_remove_flag(lv_screen_active(), LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(lv_screen_active(), 0, 0);
    static WordsApp app;
    for (int i = 0; i < WordsApp::PageCount; ++i)
        app.pages_[i] = app.card(lv_screen_active(), 0, 0, 480, 480, CBg, 0);
    app.buildHomePage(); app.buildStudyPage(); app.buildBookPage(); app.buildSettingsPage();
    lv_label_set_text(app.homeNew_, "20"); lv_label_set_text(app.homeDue_, "35");
    lv_label_set_text(app.homeProgress_, "12 / 55");
    lv_label_set_text(app.homeMastered_, "128"); lv_label_set_text(app.homeLearning_, "46");
    lv_label_set_text(app.homeStreak_, "7");
    visible(app, WordsApp::PageHome); capture("words-large-home");

    vocab::Word words[] = {
        {"abandon", "əˈbændən", "v. 放弃；抛弃", "They had to abandon the plan.", "他们不得不放弃这个计划。"},
        {"accept", "əkˈsept", "v. 接受；同意", "", ""},
        {"ability", "əˈbɪləti", "n. 能力；才能", "", ""},
        {"active", "ˈæktɪv", "adj. 积极的；活跃的", "", ""},
        {"environmentally", "ɪnˌvaɪrənˈmentəli", "adv. 从环境保护角度；以有利于环境的方式", "", ""},
    };
    app.engine_.bind(words, 5); app.engine_.beginSession(1, 5, 5);
    for (int i = 0; i < 4; ++i) app.card_.options[i] = i;
    visible(app, WordsApp::PageStudy);
    app.renderQuestion(); capture("words-large-question");
    app.page_ = WordsApp::PageStudy; app.phase_ = WordsApp::PhaseQuestion;
    app.handleKeys(blocks::Buttons::Left);
    require(app.selectedOption_ == 3, "Left does not wrap to last option");
    app.handleKeys(blocks::Buttons::Right);
    require(app.selectedOption_ == 0, "Right does not wrap to first option");
    app.handleKeys(blocks::Buttons::Right); app.handleKeys(blocks::Buttons::Right);
    app.handleKeys(blocks::Buttons::Rotate);
    require(app.lastAction == WordsApp::ActAnswer2, "Confirm submits wrong option");
    capture("words-buttons-selection");
    app.selectedOption_ = 0; app.markSelection();
    require(lv_obj_get_height(app.optionLabel_[3]) + 20 <= lv_obj_get_height(app.optionBtn_[3]), "Choice clipped");
    app.renderAnswer(true); capture("words-large-answer");
    app.handleKeys(blocks::Buttons::Rotate);
    require(app.lastAction == WordsApp::ActContinue, "Answer confirmation does not continue");
    require(std::string(lv_label_get_text(app.answerExample_)) ==
            std::string(words[0].example) + "\n\n" + words[0].exampleCn, "Example truncated");
    lv_obj_scroll_to_y(app.answerPanel_, 10000, LV_ANIM_OFF);
    capture("words-large-answer-scrolled");
    app.card_.mode = vocab::ModeCnEn; app.renderQuestion(); capture("words-large-cn-en");
    app.card_.mode = vocab::ModeSpell; app.card_.choice = false;
    app.renderQuestion(); capture("words-large-spell");
    app.phase_ = WordsApp::PhaseQuestion;
    app.handleKeys(blocks::Buttons::Rotate);
    require(app.lastAction == WordsApp::ActSpellSubmit, "Spelling confirmation does not submit");
    app.card_.mode = vocab::ModeListen; app.card_.choice = true;
    app.renderQuestion(); capture("words-large-listen");

    words[0].word = "internationalization";
    words[0].cn = "n. 国际化；使产品和服务适用于不同语言及文化的过程";
    words[0].example = "Internationalization helps people from different countries understand and use the same product.";
    words[0].exampleCn = "国际化帮助来自不同国家的人们理解并使用同一个产品，也让不同语言的使用者更容易进行交流。";
    app.card_.mode = vocab::ModeEnCn;
    app.renderQuestion(); capture("words-large-long-choice");
    lv_obj_scroll_to_y(app.optionList_, 10000, LV_ANIM_OFF); capture("words-large-choices-scrolled");
    app.renderAnswer(false); capture("words-large-long-answer");
    require(std::strlen(lv_label_get_text(app.answerExample_)) > 96, "Long example lost");
    require(lv_obj_get_y(app.answerIpa_) >= lv_obj_get_y(app.answerWord_) + lv_obj_get_height(app.answerWord_), "Long word overlaps IPA");
    require(lv_obj_get_scroll_bottom(app.answerPanel_) > 0, "Long answer not scrollable");
    lv_obj_scroll_to_y(app.answerPanel_, 10000, LV_ANIM_OFF); capture("words-large-long-answer-scrolled");
    const std::string longMeaning = std::string(words[0].cn) + "；" + words[0].cn + "；" + words[0].cn;
    words[0].cn = longMeaning.c_str();
    app.card_.mode = vocab::ModeCnEn; app.renderQuestion();
    capture("words-large-long-prompt");
    require(lv_obj_get_scroll_bottom(app.studyCard_) > 0, "Long prompt not scrollable");
    visible(app, WordsApp::PageBook); app.refreshBook(0); capture("words-large-long-book");
    words[0].cn = "n. 国际化；适应不同语言和文化";
    app.refreshBook(0); capture("words-large-book");
    visible(app, WordsApp::PageSettings); capture("words-large-settings");
    std::puts("PASS: actual LVGL builders render; long word, choices, prompt and complete example stay readable.");
}
'''
(OUT / 'preview.cpp').write_text(prelude + colors + cls + '\n'.join(functions) + main, 'utf-8')
conf = (LVGL / 'lv_conf_template.h').read_text('utf-8').replace('#if 0 /* Set this to "1"', '#if 1 /* Set this to "1"', 1)
conf = conf.replace('#define LV_COLOR_DEPTH 16', '#define LV_COLOR_DEPTH 24')
conf = conf.replace('#define LV_MEM_SIZE (64 * 1024U)', '#define LV_MEM_SIZE (8 * 1024 * 1024U)')
conf = re.sub(r'(#define LV_FONT_FMT_TXT_LARGE\s+)0', r'\g<1>1', conf)
for size in (20, 22, 24, 28, 30, 32, 36, 40, 44):
    conf = re.sub(r'(#define LV_FONT_MONTSERRAT_' + str(size) + r'\s+)0', r'\g<1>1', conf)
(OUT / 'lv_conf.h').write_text(conf, 'utf-8')
cmake = f'''cmake_minimum_required(VERSION 3.20)
project(words_ui_preview LANGUAGES C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(LV_BUILD_CONF_PATH "${{CMAKE_CURRENT_SOURCE_DIR}}/lv_conf.h" CACHE PATH "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG_INTERNAL OFF CACHE BOOL "" FORCE)
add_compile_options(/utf-8 /wd4819)
add_subdirectory("{LVGL.as_posix()}" lvgl)
add_executable(words_ui_preview preview.cpp
    "{(COMP / 'fonts/font_cn_24.c').as_posix()}"
    "{(COMP / 'fonts/font_cn_28.c').as_posix()}"
    "{(COMP / 'fonts/font_cn_32.c').as_posix()}")
target_include_directories(words_ui_preview PRIVATE "{COMP.as_posix()}")
target_link_libraries(words_ui_preview PRIVATE lvgl)
'''
math_comp = COMP.parent / 'brookesia_app_math'
cmake += f"""
add_executable(math_ui_preview "{(ROOT / 'desktop/math_preview.cpp').as_posix()}"
    "{(math_comp / 'math_app.cpp').as_posix()}"
    "{(COMP / 'fonts/font_cn_24.c').as_posix()}"
    "{(COMP / 'fonts/font_cn_28.c').as_posix()}")
target_compile_definitions(math_ui_preview PRIVATE MATH_DESKTOP_PREVIEW)
target_include_directories(math_ui_preview PRIVATE "{math_comp.as_posix()}")
target_link_libraries(math_ui_preview PRIVATE lvgl)
"""
cmake += f'\ninclude("{(ROOT / "tools/science/native.cmake").as_posix()}")\n'
(OUT / 'CMakeLists.txt').write_text(cmake, 'utf-8')
print('Prepared native LVGL preview using UI methods and sample words only.')
