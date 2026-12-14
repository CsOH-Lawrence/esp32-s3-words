#include "settings_app.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#ifndef SETTINGS_DESKTOP_PREVIEW
#include "esp_brookesia.hpp"
#include "esp_heap_caps.h"
#endif
extern "C" {LV_FONT_DECLARE(font_cn_28);LV_FONT_DECLARE(font_cn_24);}
namespace {
constexpr uint32_t Bg=0xf2f5f8,Ink=0x16283c,Blue=0x2167ad,Muted=0x52677b;
const lv_font_t *smallFont(){static lv_font_t font=font_cn_24;font.fallback=&font_cn_28;return &font;}
const lv_image_dsc_t *settingsIcon(){
    static lv_image_dsc_t image{};if(image.data)return &image;
#ifdef SETTINGS_DESKTOP_PREVIEW
    auto *pixels=static_cast<uint16_t *>(std::malloc(112*112*2));
#else
    auto *pixels=static_cast<uint16_t *>(heap_caps_malloc(112*112*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
#endif
    if(!pixels)return nullptr;
    for(int y=0;y<112;++y)for(int x=0;x<112;++x){
        const float dx=x-56,dy=y-56,r2=dx*dx+dy*dy;
        const bool tooth=(std::abs(dx)<8||std::abs(dy)<8||std::abs(dx-dy)<10||std::abs(dx+dy)<10);
        const bool mark=(r2>15*15&&r2<31*31)||(tooth&&r2>26*26&&r2<40*40);
        const uint32_t c=mark?0xffffff:0x5b6b83;
        pixels[y*112+x]=uint16_t(((c>>19)<<11)|(((c>>10)&63)<<5)|((c>>3)&31));
    }
    image.header.magic=LV_IMAGE_HEADER_MAGIC;image.header.cf=LV_COLOR_FORMAT_RGB565;
    image.header.w=112;image.header.h=112;image.header.stride=224;image.data_size=112*112*2;image.data=reinterpret_cast<uint8_t *>(pixels);return &image;
}
void disable(lv_obj_t *o,bool value){if(!o)return;if(value)lv_obj_add_state(o,LV_STATE_DISABLED);else lv_obj_remove_state(o,LV_STATE_DISABLED);}
void checked(lv_obj_t *o,bool value){if(!o)return;if(value)lv_obj_add_state(o,LV_STATE_CHECKED);else lv_obj_remove_state(o,LV_STATE_CHECKED);}
}
namespace esp_brookesia::apps {
SettingsApp::SettingsApp():App("Settings",settingsIcon(),true,false,false){}
bool SettingsApp::init(){device_settings::initialize();return true;}
lv_obj_t *SettingsApp::box(lv_obj_t *p,int x,int y,int w,int h,uint32_t color){auto *o=lv_obj_create(p);lv_obj_remove_style_all(o);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);lv_obj_set_style_bg_color(o,lv_color_hex(color),0);lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);lv_obj_set_style_radius(o,14,0);lv_obj_remove_flag(o,LV_OBJ_FLAG_SCROLLABLE);return o;}
lv_obj_t *SettingsApp::label(lv_obj_t *p,const char *s,int x,int y,int w,const lv_font_t *font,uint32_t color){auto *o=lv_label_create(p);lv_label_set_text(o,s);lv_obj_set_pos(o,x,y);lv_obj_set_width(o,w);lv_obj_set_style_text_font(o,font,0);lv_obj_set_style_text_color(o,lv_color_hex(color),0);lv_label_set_long_mode(o,LV_LABEL_LONG_WRAP);return o;}
lv_obj_t *SettingsApp::button(lv_obj_t *p,const char *s,int x,int y,int w,int h,int action,int index){auto *o=lv_button_create(p);lv_obj_remove_style_all(o);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);lv_obj_set_style_bg_color(o,lv_color_hex(0xe3edf5),0);lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);lv_obj_set_style_radius(o,12,0);lv_obj_set_style_opa(o,100,LV_STATE_DISABLED);auto *t=label(o,s,8,0,w-16,&font_cn_28,Blue);lv_obj_set_style_text_align(t,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(t);auto *b=new Binding{this,action,index};lv_obj_add_event_cb(o,event,LV_EVENT_CLICKED,b);lv_obj_add_event_cb(o,[](lv_event_t *e){delete static_cast<Binding *>(lv_event_get_user_data(e));},LV_EVENT_DELETE,b);return o;}
bool SettingsApp::run(){if(root_)return true;root_=box(lv_screen_active(),0,0,480,480,Bg);title_=label(root_,"设置",20,19,320,&font_cn_28,Ink);button(root_,"返回",356,12,108,48,Back);body_=box(root_,0,72,480,408,Bg);show(Home);timer_=lv_timer_create([](lv_timer_t *t){static_cast<SettingsApp *>(lv_timer_get_user_data(t))->refresh();},250,this);return true;}
void SettingsApp::show(Page p){
    page_=p;lv_obj_clean(body_);brightnessValue_=volumeValue_=wifiState_=wifiSwitch_=autoSwitch_=scan_=disconnect_=networkList_=password_=connect_=status_=nullptr;
    lv_label_set_text(title_,p==Home?"设置":p==Wifi?"无线网络":"连接网络");
    if(p==Home)home();else if(p==Wifi)wifi();else password();refresh();
}
void SettingsApp::home(){
    auto *light=box(body_,16,0,448,114,0xffffff);label(light,"屏幕亮度",18,14,290,&font_cn_28,Ink);brightnessValue_=label(light,"",332,14,100,&lv_font_montserrat_24,Blue);
    auto *slider=lv_slider_create(light);lv_obj_set_pos(slider,28,76);lv_obj_set_size(slider,392,14);lv_obj_set_ext_click_area(slider,20);lv_slider_set_range(slider,10,100);lv_slider_set_value(slider,device_settings::brightness(),LV_ANIM_OFF);lv_obj_set_style_bg_color(slider,lv_color_hex(Blue),LV_PART_INDICATOR);lv_obj_set_style_bg_color(slider,lv_color_hex(Blue),LV_PART_KNOB);
    lv_obj_add_event_cb(slider,[](lv_event_t *e){auto *self=static_cast<SettingsApp *>(lv_event_get_user_data(e));auto *s=static_cast<lv_obj_t *>(lv_event_get_target(e));auto code=lv_event_get_code(e);if(code!=LV_EVENT_VALUE_CHANGED&&code!=LV_EVENT_RELEASED)return;device_settings::brightness(lv_slider_get_value(s),code==LV_EVENT_RELEASED);self->refresh();},LV_EVENT_ALL,this);
    auto *sound=box(body_,16,126,448,114,0xffffff);label(sound,"声音大小",18,14,290,&font_cn_28,Ink);volumeValue_=label(sound,"",332,14,100,&lv_font_montserrat_24,Blue);
    slider=lv_slider_create(sound);lv_obj_set_pos(slider,28,76);lv_obj_set_size(slider,392,14);lv_obj_set_ext_click_area(slider,20);lv_slider_set_range(slider,0,100);lv_slider_set_value(slider,device_settings::volume(),LV_ANIM_OFF);lv_obj_set_style_bg_color(slider,lv_color_hex(Blue),LV_PART_INDICATOR);lv_obj_set_style_bg_color(slider,lv_color_hex(Blue),LV_PART_KNOB);
    lv_obj_add_event_cb(slider,[](lv_event_t *e){auto *self=static_cast<SettingsApp *>(lv_event_get_user_data(e));auto *s=static_cast<lv_obj_t *>(lv_event_get_target(e));auto code=lv_event_get_code(e);if(code!=LV_EVENT_VALUE_CHANGED&&code!=LV_EVENT_RELEASED)return;device_settings::volume(lv_slider_get_value(s),code==LV_EVENT_RELEASED);self->refresh();},LV_EVENT_ALL,this);
    auto *network=button(body_,"",16,252,448,88,WifiPage);lv_obj_set_style_bg_color(network,lv_color_hex(0xffffff),0);label(network,"无线网络",18,10,330,&font_cn_28,Ink);wifiState_=label(network,"",18,49,360,smallFont(),Muted);label(network,">",398,25,32,&lv_font_montserrat_28,Blue);
    label(body_,device_settings::sdReady()?"SD 卡：已就绪":"SD 卡：未就绪",24,359,430,&font_cn_28,Muted);
}
void SettingsApp::wifi(){
    auto *row=box(body_,16,0,448,58,0xffffff);label(row,"无线网络",16,15,310,&font_cn_28,Ink);wifiSwitch_=lv_switch_create(row);lv_obj_set_pos(wifiSwitch_,354,12);lv_obj_set_size(wifiSwitch_,74,34);lv_obj_set_ext_click_area(wifiSwitch_,10);
    lv_obj_add_event_cb(wifiSwitch_,[](lv_event_t *e){auto *a=static_cast<SettingsApp *>(lv_event_get_user_data(e));if(a->refreshControls_)return;bool enabled=lv_obj_has_state(static_cast<lv_obj_t *>(lv_event_get_target(e)),LV_STATE_CHECKED);if(device_settings::request(enabled?device_settings::Operation::Enable:device_settings::Operation::Disable)){a->notice_="正在更新网络状态";}a->refresh();},LV_EVENT_VALUE_CHANGED,this);
    row=box(body_,16,68,448,58,0xffffff);label(row,"开机自动连接",16,15,310,&font_cn_28,Ink);autoSwitch_=lv_switch_create(row);lv_obj_set_pos(autoSwitch_,354,12);lv_obj_set_size(autoSwitch_,74,34);lv_obj_set_ext_click_area(autoSwitch_,10);
    lv_obj_add_event_cb(autoSwitch_,[](lv_event_t *e){auto *a=static_cast<SettingsApp *>(lv_event_get_user_data(e));if(a->refreshControls_)return;device_settings::autoConnect(lv_obj_has_state(static_cast<lv_obj_t *>(lv_event_get_target(e)),LV_STATE_CHECKED));},LV_EVENT_VALUE_CHANGED,this);
    scan_=button(body_,"扫描网络",16,138,216,52,Scan);disconnect_=button(body_,"断开连接",248,138,216,52,Disconnect);
    status_=label(body_,"",22,202,436,smallFont(),Muted);lv_obj_set_height(status_,54);lv_label_set_long_mode(status_,LV_LABEL_LONG_WRAP);
    networkList_=box(body_,16,262,448,134,Bg);lv_obj_add_flag(networkList_,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_scroll_dir(networkList_,LV_DIR_VER);listNetworks();
}
void SettingsApp::listNetworks(){if(!networkList_)return;lv_obj_clean(networkList_);if(!networks_.count){label(networkList_,"点扫描，选择要连接的网络",8,16,420,smallFont(),Muted);return;}
    for(int i=0;i<networks_.count;++i){auto *b=button(networkList_,"",0,i*76,440,68,SelectNetwork,i);lv_obj_set_style_bg_color(b,lv_color_hex(0xffffff),0);auto *name=label(b,networks_.networks[i].name,16,8,405,&font_cn_28,Ink);lv_label_set_long_mode(name,LV_LABEL_LONG_DOT);char hint[64];std::snprintf(hint,sizeof(hint),"%s  %d dBm",networks_.networks[i].secure?"需要密码":"开放网络",networks_.networks[i].signal);label(b,hint,16,39,405,smallFont(),Muted);}
}
void SettingsApp::password(){
    auto *network=label(body_,selected_.name,20,0,440,&font_cn_28,Ink);lv_label_set_long_mode(network,LV_LABEL_LONG_DOT);
    label(body_,selected_.secure?"输入网络密码":"开放网络，无需密码",20,40,440,smallFont(),Muted);
    password_=lv_textarea_create(body_);lv_obj_set_pos(password_,16,78);lv_obj_set_size(password_,448,50);lv_obj_set_style_text_font(password_,&lv_font_montserrat_24,0);lv_textarea_set_one_line(password_,true);lv_textarea_set_max_length(password_,63);lv_textarea_set_password_mode(password_,true);lv_textarea_set_password_show_time(password_,0);
    connect_=button(body_,"连接",16,140,448,48,Connect);
    status_=label(body_,"",22,198,436,smallFont(),Muted);lv_obj_set_height(status_,46);
    auto *keyboard=lv_keyboard_create(body_);lv_obj_set_align(keyboard,LV_ALIGN_TOP_LEFT);lv_obj_set_pos(keyboard,0,250);lv_obj_set_size(keyboard,480,158);lv_keyboard_set_textarea(keyboard,password_);lv_obj_set_style_text_font(keyboard,&lv_font_montserrat_20,LV_PART_ITEMS);lv_obj_set_style_bg_color(keyboard,lv_color_hex(0xdfe8ef),0);
    lv_obj_add_event_cb(keyboard,[](lv_event_t *e){auto *a=static_cast<SettingsApp *>(lv_event_get_user_data(e));if(lv_event_get_code(e)==LV_EVENT_READY)a->action(Connect,0);else if(lv_event_get_code(e)==LV_EVENT_CANCEL)a->back();},LV_EVENT_ALL,this);
}
void SettingsApp::refresh(){
    if(!root_)return;
    device_settings::Result result;
    if(device_settings::takeResult(result)){
        if(result.operation==device_settings::Operation::Scan){networks_=result;notice_=result.ok?(result.count?"点选下面的网络":"没有找到网络，可重新扫描"):"扫描失败，请重试";listNetworks();}
        else if(result.operation==device_settings::Operation::Connect){notice_=result.superseded?"网络已在其他页面更新":result.ok?"连接成功，已保存":"连接失败，请检查密码后重试";if((result.ok||result.superseded)&&page_==Password){show(Wifi);return;}}
        else notice_=result.ok?"网络状态已更新":"操作失败，请重试";
    }
    char n[16];if(brightnessValue_){std::snprintf(n,sizeof(n),"%d%%",device_settings::brightness());lv_label_set_text(brightnessValue_,n);}if(volumeValue_){std::snprintf(n,sizeof(n),"%d%%",device_settings::volume());lv_label_set_text(volumeValue_,n);}
    const bool enabled=device_settings::wifiEnabled(),busy=device_settings::busy();
    const char *state=!enabled?"已关闭":device_settings::connected()?"已连接":"未连接";
    if(wifiState_)lv_label_set_text(wifiState_,state);
    refreshControls_=true;checked(wifiSwitch_,enabled);checked(autoSwitch_,device_settings::autoConnect());refreshControls_=false;
    disable(wifiSwitch_,busy);disable(autoSwitch_,busy);disable(scan_,busy||!enabled);disable(disconnect_,busy||!enabled||!device_settings::connected());disable(connect_,busy);
    if(networkList_)disable(networkList_,busy||!enabled);
    if(status_){std::string message=notice_;if(message.empty()){message=state;if(device_settings::connected()){auto saved=device_settings::savedNetwork();if(!saved.empty())message+=" · "+saved;}}lv_label_set_text(status_,message.c_str());}
}
void SettingsApp::action(int action,int index){
    if(action==Back){back();return;}if(action==WifiPage){notice_="";show(Wifi);return;}
    if(device_settings::busy())return;
    if(action==Scan){notice_=device_settings::request(device_settings::Operation::Scan)?"正在扫描附近网络":"暂时无法扫描";}
    if(action==Disconnect){notice_=device_settings::request(device_settings::Operation::Disconnect)?"正在断开连接":"暂时无法操作";}
    if(action==SelectNetwork){if(!device_settings::wifiEnabled()||index<0||index>=networks_.count)return;selected_=networks_.networks[index];notice_="";show(Password);return;}
    if(action==Connect){const char *pass=lv_textarea_get_text(password_);if(selected_.secure&&std::strlen(pass)<8){notice_="密码至少需要 8 个字符";}else notice_=device_settings::request(device_settings::Operation::Connect,selected_.name,selected_.secure?pass:"")?"正在连接，请稍候":"暂时无法连接";}
    refresh();
}
void SettingsApp::event(lv_event_t *e){auto binding=*static_cast<Binding *>(lv_event_get_user_data(e));binding.app->action(binding.action,binding.index);}
bool SettingsApp::back(){if(page_==Password){notice_="";show(Wifi);return true;}if(page_==Wifi){show(Home);return true;}return notifyCoreClosed();}
bool SettingsApp::close(){if(timer_)lv_timer_pause(timer_);timer_=nullptr;if(root_)lv_obj_delete(root_);root_=body_=nullptr;return true;}
#ifndef SETTINGS_DESKTOP_PREVIEW
ESP_UTILS_REGISTER_PLUGIN_WITH_CONSTRUCTOR(systems::base::App,SettingsApp,"Settings",[](){static SettingsApp app;return std::shared_ptr<SettingsApp>(&app,[](SettingsApp *){});})
#endif
}
