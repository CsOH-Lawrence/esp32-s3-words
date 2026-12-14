// SPDX-License-Identifier: MIT
// Actual application builders and event handlers, with an offscreen display.
#include "math_app.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
using esp_brookesia::apps::MathApp;
static std::array<uint8_t,480*480*3> pixels{},draw{};
static uint32_t tick=0;
static void flush(lv_display_t *display,const lv_area_t *a,uint8_t *p) {
    const int w=lv_area_get_width(a);
    for(int y=a->y1;y<=a->y2;++y)std::memcpy(pixels.data()+(y*480+a->x1)*3,p+(y-a->y1)*w*3,w*3);
    lv_display_flush_ready(display);
}
static void glyphs(lv_obj_t *obj) {
    if(lv_obj_check_type(obj,&lv_label_class)) {
        const auto *p=reinterpret_cast<const unsigned char *>(lv_label_get_text(obj));
        const auto *font=lv_obj_get_style_text_font(obj,LV_PART_MAIN);
        while(*p) {
            uint32_t cp=*p++;int n=0;
            if((cp&0xe0)==0xc0){cp&=31;n=1;}else if((cp&0xf0)==0xe0){cp&=15;n=2;}else if((cp&0xf8)==0xf0){cp&=7;n=3;}
            while(n--&&*p)cp=(cp<<6)|(*p++&63);
            lv_font_glyph_dsc_t d{};
            if(cp>31&&!lv_font_get_glyph_dsc(font,&d,cp,0)){std::printf("Missing glyph U+%04X\n",cp);std::exit(1);}
        }
    }
    for(uint32_t i=0;i<lv_obj_get_child_count(obj);++i)glyphs(lv_obj_get_child(obj,i));
}
static void capture(const char *name) {
    tick+=1000;lv_obj_update_layout(lv_screen_active());glyphs(lv_screen_active());lv_refr_now(nullptr);
    std::string path=std::string(name)+".ppm";FILE *f=std::fopen(path.c_str(),"wb");assert(f);
    std::fprintf(f,"P6\n480 480\n255\n");
    for(size_t i=0;i<pixels.size();i+=3){uint8_t rgb[]={pixels[i+2],pixels[i+1],pixels[i]};std::fwrite(rgb,1,3,f);}
    std::fclose(f);std::printf("Rendered %s\n",name);
}
static bool click(lv_obj_t *obj,const char *text) {
    if(lv_obj_check_type(obj,&lv_button_class)&&lv_obj_get_child_count(obj)) {
        auto *child=lv_obj_get_child(obj,0);
        if(lv_obj_check_type(child,&lv_label_class)&&!std::strcmp(lv_label_get_text(child),text)) {
            lv_obj_send_event(obj,LV_EVENT_CLICKED,nullptr);return true;
        }
    }
    for(uint32_t i=0;i<lv_obj_get_child_count(obj);++i)if(click(lv_obj_get_child(obj,i),text))return true;
    return false;
}
static lv_obj_t *textarea(lv_obj_t *obj) {
    if(lv_obj_check_type(obj,&lv_textarea_class))return obj;
    for(uint32_t i=0;i<lv_obj_get_child_count(obj);++i)if(auto *p=textarea(lv_obj_get_child(obj,i)))return p;
    return nullptr;
}
static bool contains(lv_obj_t *obj,const char *s) {
    if(lv_obj_check_type(obj,&lv_label_class)&&std::strstr(lv_label_get_text(obj),s))return true;
    for(uint32_t i=0;i<lv_obj_get_child_count(obj);++i)if(contains(lv_obj_get_child(obj,i),s))return true;
    return false;
}
int main() {
    lv_init();lv_tick_set_cb([](){return tick;});auto *display=lv_display_create(480,480);
    lv_display_set_color_format(display,LV_COLOR_FORMAT_RGB888);
    lv_display_set_buffers(display,draw.data(),nullptr,draw.size(),LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display,flush);
    auto *screen=lv_screen_active();
    MathApp calc(MathApp::Calculator,"Calculator");assert(calc.run());
    for(const char *s:{"7","+","8","="})assert(click(screen,s));
    assert(contains(screen,"15"));assert(click(screen,"+/-"));assert(click(screen,"="));assert(contains(screen,"-15"));
    calc.previewExpression("(12+8)*3-5^2");assert(contains(screen,"35"));capture("math-calculator");
    calc.previewExpression("1/0");assert(contains(screen,"无定义"));capture("math-domain-error");calc.close();lv_obj_clean(screen);
    MathApp eq(MathApp::Equations,"Equations");assert(eq.run());
    for(int i=1;i<=3;++i){eq.previewDegree(i);capture(("math-equation-"+std::to_string(i)).c_str());}
    assert(contains(screen,"x1 = 1")&&contains(screen,"x3 = 3"));
    eq.previewDegree(2);
    for(int i=2;i<4;++i){eq.previewEditor(i);lv_textarea_set_text(textarea(screen),i==2?"0":"1");assert(click(screen,"OK"));}
    assert(contains(screen,"1i"));capture("math-complex-roots");
    eq.previewEditor(1);capture("math-number-editor");assert(click(screen,"取消"));eq.close();lv_obj_clean(screen);
    MathApp graph(MathApp::Graph,"Graph");assert(graph.run());capture("math-sine");
    graph.previewExpression("x^2-2");capture("math-parabola");
    graph.previewExpression("1/x");capture("math-reciprocal");
    graph.previewEditor(-1);capture("math-function-editor");assert(click(screen,"更多"));capture("math-more-functions");
    lv_textarea_set_text(textarea(screen),"sin(");assert(click(screen,"OK"));assert(contains(screen,"请检查表达式"));
    lv_textarea_set_text(textarea(screen),"cos(x)");assert(click(screen,"OK"));
    assert(click(screen,"范围"));capture("math-range-editor");assert(click(screen,"完成"));
    for(const char *s:{"+","-","<",">","适配"})assert(click(screen,s));
    assert(click(screen,"范围"));assert(click(screen,"复位"));
    graph.previewEditor(-1);lv_textarea_set_text(textarea(screen),"x^2+3x-7");assert(click(screen,"OK"));
    auto window=graph.previewWindow();assert(window.ymin < -9.25&&window.ymax>123);
    assert(contains(screen,"y = x^2+3x-7"));capture("math-auto-fit-parabola");
    assert(click(screen,"+"));window=graph.previewWindow();assert(window.ymin < -9.25&&window.ymax>33);
    capture("math-auto-fit-zoom");
    graph.previewEditor(6);lv_textarea_set_text(textarea(screen),"0");assert(click(screen,"OK"));assert(click(screen,"完成"));
    assert(graph.previewWindow().ymin==0);assert(click(screen,"适配"));assert(graph.previewWindow().ymin < -9.25);
    graph.previewExpression("sqrt(-1)");assert(contains(screen,"无有效数值"));capture("math-undefined-range");
    graph.close();lv_obj_clean(screen);
    std::puts("PASS: actual math UI rendering, glyph coverage, button evaluation, sign change, coefficients, complex roots, editor validation, graph controls and cleanup");
}
