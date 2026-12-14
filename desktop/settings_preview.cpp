#include "settings_app.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
using esp_brookesia::apps::SettingsApp;
static std::array<uint8_t,480*480*3> pixels{},draw{};
static uint32_t tick=0;
static void flush(lv_display_t *d,const lv_area_t *a,uint8_t *p){int w=lv_area_get_width(a);for(int y=a->y1;y<=a->y2;++y)std::memcpy(pixels.data()+(y*480+a->x1)*3,p+(y-a->y1)*w*3,w*3);lv_display_flush_ready(d);}
static void glyphs(lv_obj_t *obj){
    if(lv_obj_has_flag(obj,LV_OBJ_FLAG_HIDDEN))return;
    if(lv_obj_check_type(obj,&lv_label_class)){auto *p=reinterpret_cast<const unsigned char *>(lv_label_get_text(obj));const auto *font=lv_obj_get_style_text_font(obj,LV_PART_MAIN);
        while(*p){uint32_t cp=*p++;int n=0;if((cp&0xe0)==0xc0){cp&=31;n=1;}else if((cp&0xf0)==0xe0){cp&=15;n=2;}else if((cp&0xf8)==0xf0){cp&=7;n=3;}while(n--&&*p)cp=(cp<<6)|(*p++&63);lv_font_glyph_dsc_t g{};if(cp>31&&!lv_font_get_glyph_dsc(font,&g,cp,0)){std::printf("Missing glyph U+%04X\n",cp);std::exit(1);}}}
    for(uint32_t i=0;i<lv_obj_get_child_count(obj);++i)glyphs(lv_obj_get_child(obj,i));
}
static void capture(const char *name){tick+=1000;lv_obj_update_layout(lv_screen_active());glyphs(lv_screen_active());lv_refr_now(nullptr);FILE *f=std::fopen((std::string(name)+".ppm").c_str(),"wb");assert(f);std::fprintf(f,"P6\n480 480\n255\n");for(size_t i=0;i<pixels.size();i+=3){uint8_t rgb[]={pixels[i+2],pixels[i+1],pixels[i]};std::fwrite(rgb,1,3,f);}std::fclose(f);}
static lv_obj_t *find(lv_obj_t *o,const char *s){if(lv_obj_check_type(o,&lv_label_class)&&!std::strcmp(lv_label_get_text(o),s))return o;for(uint32_t i=0;i<lv_obj_get_child_count(o);++i)if(auto *r=find(lv_obj_get_child(o,i),s))return r;return nullptr;}
static bool click(lv_obj_t *o,const char *s){auto *label=find(o,s);if(!label)return false;auto *parent=lv_obj_get_parent(label);if(!lv_obj_check_type(parent,&lv_button_class))return false;lv_obj_send_event(parent,LV_EVENT_CLICKED,nullptr);return true;}
static lv_obj_t *type(lv_obj_t *o,const lv_obj_class_t *cls,int &skip){if(lv_obj_check_type(o,cls)){if(skip==0)return o;--skip;}for(uint32_t i=0;i<lv_obj_get_child_count(o);++i)if(auto *r=type(lv_obj_get_child(o,i),cls,skip))return r;return nullptr;}
int main(){std::setvbuf(stdout,nullptr,_IONBF,0);lv_init();lv_tick_set_cb([](){return tick;});auto *display=lv_display_create(480,480);lv_display_set_color_format(display,LV_COLOR_FORMAT_RGB888);lv_display_set_buffers(display,draw.data(),nullptr,draw.size(),LV_DISPLAY_RENDER_MODE_FULL);lv_display_set_flush_cb(display,flush);auto *screen=lv_screen_active();lv_obj_remove_style_all(screen);SettingsApp app;assert(app.init());assert(app.run());capture("settings-home");
    int zero=0;auto *light=type(screen,&lv_slider_class,zero);assert(light);lv_slider_set_value(light,35,LV_ANIM_OFF);lv_obj_send_event(light,LV_EVENT_VALUE_CHANGED,nullptr);lv_obj_send_event(light,LV_EVENT_RELEASED,nullptr);assert(device_settings::brightness()==35);
    int one=1;auto *sound=type(screen,&lv_slider_class,one);assert(sound);lv_slider_set_value(sound,0,LV_ANIM_OFF);lv_obj_send_event(sound,LV_EVENT_VALUE_CHANGED,nullptr);lv_obj_send_event(sound,LV_EVENT_RELEASED,nullptr);assert(device_settings::volume()==0);
    assert(click(screen,"无线网络"));capture("settings-wifi");assert(click(screen,"扫描网络"));app.previewTick();capture("settings-networks");assert(click(screen,"Demo network"));capture("settings-password");
    zero=0;auto *keyboard=type(screen,&lv_keyboard_class,zero);assert(keyboard);lv_obj_update_layout(screen);lv_area_t keyboardArea;lv_obj_get_coords(keyboard,&keyboardArea);assert(keyboardArea.y1>=300&&keyboardArea.y2<=479);
    zero=0;auto *entry=type(screen,&lv_textarea_class,zero);assert(entry&&lv_textarea_get_password_mode(entry));assert(lv_textarea_get_password_show_time(entry)==0);lv_textarea_set_text(entry,"x");assert(click(screen,"连接"));assert(find(screen,"密码至少需要 8 个字符"));
    lv_textarea_set_text(entry,"test-only-password");assert(click(screen,"连接"));app.previewTick();assert(device_settings::connected());assert(find(screen,"连接成功，已保存"));capture("settings-connected");
    assert(click(screen,"断开连接"));app.previewTick();assert(!device_settings::connected()&&!device_settings::autoConnect());assert(app.back());assert(find(screen,"设置"));assert(app.close());assert(lv_obj_get_child_count(screen)==0);
    assert(app.run());assert(click(screen,"无线网络"));zero=0;auto *toggle=type(screen,&lv_switch_class,zero);assert(toggle);lv_obj_remove_state(toggle,LV_STATE_CHECKED);lv_obj_send_event(toggle,LV_EVENT_VALUE_CHANGED,nullptr);app.previewTick();assert(!device_settings::wifiEnabled());capture("settings-wifi-off");
    assert(device_settings::request(device_settings::Operation::Enable));assert(device_settings::busy());assert(app.close());assert(app.run());assert(!device_settings::busy()&&device_settings::wifiEnabled());assert(app.close());
    std::puts("PASS: settings glyphs, brightness/volume, wifi scan/connect/disconnect, password masking/validation, persistent-state backend, back hierarchy, close/reopen");
}
