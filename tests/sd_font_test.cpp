#include "lvgl.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>
#ifdef _MSC_VER
#include <crtdbg.h>
#endif
extern "C" {
LV_FONT_DECLARE(font_cn_24);
LV_FONT_DECLARE(font_cn_28);
LV_FONT_DECLARE(font_cn_32);
LV_FONT_DECLARE(reference_cn_28);
LV_FONT_DECLARE(reference_cn_32);
void font_cn_28_bind(const uint8_t *);
void font_cn_32_bind(const uint8_t *);
}
static std::vector<uint8_t> read(const char *path) {
    std::ifstream in(path, std::ios::binary); assert(in.good());
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(in), {});
}
static unsigned compare(const lv_font_t *reference, const lv_font_t *sd) {
    unsigned glyphs = 0;
    alignas(64) std::array<uint8_t, 4096> a{}, b{};
    lv_draw_buf_t ab{}, bb{};
    assert(lv_draw_buf_init(&ab, 64, 64, LV_COLOR_FORMAT_A8, 64, a.data(), a.size()) == LV_RESULT_OK);
    assert(lv_draw_buf_init(&bb, 64, 64, LV_COLOR_FORMAT_A8, 64, b.data(), b.size()) == LV_RESULT_OK);
    for (uint32_t cp = 32; cp < 65536; ++cp) {
        lv_font_glyph_dsc_t x{}, y{};
        const bool has_reference = reference->get_glyph_dsc(reference, &x, cp, 0);
        const bool has_sd = sd->get_glyph_dsc(sd, &y, cp, 0);
        assert(has_reference == has_sd);
        if (!has_reference) continue;
        ++glyphs;
        assert(x.adv_w == y.adv_w && x.box_w == y.box_w && x.box_h == y.box_h);
        assert(x.ofs_x == y.ofs_x && x.ofs_y == y.ofs_y && x.stride == y.stride && x.format == y.format);
        assert(x.gid.index == y.gid.index);
        assert(x.box_w <= 64 && x.box_h <= 64);
        x.resolved_font = reference; y.resolved_font = sd;
        a.fill(0xA7); b.fill(0xA7);
        const void *r = reference->get_glyph_bitmap(&x, &ab);
        const void *s = sd->get_glyph_bitmap(&y, &bb);
        assert((r == nullptr) == (s == nullptr));
        assert(a == b); // Compare LVGL's decoded A8 pixels, including untouched padding.
    }
    return glyphs;
}
int main(int argc, char **argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
#ifdef _MSC_VER
    _set_error_mode(_OUT_TO_STDERR);
#endif
    assert(argc == 3);
    lv_init();
    lv_font_glyph_dsc_t fallback{};
    assert(!font_cn_28.get_glyph_dsc(&font_cn_28, &fallback, 'A', 0));
    assert(lv_font_get_glyph_dsc(&font_cn_28, &fallback, 'A', 0));
    assert(fallback.resolved_font == &font_cn_24);
    assert(lv_font_get_glyph_dsc(&font_cn_32, &fallback, 'A', 0));
    assert(fallback.resolved_font == &font_cn_24);
    auto a = read(argv[1]), b = read(argv[2]);
    assert(a.size() == 954629 && b.size() == 1247790);
    font_cn_28_bind(a.data()); font_cn_32_bind(b.data());
    const unsigned count = compare(&reference_cn_28, &font_cn_28) + compare(&reference_cn_32, &font_cn_32);
    assert(count == 5772);
    font_cn_28_bind(nullptr); font_cn_32_bind(nullptr);
    assert(lv_font_get_glyph_dsc(&font_cn_28, &fallback, 'A', 0));
    assert(fallback.resolved_font == &font_cn_24);
    std::printf("PASS: %u glyphs have identical metrics and decoded LVGL pixels; NULL SD binding safely uses embedded fallback\n", count);
    lv_deinit();
}
