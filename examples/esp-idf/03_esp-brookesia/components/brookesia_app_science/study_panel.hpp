#pragma once
#include "study_core.hpp"
#include "lvgl.h"
#include <functional>
#include <cstring>
#include "../brookesia_app_blocks/blocks_buttons.hpp"
extern "C" {
LV_FONT_DECLARE(font_cn_28);
LV_FONT_DECLARE(font_science_extra_28);
}
namespace study {
struct Salt {
    const char *ion, *anion, *formula, *label, *note;
    int z;
};
#include "study_data.inc"
class Panel {
  public:
    lv_obj_t *root = nullptr, *body = nullptr, *digits = nullptr, *fields[4]{}, *choices[4]{};
    lv_font_t font{};
    std::function<void(int)> jump;
    bool fromChem = false;
    int mode = 0, selected = 0, correct = 0, index = 0, active = 0, rule = 0, ion = 0, topic = 0;
    bool answered = false, review = false;
    string values[4];
    std::vector<Quiz> queue;
    Quiz q;
    static constexpr unsigned ink = 0x18324b, bg = 0xf1f5f9, mint = 0xc1f1df, blue = 0xd6e8ff;
    lv_obj_t *box(lv_obj_t *p, int x, int y, int w, int h) {
        auto o = lv_obj_create(p);
        lv_obj_remove_style_all(o);
        lv_obj_set_pos(o, x, y);
        lv_obj_set_size(o, w, h);
        lv_obj_set_style_bg_color(o, lv_color_hex(bg), 0);
        lv_obj_set_style_bg_opa(o, 255, 0);
        lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
        return o;
    }
    lv_obj_t *label(lv_obj_t *p, string s, int x, int y, int w) {
        auto o = lv_label_create(p);
        lv_obj_set_width(o, w);
        lv_obj_set_pos(o, x, y);
        lv_obj_set_style_text_font(o, &font, 0);
        lv_obj_set_style_text_color(o, lv_color_hex(ink), 0);
        lv_label_set_text(o, s.c_str());
        return o;
    }
    using Fn = std::function<void()>;
    lv_obj_t *btn(lv_obj_t *p, string s, int x, int y, int w, int h, Fn fn, unsigned color = 0xffffff) {
        auto o = lv_button_create(p);
        lv_obj_remove_style_all(o);
        lv_obj_set_pos(o, x, y);
        lv_obj_set_size(o, w, h);
        lv_obj_set_style_radius(o, 14, 0);
        lv_obj_set_style_bg_opa(o, 255, 0);
        lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
        lv_obj_set_style_bg_color(o, lv_color_hex(0x9ac9ef), LV_STATE_PRESSED);
        auto l = label(o, s, 0, 0, w - 8);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(l);
        lv_obj_add_event_cb(
            o,
            [](lv_event_t *e) {
                auto f = static_cast<Fn *>(lv_event_get_user_data(e));
                if (lv_event_get_code(e) == LV_EVENT_DELETE)
                    delete f;
                else if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
                    auto run = *f;
                    run();
                }
            },
            LV_EVENT_ALL, new Fn(std::move(fn)));
        return o;
    }
    void close() {
        if (root)
            lv_obj_delete(root);
        root = body = digits = nullptr;
        mode = 0;
        queue.clear();
    }
    void start(lv_obj_t *p, int page) {
        close();
        fromChem = page == 1;
        font = font_cn_28;
        font.fallback = &font_science_extra_28;
        root = box(p, 0, 0, 480, 480);
        if (page == 1)
            menu();
        else if (page == 2)
            notebook();
        else
            timer();
    }
    void page(int m, string title) {
        lv_obj_clean(root);
        mode = m;
        digits = nullptr;
        label(root, title, 20, 14, 336);
        btn(root, "返回", 358, 8, 104, 48, [this] { back(); }, blue);
        body = box(root, 16, 66, 448, 398);
        lv_obj_add_flag(body, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(body, LV_DIR_VER);
        lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(body, m == 8 ? 5 : 10, 0);
    }
    void line(string s) { label(body, s, 0, 0, 430); }
    void row(string s, Fn f, unsigned color = 0xffffff) { btn(body, s, 0, 0, 430, 58, f, color); }
    bool back() {
        if (!root)
            return false;
        if (mode == 4) {
            if (review)
                notebook();
            else
                menu();
        } else if (mode == 5)
            menu();
        else if (mode == 6)
            salts();
        else if (mode == 7)
            anions();
        else if (mode == 2 && fromChem)
            menu();
        else
            close();
        return true;
    }
    void menu() {
        page(1, "化学练习");
        row("溶解性速查", [this] { salts(); }, mint);
        row("英语与化学错题本", [this] { notebook(); }, blue);
        const char *topics[] = {"元素符号", "化合价", "溶解性", "反应条件", "方程式配平"};
        for (int i = 0; i < 5; i++)
            row(topics[i], [this, i] { practice(i); });
    }
    void notebook() {
        book.load();
        page(2, "错题本");
        queue.clear();
        int day = today();
        for (auto &e : book.items)
            if (e.due <= day || e.due > day + 30)
                queue.push_back(e.q);
        line("共 " + std::to_string(book.items.size()) + " 题    今日待复习 " + std::to_string(queue.size()));
        if (!book.saved)
            line("SD 写入失败，仅本次有效");
        if (!queue.empty())
            row(
                "复习今日错题",
                [this] {
                    review = true;
                    index = 0;
                    question();
                },
                mint);
        if (book.items.empty())
            line("英语或化学答错后自动收录");
        for (int z = 1; z >= 0; z--) {
            int count = 0;
            for (auto &e : book.items)
                if (bool(e.q.element) == bool(z))
                    count++;
            if (count)
                row(
                    string(z ? "化学" : "英语") + "全部重练  " + std::to_string(count),
                    [this, z] {
                        queue.clear();
                        for (auto &e : book.items)
                            if (bool(e.q.element) == bool(z))
                                queue.push_back(e.q);
                        review = true;
                        index = 0;
                        question();
                    },
                    blue);
        }
        line("答对后间隔 1、3、7、15、30 天复习。答错可当天再练。");
    }
    void practice(int t) {
        topic = t;
        queue.clear();
        review = false;
        index = 0;
        for (auto &a : bank)
            if (a.topic == t) {
                auto &v = a.quiz;
                queue.push_back({v.ask, {v.opt[0], v.opt[1], v.opt[2], v.opt[3]}, v.why, v.z});
            }
        for (int i = int(queue.size()) - 1; i > 0; i--)
            std::swap(queue[i], queue[rand() % (i + 1)]);
        if (queue.size() > 10)
            queue.resize(10);
        question();
    }
    void question() {
        if (index >= int(queue.size())) {
            page(4, "本组完成");
            line("已练习 " + std::to_string(index) + " 题");
            row("查看错题本", [this] { notebook(); }, mint);
            if (!review)
                row("再练一组", [this] { practice(topic); });
            return;
        }
        page(4, string(review ? "错题复习  " : "化学小测  ") + std::to_string(index + 1) + " / " +
                    std::to_string(queue.size()));
        q = queue[index];
        answered = false;
        selected = 0;
        correct = rand() % 4;
        std::swap(q.opt[0], q.opt[correct]);
        line(q.ask);
        for (int i = 0; i < 4; i++) {
            auto o = choices[i] =
                btn(body, q.opt[i], 0, 0, 430, 58, [this, i] { submit(i); }, i ? 0xffffff : blue);
            lv_obj_update_layout(o);
            lv_obj_set_height(o, std::max(58, int(lv_obj_get_height(lv_obj_get_child(o, 0))) + 16));
        }
    }
    void submit(int i) {
        bool ok = i == correct;
        std::swap(q.opt[0], q.opt[correct]);
        book.record(q, ok);
        page(4, ok ? "回答正确" : "已收录错题");
        answered = true;
        line(q.ask);
        line("答案  " + q.opt[0]);
        line(q.why);
        if (!book.saved)
            line("SD 写入失败，仅本次有效");
        row(
            "下一题",
            [this] {
                ++index;
                question();
            },
            mint);
        if (q.element && jump)
            row("查看对应元素", [this] { jump(q.element - 1); }, blue);
    }
    void salts() {
        page(5, "溶解性速查");
        line("常温水中性质  ·  选阳离子");
        string prev;
        for (int i = 0; i < int(sizeof(table) / sizeof(*table)); i++)
            if (prev != table[i].ion) {
                prev = table[i].ion;
                row(prev, [this, i] {
                    ion = i;
                    anions();
                });
            }
    }
    void anions() {
        page(6, string(table[ion].ion) + "  选阴离子");
        for (int i = ion; i < int(sizeof(table) / sizeof(*table)) && !strcmp(table[i].ion, table[ion].ion);
             i++) {
            auto &s = table[i];
            row(string(s.anion) + "    " + s.formula + "    " + s.label, [this, i] {
                auto &a = table[i];
                page(7, a.formula);
                line(a.label);
                line(a.note);
                if (jump)
                    row("查看元素与反应", [this, i] { jump(table[i].z - 1); }, mint);
            });
        }
    }
    void timer() {
        auto &c = clock;
        page(3, c.limit == 0 ? "秒表" : c.limit == 300000 ? "休息倒计时" : "专注倒计时");
        digits = label(body, "", 0, 0, 430);
        lv_obj_set_style_text_font(digits, &lv_font_montserrat_40, 0);
        lv_obj_set_style_text_align(digits, LV_TEXT_ALIGN_CENTER, 0);
        update();
        row(c.running ? "暂停" : c.alarm ? "重新开始" : "开始", [this] { toggle(); }, mint);
        row("归零", [this] {
            clock.reset(clock.limit);
            timer();
        });
        row(
            "专注 25 分钟",
            [this] {
                clock.reset(1500000);
                timer();
            },
            blue);
        row(
            "休息 5 分钟",
            [this] {
                clock.reset(300000);
                timer();
            },
            blue);
        row(
            "秒表",
            [this] {
                clock.reset(0);
                timer();
            },
            blue);
    }
    void update() {
        if (!digits)
            return;
        auto &c = clock;
        unsigned sec = c.limit ? (c.limit - c.elapsed + 999) / 1000 : c.elapsed / 1000;
        char b[28];
        snprintf(b, sizeof b, "%02u:%02u:%02u", sec / 3600, sec / 60 % 60, sec % 60);
        lv_label_set_text(digits, b);
    }
    void toggle() {
        clock.tick(lv_tick_get());
        if (clock.alarm)
            clock.reset(clock.limit);
        clock.running = !clock.running;
        timer();
    }
    void keys(int k) {
        if (mode == 3 && (k & 4)) {
            toggle();
            return;
        }
        if (mode != 4 || index >= int(queue.size()))
            return;
        if (answered) {
            if (k & 4) {
                ++index;
                question();
            } else
                lv_obj_scroll_by(body, 0, k & 1 ? 100 : -100, LV_ANIM_OFF);
            return;
        }
        if (k & 4) {
            submit(selected);
            return;
        }
        selected = (selected + (k & 1 ? 3 : 1)) % 4;
        for (int i = 0; i < 4; i++)
            lv_obj_set_style_bg_color(choices[i], lv_color_hex(i == selected ? blue : 0xffffff), 0);
        lv_obj_scroll_to_view(choices[selected], LV_ANIM_OFF);
    }
    void calc(lv_obj_t *p, int r) {
        startCalc(p);
        rule = r;
        active = 0;
        for (auto &v : values)
            v.clear();
        page(8, "代入计算");
        line("按标注单位输入，留空所求量");
        auto &spec = rules[r];
        auto grid = box(body, 0, 0, 432, 154);
        for (int i = 0; i < 4 && spec.names[i]; i++)
            fields[i] = btn(
                grid, spec.names[i], i % 2 * 216, i / 2 * 77, 210, 74,
                [this, i] {
                    active = i;
                    refresh();
                },
                i ? 0xffffff : blue);
        auto pad = box(body, 0, 0, 432, 188);
        const char *keys[] = {"7", "8", "9", "删除", "4", "5", "6", "清空", "1", "2", "3", "0", ".", "计算"};
        for (int i = 0; i < 14; i++)
            btn(
                pad, keys[i], i % 4 * 108, i / 4 * 47, i == 13 ? 316 : 102, 44,
                [this, i] {
                    auto &v = values[active];
                    if (i == 13) {
                        lineResult();
                        return;
                    }
                    if (i == 3) {
                        if (!v.empty())
                            v.pop_back();
                    } else if (i == 7)
                        v.clear();
                    else if (v.size() < 10) {
                        char c = "789 456 1230."[i];
                        if (c != '.' || v.find('.') == string::npos)
                            v += c;
                    }
                    refresh();
                },
                i == 13 ? mint : 0xffffff);
    }
    void startCalc(lv_obj_t *p) {
        close();
        font = font_cn_28;
        font.fallback = &font_science_extra_28;
        root = box(p, 0, 0, 480, 480);
    }
    void refresh() {
        if (lv_obj_get_child_count(body) > 3)
            lv_obj_delete(lv_obj_get_child(body, 3));
        for (int i = 0; i < 4 && rules[rule].names[i]; i++) {
            auto o = fields[i];
            string s = rules[rule].names[i];
            if (!values[i].empty())
                s += "\n" + values[i];
            auto l = lv_obj_get_child(o, 0);
            lv_label_set_text(l, s.c_str());
            lv_obj_set_style_text_line_space(l, 0, 0);
            lv_obj_set_style_bg_color(o, lv_color_hex(i == active ? blue : 0xffffff), 0);
        }
    }
    void lineResult() {
        refresh();
        line(solve(rules[rule], values));
        lv_obj_update_layout(body);
        lv_obj_scroll_to_view(lv_obj_get_child(body, 3), LV_ANIM_OFF);
    }
};
inline Panel chemPanel, physicsPanel, wordPanel;
} // namespace study
