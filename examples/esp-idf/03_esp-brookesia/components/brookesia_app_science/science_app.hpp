#pragma once
#include "lvgl.h"
#include "science_store.hpp"
#ifdef SCIENCE_DESKTOP_PREVIEW
#include "math_app.hpp"
#else
#include "systems/phone/esp_brookesia_phone_app.hpp"
#endif
namespace esp_brookesia::apps {
class ScienceApp:public systems::phone::App {
public:
    enum Kind {Physics,Chemistry};
    ScienceApp(Kind,const char *);
    bool init() override {return true;}
    bool run() override;
    bool back() override;
    bool close() override;
    bool pause() override {return true;}
    bool resume() override {return true;}
#ifdef SCIENCE_DESKTOP_PREVIEW
    void previewOpen(int id){open(id);}
    lv_obj_t *previewList() const{return list_;}
    lv_obj_t *previewDetail() const{return detail_;}
    void previewCategory(int i){category(i);}
    size_t previewCloudBytes() const{return cloudPixels_?200*200*2:0;}
    unsigned previewCloudBuilds() const{return cloudBuilds_;}
    int previewSectionPages(int section) const{return sectionPages(section);}
    int previewSectionPage(int section) const{return sectionPage_[section];}
#endif
private:
    struct Binding {ScienceApp *app;int action,id;};
    Kind kind_;science::Store store_;
    lv_obj_t *root_=nullptr,*list_=nullptr,*detail_=nullptr,*title_=nullptr,*tabs_=nullptr,*footer_=nullptr,*cloud_=nullptr,*cloudCaption_=nullptr;
    lv_font_t font_{};
    lv_obj_t *cloudButtons_[4]{};
    uint16_t *cloudPixels_=nullptr;
    lv_image_dsc_t cloudImage_{};
    unsigned cloudBuilds_=0;
    lv_point_t tablePress_{},tableLast_{};
    bool tablePressed_=false,tableDragged_=false;
    std::vector<std::string> sectionItems_[2];
    lv_obj_t *sectionCard_[2]{},*sectionBody_[2]{},*sectionCounter_[2]{},*sectionPrev_[2]{},*sectionNext_[2]{};
    int sectionPage_[2]{};
    int selected_=-1,orbital_=0,category_=-1;
    lv_obj_t *box(lv_obj_t *,int,int,int,int,uint32_t);
    lv_obj_t *text(lv_obj_t *,const std::string &,int,int,int,const lv_font_t *,uint32_t=0x16283c);
    lv_obj_t *button(lv_obj_t *,const std::string &,int,int,int,int,int,int,uint32_t=0xffffff);
    void category(int);
    void open(int);
    void card(const char *,const std::string &);
    void cloudCard(int);
    void pagedCard(const char *,const std::string &,int);
    void updateSection(int,bool);
    int sectionPages(int section) const;
    void clearSections();
    static void event(lv_event_t *);
    void attachTableDrag(lv_obj_t *);
    static void tableDrag(lv_event_t *);
    void updateCloud();
    void releaseCloud();
};
}
