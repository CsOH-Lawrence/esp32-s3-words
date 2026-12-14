// Native render of the production AppLauncher + AppLauncherIcon widgets.
// Icon artwork is a simple color/number placeholder; layout is production code.
#include "systems/phone/stylesheets/480_480/dark/app_launcher_data.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <set>
using namespace esp_brookesia;
static std::array<uint8_t,480*480*3> pixels{},draw{};
static void flush(lv_display_t *display,const lv_area_t *a,uint8_t *p){
    int w=lv_area_get_width(a);
    for(int y=a->y1;y<=a->y2;++y) std::memcpy(pixels.data()+(y*480+a->x1)*3,p+(y-a->y1)*w*3,w*3);
    lv_display_flush_ready(display);
}
static void findImages(lv_obj_t *obj,std::vector<lv_obj_t *> &out){
    if(lv_obj_check_type(obj,&lv_image_class))out.push_back(obj);
    for(uint32_t i=0;i<lv_obj_get_child_count(obj);++i)findImages(lv_obj_get_child(obj,i),out);
}
int main(){
    std::setvbuf(stdout,nullptr,_IONBF,0);
    lv_init();lv_tick_set_cb([]()->uint32_t{return 1000;});
    auto *display=lv_display_create(480,480);lv_display_set_color_format(display,LV_COLOR_FORMAT_RGB888);
    lv_display_set_buffers(display,draw.data(),nullptr,draw.size(),LV_DISPLAY_RENDER_MODE_FULL);lv_display_set_flush_cb(display,flush);
    auto *screen=lv_screen_active();lv_obj_set_style_bg_color(screen,lv_color_hex(0x17222e),0);
    auto *clock=lv_label_create(screen);lv_label_set_text(clock,"12:34");lv_obj_set_style_text_color(clock,lv_color_white(),0);lv_obj_set_pos(clock,26,9);
    auto *status=lv_label_create(screen);lv_label_set_text(status,LV_SYMBOL_WIFI "   " LV_SYMBOL_BATTERY_FULL);lv_obj_set_style_text_color(status,lv_color_white(),0);lv_obj_align(status,LV_ALIGN_TOP_RIGHT,-26,9);
    auto data=systems::phone::STYLESHEET_480_480_DARK_APP_LAUNCHER_DATA;
    // Same fixed status bar subtraction as Display::calibrateData.
    data.main.y_start=40;data.main.size=gui::StyleSize::RECT(480,440);
    systems::base::Context context;
    assert(systems::phone::AppLauncher::calibrateData(gui::StyleSize::RECT(480,480),context.getDisplay(),data));
    systems::phone::AppLauncher launcher(context,data);assert(launcher.begin(screen));
    const char *names[]={"Squareline","Calculator","Equations","Graph","Physics","Chemistry","Words","Blocks","Settings"};
    constexpr uint32_t colors[]={0x3f6fbb,0x2371b1,0x5c60af,0x12957e,0x2167ad,0x087c75,0x397bd1,0xce762c,0x687a8e};
    std::array<std::array<uint16_t,112*112>,9> art{};std::array<lv_image_dsc_t,9> icons{};
    for(int i=0;i<9;++i){
        for(int y=0;y<112;++y)for(int x=0;x<112;++x){
            const bool mark=(x>34&&x<78&&y>34&&y<78&&(x<42||x>69||y<42||y>69))||((i%3+1)*10+20<x&&x<(i%3+1)*10+25&&y>49&&y<63);
            uint32_t c=mark?0xffffff:colors[i];art[i][y*112+x]=uint16_t(((c>>19)<<11)|(((c>>10)&63)<<5)|((c>>3)&31));
        }
        auto &d=icons[i];d.header.magic=LV_IMAGE_HEADER_MAGIC;d.header.cf=LV_COLOR_FORMAT_RGB565;d.header.w=d.header.h=112;d.header.stride=224;d.data_size=112*112*2;d.data=reinterpret_cast<const uint8_t *>(art[i].data());
        systems::phone::AppLauncherIcon::Info info{names[i],gui::StyleImage::IMAGE(&d),i+3};assert(launcher.addIcon(0,info));
    }
    assert(launcher.checkTableFull(0));assert(launcher.getActiveScreenIndex()==0);
    lv_obj_update_layout(screen);std::vector<lv_obj_t *> images;findImages(screen,images);assert(images.size()==9);
    std::set<int> rows,columns;
    for(size_t i=0;i<images.size();++i){
        lv_area_t a{};lv_obj_get_coords(images[i],&a);rows.insert(a.y1);columns.insert(a.x1);
        assert(lv_area_get_width(&a)==106&&lv_area_get_height(&a)==106);
        assert(a.x1>=24&&a.x2<456&&a.y1>=40&&a.y2<440);
        auto *tile=lv_obj_get_parent(lv_obj_get_parent(images[i]));
        auto *label=lv_obj_get_child(tile,1);assert(lv_obj_check_type(label,&lv_label_class));
        lv_area_t text{};lv_obj_get_coords(label,&text);
        assert(text.x1>=0&&text.x2<480&&text.y1>a.y2&&text.y2<464);
        assert(lv_area_get_height(&text)<=24); // every app name stays on one line
        for(int offset:{12,53,93}){
            lv_point_t point{a.x1+offset,a.y1+offset};
            assert(lv_indev_search_obj(screen,&point)==images[i]);
        }
        lv_obj_send_event(images[i],LV_EVENT_PRESSED,nullptr);lv_obj_send_event(images[i],LV_EVENT_RELEASED,nullptr);lv_obj_send_event(images[i],LV_EVENT_CLICKED,nullptr);
        assert(context.launches.back()==int(i)+3);
    }
    assert(rows.size()==3&&columns.size()==3&&context.launches.size()==9);
    lv_refr_now(display);FILE *f=std::fopen("launcher-3x3.ppm","wb");assert(f);std::fprintf(f,"P6\n480 480\n255\n");
    for(size_t i=0;i<pixels.size();i+=3){uint8_t rgb[]={pixels[i+2],pixels[i+1],pixels[i]};std::fwrite(rgb,1,3,f);}std::fclose(f);
    // A future tenth app gets a second page without truncating the first nine.
    systems::phone::AppLauncherIcon::Info extra{"More",gui::StyleImage::IMAGE(&icons[0]),12};
    assert(launcher.addIcon(0,extra));assert(launcher.scrollToRightPage());
    assert(launcher.getActiveScreenIndex()==1);assert(launcher.scrollToLeftPage());
    assert(launcher.getActiveScreenIndex()==0);
    assert(launcher.del());
    std::puts("PASS: production launcher 3x3, all 9 icons/labels visible, 106px image bounds, all 9 launch callbacks, tenth-app paging");
}
