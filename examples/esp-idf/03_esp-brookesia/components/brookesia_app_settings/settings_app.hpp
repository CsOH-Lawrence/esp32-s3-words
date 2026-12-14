#pragma once
#include "lvgl.h"
#include "settings_backend.hpp"
#ifdef SETTINGS_DESKTOP_PREVIEW
#include "math_app.hpp"
#else
#include "systems/phone/esp_brookesia_phone_app.hpp"
#endif
namespace esp_brookesia::apps {
class SettingsApp final: public systems::phone::App {
public:
    SettingsApp();
    bool init() override;
    bool run() override;
    bool back() override;
    bool close() override;
    bool pause() override {return true;}
    bool resume() override {refresh();return true;}
#ifdef SETTINGS_DESKTOP_PREVIEW
    void previewTick(){refresh();}
#endif
private:
    enum Page {Home,Wifi,Password};
    enum Action {Back=1,WifiPage,Scan,Disconnect,SelectNetwork,Connect};
    struct Binding {SettingsApp *app; int action,index;};
    Page page_=Home;
    lv_obj_t *root_=nullptr,*body_=nullptr,*title_=nullptr,*status_=nullptr;
    lv_obj_t *brightnessValue_=nullptr,*volumeValue_=nullptr,*wifiState_=nullptr;
    lv_obj_t *wifiSwitch_=nullptr,*autoSwitch_=nullptr,*scan_=nullptr,*disconnect_=nullptr,*networkList_=nullptr,*password_=nullptr,*connect_=nullptr;
    lv_timer_t *timer_=nullptr;
    device_settings::Result networks_{};
    device_settings::Network selected_{};
    bool refreshControls_=false;
    const char *notice_="";
    lv_obj_t *box(lv_obj_t *,int,int,int,int,uint32_t);
    lv_obj_t *label(lv_obj_t *,const char *,int,int,int,const lv_font_t *,uint32_t);
    lv_obj_t *button(lv_obj_t *,const char *,int,int,int,int,int,int=0);
    void show(Page);
    void home();
    void wifi();
    void password();
    void listNetworks();
    void refresh();
    void action(int,int);
    static void event(lv_event_t *);
};
}
