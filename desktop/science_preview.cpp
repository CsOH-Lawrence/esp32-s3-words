#include "science_app.hpp"
#include "study_panel.hpp"
#include "cloud_bitmap.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#ifdef _MSC_VER
#include <crtdbg.h>
#endif
using esp_brookesia::apps::ScienceApp;
static std::array<uint8_t,480*480*3> pixels{},draw{};
static uint32_t tick=0;
static lv_point_t pointerPoint{};
static lv_indev_state_t pointerState=LV_INDEV_STATE_RELEASED;
static lv_indev_t *pointer=nullptr;
static void touch(int x,int y,lv_indev_state_t state){
    pointerPoint={x,y};pointerState=state;tick+=20;lv_indev_read(pointer);lv_obj_update_layout(lv_screen_active());
}
static void drag(int x,int y,int dx,int dy){
    touch(x,y,LV_INDEV_STATE_PRESSED);
    touch(x+dx/2,y+dy/2,LV_INDEV_STATE_PRESSED);
    touch(x+dx,y+dy,LV_INDEV_STATE_PRESSED);
    touch(x+dx,y+dy,LV_INDEV_STATE_RELEASED);
}
static void checkTableDragging(ScienceApp &app){
    auto *table=app.previewList();
    for(const auto &delta:std::array<lv_point_t,8>{{{-60,-40},{60,40},{-60,40},{60,-40},{-60,0},{60,0},{0,-40},{0,40}}}){
        lv_obj_scroll_to(table,500,400,LV_ANIM_OFF);
        drag(230,230,delta.x,delta.y);
        assert(!app.previewDetail()); // A drag must never open the element underneath.
        assert(lv_obj_get_scroll_x(table)==500-delta.x);
        assert(lv_obj_get_scroll_y(table)==400-delta.y);
    }
    lv_obj_scroll_to(table,500,400,LV_ANIM_OFF);
    touch(230,230,LV_INDEV_STATE_PRESSED);
    touch(180,200,LV_INDEV_STATE_PRESSED);
    assert(lv_obj_get_scroll_x(table)==550&&lv_obj_get_scroll_y(table)==430);
    touch(250,220,LV_INDEV_STATE_PRESSED); // Change direction without lifting.
    assert(lv_obj_get_scroll_x(table)==480&&lv_obj_get_scroll_y(table)==410);
    touch(250,220,LV_INDEV_STATE_RELEASED);assert(!app.previewDetail());
    lv_obj_scroll_to(table,0,0,LV_ANIM_OFF);
    drag(250,200,60,60); // Empty space is draggable, with no overscroll.
    assert(lv_obj_get_scroll_x(table)==0&&lv_obj_get_scroll_y(table)==0);
    lv_obj_scroll_to(table,100000,100000,LV_ANIM_OFF);
    const int maxX=lv_obj_get_scroll_x(table),maxY=lv_obj_get_scroll_y(table);
    drag(230,230,-70,-60);
    assert(lv_obj_get_scroll_x(table)==maxX&&lv_obj_get_scroll_y(table)==maxY);
    lv_obj_scroll_to(table,0,0,LV_ANIM_OFF);
    drag(50,180,-50,-35); // Drag from the hydrogen tile itself.
    assert(!app.previewDetail());
    assert(lv_obj_get_scroll_x(table)==50&&lv_obj_get_scroll_y(table)==35);
    lv_obj_scroll_to(table,0,0,LV_ANIM_OFF);
    touch(50,180,LV_INDEV_STATE_PRESSED);
    touch(52,182,LV_INDEV_STATE_PRESSED); // Small finger jitter still counts as a tap.
    touch(52,182,LV_INDEV_STATE_RELEASED);
    assert(app.previewDetail());assert(app.back());
    assert(lv_obj_get_scroll_x(table)==0&&lv_obj_get_scroll_y(table)==0);
    std::puts("PASS: real pointer input, eight drag directions, direction changes, boundaries, no accidental taps, normal element tap");
}
static void flush(lv_display_t *d,const lv_area_t *a,uint8_t *p){
    int w=lv_area_get_width(a);for(int y=a->y1;y<=a->y2;++y)std::memcpy(pixels.data()+(y*480+a->x1)*3,p+(y-a->y1)*w*3,w*3);lv_display_flush_ready(d);
}
static void glyphs(lv_obj_t *obj){
    if(lv_obj_has_flag(obj,LV_OBJ_FLAG_HIDDEN))return;
    if(lv_obj_check_type(obj,&lv_label_class)){
        auto *p=reinterpret_cast<const unsigned char *>(lv_label_get_text(obj));const auto *font=lv_obj_get_style_text_font(obj,LV_PART_MAIN);
        while(*p){uint32_t cp=*p++;int n=0;if((cp&0xe0)==0xc0){cp&=31;n=1;}else if((cp&0xf0)==0xe0){cp&=15;n=2;}else if((cp&0xf8)==0xf0){cp&=7;n=3;}while(n--&&*p)cp=(cp<<6)|(*p++&63);
            lv_font_glyph_dsc_t g{};if(cp>31&&!lv_font_get_glyph_dsc(font,&g,cp,0)){std::printf("Missing glyph U+%04X\n",cp);std::exit(1);}}
    }
    for(uint32_t i=0;i<lv_obj_get_child_count(obj);++i)glyphs(lv_obj_get_child(obj,i));
}
static void capture(const char *name){
    tick+=1000;lv_obj_update_layout(lv_screen_active());glyphs(lv_screen_active());lv_refr_now(nullptr);
    FILE *f=std::fopen((std::string(name)+".ppm").c_str(),"wb");assert(f);std::fprintf(f,"P6\n480 480\n255\n");
    for(size_t i=0;i<pixels.size();i+=3){uint8_t rgb[]={pixels[i+2],pixels[i+1],pixels[i]};std::fwrite(rgb,1,3,f);}std::fclose(f);
}
static bool click(lv_obj_t *o,const char *s){
    if(lv_obj_has_flag(o,LV_OBJ_FLAG_HIDDEN))return false;
    if(lv_obj_check_type(o,&lv_button_class)&&lv_obj_get_child_count(o)){
        auto *c=lv_obj_get_child(o,0);if(lv_obj_check_type(c,&lv_label_class)&&std::strcmp(lv_label_get_text(c),s)==0){lv_obj_send_event(o,LV_EVENT_CLICKED,nullptr);return true;}}
    for(uint32_t i=0;i<lv_obj_get_child_count(o);++i)if(click(lv_obj_get_child(o,i),s))return true;return false;
}
static bool contains(lv_obj_t *o,const char *s){
    if(lv_obj_check_type(o,&lv_label_class)&&std::strstr(lv_label_get_text(o),s))return true;
    for(uint32_t i=0;i<lv_obj_get_child_count(o);++i)if(contains(lv_obj_get_child(o,i),s))return true;return false;
}
int main(int argc,char **argv){
    std::setvbuf(stdout,nullptr,_IONBF,0);
#ifdef _MSC_VER
    _set_error_mode(_OUT_TO_STDERR);
#endif
    std::remove(study::book.path);
    study::Clock c;c.reset(1000);c.last=0xffffff00;c.running=true;c.tick(744);assert(c.alarm&&!c.running);
    for(auto &r:study::rules){
        std::string v[4];for(int i=1;i<4&&r.names[i];i++)v[i]="2";
        if(r.id==13&&r.names[1][0]=='n')v[1]="2";
        auto out=study::solve(r,v);assert(out.find(" = ")!=std::string::npos);
        v[0]=out.substr(out.rfind(" = ")+3);
        for(int i=1;i<4&&r.names[i];i++){v[i].clear();auto got=study::solve(r,v);assert(got.find(" = ")!=std::string::npos);assert(std::abs(atof(got.substr(got.rfind(" = ")+3).c_str())-2)<0.00001);v[i]="2";}
    }
    std::puts("Checking indexed library");
    std::array<uint16_t,science::cloudPixels+2> bitmap{};bitmap.front()=bitmap.back()=0xabcd;
    uint64_t fingerprints[4]{};
    for(int k=0;k<4;++k){assert(science::renderCloudBitmap(k,bitmap.data()+1,science::cloudPixels));assert(bitmap.front()==0xabcd&&bitmap.back()==0xabcd);
        for(size_t i=1;i<=science::cloudPixels;++i)fingerprints[k]=fingerprints[k]*131+bitmap[i];
        for(int j=0;j<k;++j)assert(fingerprints[k]!=fingerprints[j]);}
    assert(!science::renderCloudBitmap(-1,bitmap.data(),science::cloudPixels));
    assert(!science::renderCloudBitmap(0,bitmap.data(),science::cloudPixels-1));
    assert(std::strcmp(science::elements[117].name,"鿫")==0);
    assert(argc==2||argc==4);science::Store store;std::vector<std::string> fields;
    for(int i=0;i<science::formulaCount()+118;++i){assert(store.read(i,fields));assert(fields.size()==(i<science::formulaCount()?3u:5u));}
    assert(!store.read(-1,fields));assert(!store.read(10000,fields));
    store.setExternalFile(argv[1]);assert(store.read(0,fields)&&store.usedExternal());
    store.setExternalFile("missing-science-database.sci");assert(store.read(0,fields)&&!store.usedExternal());
    {std::ofstream f("corrupt-science.sci",std::ios::binary);f<<"SCI1bad";}
    store.setExternalFile("corrupt-science.sci");assert(store.read(0,fields)&&!store.usedExternal());std::remove("corrupt-science.sci");
    if(argc==4){
        store.setExternalFile(argv[2]);assert(store.read(0,fields)&&!store.usedExternal());
        store.setExternalFile(argv[3]);assert(store.read(science::formulaCount(),fields)&&!store.usedExternal());
        std::puts("PASS: excess SCI2 fields and pagination items rejected; embedded fallback readable");
    }
    lv_init();lv_tick_set_cb([](){return tick;});auto *d=lv_display_create(480,480);lv_display_set_color_format(d,LV_COLOR_FORMAT_RGB888);
    lv_display_set_buffers(d,draw.data(),nullptr,draw.size(),LV_DISPLAY_RENDER_MODE_FULL);lv_display_set_flush_cb(d,flush);
    pointer=lv_indev_create();lv_indev_set_type(pointer,LV_INDEV_TYPE_POINTER);lv_indev_set_display(pointer,d);
    lv_indev_set_read_cb(pointer,[](lv_indev_t *,lv_indev_data_t *data){data->point=pointerPoint;data->state=pointerState;});
    std::puts("Checking physics UI");
    auto *screen=lv_screen_active();ScienceApp physics(ScienceApp::Physics,"Physics");assert(physics.run());capture("science-physics-list");
    for(int i=0;i<science::formulaCount();++i){physics.previewOpen(i);glyphs(screen);assert(lv_obj_get_scroll_bottom(physics.previewDetail())>0);assert(physics.back());}
    assert(click(screen,"电学"));assert(click(screen,"欧姆定律"));assert(contains(screen,"I = U / R"));capture("science-physics-formula");
    assert(click(screen,"代入计算  U V / I A"));assert(click(screen,"1"));assert(click(screen,"2"));assert(click(screen,"R ohm"));assert(click(screen,"6"));assert(click(screen,"计算"));assert(contains(screen,"I A = 2"));glyphs(screen);capture("study-ohm");physics.back();
    lv_obj_scroll_to_y(physics.previewDetail(),190,LV_ANIM_OFF);capture("science-physics-variables");physics.back();assert(click(screen,"计时"));assert(click(screen,"秒表"));assert(click(screen,"开始"));assert(study::clock.running);assert(click(screen,"暂停"));glyphs(screen);capture("study-clock");physics.back();physics.close();assert(lv_obj_get_child_count(screen)==0);
    std::puts("Checking chemistry UI");
    ScienceApp chemistry(ScienceApp::Chemistry,"Chemistry");assert(chemistry.run());capture("science-table-left");
    assert(click(screen,"练习"));assert(click(screen,"溶解性速查"));assert(click(screen,"Ca2+"));
    glyphs(screen);capture("study-salts");assert(contains(screen,"CaSO4"));
    chemistry.back();chemistry.back();assert(click(screen,"元素符号"));
    auto &panel=study::chemPanel;glyphs(screen);capture("study-quiz");
    panel.keys(2);panel.submit((panel.correct+1)%4);assert(contains(screen,"已收录错题"));
    assert(click(screen,"查看对应元素"));assert(chemistry.previewDetail());chemistry.back();
    assert(click(screen,"下一题"));chemistry.back();assert(click(screen,"英语与化学错题本"));
    assert(click(screen,"复习今日错题"));panel.selected=panel.correct;panel.keys(4);assert(contains(screen,"回答正确"));
    chemistry.back();chemistry.back();chemistry.back();
    study::Notebook replay;replay.load();assert(replay.items.size()==1&&replay.items[0].due==101);std::remove(study::book.path);
    checkTableDragging(chemistry);
    assert(click(screen,"右端"));capture("science-table-right");assert(lv_obj_get_scroll_x(chemistry.previewList())>0);
    assert(click(screen,"Cl"));assert(contains(screen,"35.45"));capture("science-chlorine");
    auto *detail=chemistry.previewDetail();auto *cloud=lv_obj_get_child(detail,3);lv_obj_scroll_to_y(detail,lv_obj_get_y(cloud),LV_ANIM_OFF);capture("science-electron-cloud");
    assert(chemistry.previewCloudBytes()==80000);const unsigned builds=chemistry.previewCloudBuilds();
    for(int frame=0;frame<60;++frame){tick+=16;lv_obj_scroll_by(detail,0,frame%2?1:-1,LV_ANIM_OFF);lv_obj_invalidate(detail);lv_refr_now(nullptr);}
    assert(chemistry.previewCloudBuilds()==builds); // redraw/scroll must never regenerate the bitmap
    assert(click(screen,"s"));capture("science-electron-cloud-s");assert(click(screen,"p"));
    lv_obj_scroll_to_y(detail,lv_obj_get_y(lv_obj_get_child(detail,5)),LV_ANIM_OFF);capture("science-reactions");assert(chemistry.back());assert(lv_obj_get_scroll_x(chemistry.previewList())>0);
    assert(click(screen,"镧锕系"));capture("science-table-f-block");
    unsigned pageChecks=0;
    for(int i=0;i<118;++i){
        chemistry.previewOpen(i);glyphs(screen);lv_obj_update_layout(chemistry.previewDetail());assert(lv_obj_get_scroll_bottom(chemistry.previewDetail())>0);
        const unsigned cached=chemistry.previewCloudBuilds();
        for(int section=0;section<2;++section){
            const int count=chemistry.previewSectionPages(section);
            auto *card=lv_obj_get_child(chemistry.previewDetail(),4+section);
            if(count==1)continue;
            for(int page=1;page<count;++page){
                assert(click(card,"下一页"));assert(chemistry.previewSectionPage(section)==page);glyphs(card);++pageChecks;
            }
            assert(click(card,"下一页"));assert(chemistry.previewSectionPage(section)==count-1);
            for(int page=count-2;page>=0;--page){assert(click(card,"上一页"));assert(chemistry.previewSectionPage(section)==page);}
            assert(click(card,"上一页"));assert(chemistry.previewSectionPage(section)==0);
        }
        assert(chemistry.previewCloudBuilds()==cached);
        assert(chemistry.back());assert(chemistry.previewCloudBytes()==0);
    }
    chemistry.previewOpen(19);detail=chemistry.previewDetail();
    lv_obj_scroll_to_y(detail,lv_obj_get_y(lv_obj_get_child(detail,4)),LV_ANIM_OFF);capture("science-solubility-calcium");
    lv_obj_scroll_to_y(detail,lv_obj_get_y(lv_obj_get_child(detail,5)),LV_ANIM_OFF);capture("science-secondary-reactions");
    chemistry.back();
    std::printf("PASS: %u additional chemistry pages, all entry glyphs, page limits, no cloud regeneration on paging\n",pageChecks);
    chemistry.previewOpen(91);
    for(int cycle=0;cycle<5;++cycle)for(const char *orbital:{"s","p","d","f"}){assert(click(screen,orbital));lv_refr_now(nullptr);assert(chemistry.previewCloudBytes()==80000);}
    chemistry.back();assert(chemistry.previewCloudBytes()==0);
    chemistry.previewOpen(117);capture("science-oganesson");chemistry.back();chemistry.close();assert(lv_obj_get_child_count(screen)==0);
    std::puts("PASS: 154 records; all detail glyphs; table/navigation; 60 redraws without regeneration; 20 orbital switches; bitmap bounds and 118 buffer-release checks");
}
