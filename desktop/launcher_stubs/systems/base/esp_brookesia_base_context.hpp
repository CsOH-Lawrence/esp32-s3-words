#pragma once
#include <map>
#include <vector>
#include "lvgl/esp_brookesia_lv_helper.hpp"
extern "C" { LV_FONT_DECLARE(esp_brookesia_font_maison_neue_book_20); }
namespace esp_brookesia::systems::base {
// Hardware/core event bridge for the native preview. Launcher widgets, layout,
// icon scaling and input handlers are the production implementation.
class Display {
    lv_style_t style_{};
public:
    Display() {
        lv_style_init(&style_);
        lv_style_set_pad_all(&style_,0);
        lv_style_set_border_width(&style_,0);
        lv_style_set_radius(&style_,0);
        lv_style_set_bg_opa(&style_,LV_OPA_TRANSP);
        lv_style_set_shadow_width(&style_,0);
    }
    lv_style_t *getCoreContainerStyle() {return &style_;}
    bool calibrateCoreObjectSize(const gui::StyleSize &p,gui::StyleSize &s) const {
        if(s.flags.enable_width_percent) s.width=p.width*s.width_percent/100;
        if(s.flags.enable_height_percent) s.height=p.height*s.height_percent/100;
        if(s.flags.enable_square) s.height=s.width;
        return s.width>0&&s.height>0;
    }
    bool calibrateCoreFont(const void *,gui::StyleFont &f) const {
        f.font_resource=&esp_brookesia_font_maison_neue_book_20;return true;
    }
};
class Context {
    Display display_;
public:
    enum class AppEventType {START};
    struct AppEventData {AppEventType type;int id;};
    std::vector<int> launches;
    Display &getDisplay(){return display_;}
    bool registerDateUpdateEventCallback(lv_event_cb_t,void *){return true;}
    bool unregisterDateUpdateEventCallback(lv_event_cb_t,void *){return true;}
    bool checkCoreInitialized() const{return true;}
    bool sendAppEvent(AppEventData *event){launches.push_back(event->id);return true;}
};
}
