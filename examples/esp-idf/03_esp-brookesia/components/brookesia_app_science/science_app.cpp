#include "science_app.hpp"
#include "cloud_bitmap.hpp"
#include "study_panel.hpp"
#include "src/misc/cache/instance/lv_image_cache.h"
#include "src/misc/cache/instance/lv_image_header_cache.h"
#include <cmath>
#include <cstdlib>
#include <memory>
#include <cstdio>
#ifndef SCIENCE_DESKTOP_PREVIEW
#include "esp_brookesia.hpp"
#include "esp_heap_caps.h"
#include "device_resources.hpp"
#endif
extern "C" {LV_FONT_DECLARE(font_cn_28);LV_FONT_DECLARE(font_science_extra_28);}
namespace {
constexpr uint32_t Bg=0xf2f5f8,Ink=0x16283c,Blue=0x2167ad,Teal=0x087c75,Muted=0x52677b;
const char *cats[]={"运动与物质","力与压强","浮力与机械","功与能","热学","电学","光与声"};
const lv_image_dsc_t *icon(int kind){
    static lv_image_dsc_t images[2]{};if(images[kind].data)return &images[kind];
#ifdef SCIENCE_DESKTOP_PREVIEW
    auto *p=static_cast<uint16_t *>(std::malloc(112*112*2));
#else
    auto *p=static_cast<uint16_t *>(heap_caps_malloc(112*112*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
#endif
    if(!p)return nullptr;
    for(int y=0;y<112;++y)for(int x=0;x<112;++x){
        double dx=x-56,dy=y-56;
        bool mark=kind==0?((x>30&&x<82&&y>24&&y<89&&(std::abs(dy*.7-dx)<4||std::abs(dy*.7+dx)<4))||(x>30&&x<82&&y>64&&y<70)):
            (std::abs(dx*dx/1600+dy*dy/400-1)<.14||std::abs(dx*dx/400+dy*dy/1600-1)<.14||dx*dx+dy*dy<40);
        uint32_t c=mark?0xffffff:(kind==0?Blue:Teal);p[y*112+x]=static_cast<uint16_t>(((c>>19)<<11)|(((c>>10)&63)<<5)|((c>>3)&31));
    }
    auto &im=images[kind];im.header.magic=LV_IMAGE_HEADER_MAGIC;im.header.cf=LV_COLOR_FORMAT_RGB565;
    im.header.w=112;im.header.h=112;im.header.stride=224;im.data_size=112*112*2;im.data=reinterpret_cast<uint8_t *>(p);return &im;
}
}
namespace esp_brookesia::apps {
ScienceApp::ScienceApp(Kind k,const char *name):App(name,icon(k),true,false,false),kind_(k){font_=font_cn_28;font_.fallback=&font_science_extra_28;}
lv_obj_t *ScienceApp::box(lv_obj_t *parent,int x,int y,int w,int h,uint32_t c){
    auto *o=lv_obj_create(parent);lv_obj_remove_style_all(o);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);
    lv_obj_set_style_bg_color(o,lv_color_hex(c),0);lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);lv_obj_set_style_radius(o,14,0);
    lv_obj_remove_flag(o,LV_OBJ_FLAG_SCROLLABLE);return o;
}
lv_obj_t *ScienceApp::text(lv_obj_t *p,const std::string &s,int x,int y,int w,const lv_font_t *f,uint32_t c){
    auto *o=lv_label_create(p);lv_label_set_text(o,s.c_str());lv_obj_set_pos(o,x,y);lv_obj_set_width(o,w);
    lv_label_set_long_mode(o,LV_LABEL_LONG_WRAP);lv_obj_set_style_text_font(o,f,0);lv_obj_set_style_text_color(o,lv_color_hex(c),0);lv_obj_set_style_text_line_space(o,7,0);return o;
}
lv_obj_t *ScienceApp::button(lv_obj_t *p,const std::string &s,int x,int y,int w,int h,int a,int id,uint32_t color){
    auto *o=lv_button_create(p);lv_obj_remove_style_all(o);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);
    lv_obj_set_style_bg_color(o,lv_color_hex(color),0);lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);lv_obj_set_style_radius(o,12,0);
    lv_obj_set_style_bg_color(o,lv_color_hex(0xcddfe9),LV_STATE_PRESSED);
    auto *label=text(o,s,8,0,w-16,&font_);lv_obj_set_style_text_align(label,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(label);
    auto *b=new Binding{this,a,id};lv_obj_add_event_cb(o,event,LV_EVENT_CLICKED,b);
    lv_obj_add_event_cb(o,[](lv_event_t *e){delete static_cast<Binding *>(lv_event_get_user_data(e));},LV_EVENT_DELETE,b);
    return o;
}
bool ScienceApp::run(){
    if(root_)return true;
#ifndef SCIENCE_DESKTOP_PREVIEW
    store_.setExternalFile(device_resources::path(device_resources::Science));
#endif
    root_=box(lv_screen_active(),0,0,480,480,Bg);
    title_=text(root_,kind_==Physics?"物理公式":"元素周期表",18,15,330,&font_);
    button(root_,"返回",364,8,100,44,0,0,0xe3edf5);
    auto *tools=button(root_,kind_==Physics?"计时":"练习",240,8,112,44,8,0,0xc1f1df);
    lv_obj_set_user_data(root_,tools);
    if(kind_==Physics){
        tabs_=box(root_,16,64,448,52,Bg);lv_obj_add_flag(tabs_,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_scroll_dir(tabs_,LV_DIR_HOR);
        button(tabs_,"全部",0,0,92,46,2,-1,0xe3edf5);int x=102;
        for(int i=0;i<7;++i){int w=static_cast<int>(std::string(cats[i]).size()/3)*28+28;button(tabs_,cats[i],x,0,w,46,2,i,0xe3edf5);x+=w+10;}
        list_=box(root_,16,128,448,334,Bg);lv_obj_add_flag(list_,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_scroll_dir(list_,LV_DIR_VER);category(-1);
    }else{
        text(root_,"任意方向拖动；点元素查看",18,65,448,&font_,Muted);
        list_=box(root_,16,108,448,298,0xe5edf2);lv_obj_set_style_radius(list_,0,0);
        // LVGL's pointer scrolling locks to one axis. This viewport handles
        // both deltas itself while retaining bounded programmatic scrolling.
        lv_obj_add_flag(list_,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_scroll_dir(list_,LV_DIR_NONE);
        lv_obj_remove_flag(list_,LV_OBJ_FLAG_SCROLL_CHAIN_HOR);lv_obj_remove_flag(list_,LV_OBJ_FLAG_SCROLL_CHAIN_VER);
        attachTableDrag(list_);
        for(int g=0;g<18;++g)text(list_,std::to_string(g+1),g*84+22,4,50,&lv_font_montserrat_20,Muted);
        for(int i=0;i<118;++i){const auto &e=science::elements[i];
            uint32_t color=e.col==17?0xe6dff5:e.col==0?0xf9e2d4:e.row>=8?0xf4e1eb:e.col>=12?0xd8eee6:0xdde9f5;
            auto *b=button(list_,e.symbol,e.col*84,e.row*106+30,78,98,1,i,color);
            attachTableDrag(b);
            auto *symbol=lv_obj_get_child(b,0);lv_obj_set_style_text_font(symbol,&lv_font_montserrat_28,0);lv_obj_align(symbol,LV_ALIGN_TOP_MID,0,30);
            text(b,std::to_string(i+1),7,5,64,&lv_font_montserrat_20,Muted);
            auto *n=text(b,e.name,3,65,72,&font_);lv_obj_set_style_text_align(n,LV_TEXT_ALIGN_CENTER,0);
        }
        attachTableDrag(button(list_,"57-71",2*84,5*106+30,78,98,4,0,0xf4e1eb));
        attachTableDrag(button(list_,"89-103",2*84,6*106+30,78,98,4,0,0xf4e1eb));
        footer_=box(root_,16,420,448,48,Bg);
        button(footer_,"左端",0,0,138,48,3,0,0xe3edf5);button(footer_,"右端",150,0,138,48,3,1,0xe3edf5);button(footer_,"镧锕系",300,0,148,48,4,0,0xe3edf5);
    }
    return true;
}
void ScienceApp::attachTableDrag(lv_obj_t *obj){
    lv_obj_add_flag(obj,LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_remove_flag(obj,LV_OBJ_FLAG_SCROLL_ON_FOCUS);lv_obj_remove_flag(obj,LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(obj,tableDrag,LV_EVENT_ALL,this);
}
void ScienceApp::tableDrag(lv_event_t *e){
    auto *a=static_cast<ScienceApp *>(lv_event_get_user_data(e));
    const auto code=lv_event_get_code(e);
    if(code!=LV_EVENT_PRESSED&&code!=LV_EVENT_PRESSING&&code!=LV_EVENT_RELEASED&&code!=LV_EVENT_PRESS_LOST)return;
    if(!a->list_||a->detail_)return;
    if(code==LV_EVENT_PRESS_LOST){a->tablePressed_=false;a->tableDragged_=true;return;}
    auto *input=lv_event_get_indev(e);
    if(!input||lv_indev_get_type(input)!=LV_INDEV_TYPE_POINTER)return;
    lv_point_t point;lv_indev_get_point(input,&point);
    if(code==LV_EVENT_PRESSED){
        a->tablePress_=a->tableLast_=point;a->tablePressed_=true;a->tableDragged_=false;
        return;
    }
    if(!a->tablePressed_)return;
    const int dx=point.x-a->tablePress_.x,dy=point.y-a->tablePress_.y;
    if(!a->tableDragged_&&dx*dx+dy*dy>=8*8)a->tableDragged_=true;
    if(a->tableDragged_){
        lv_obj_scroll_by_bounded(a->list_,point.x-a->tableLast_.x,point.y-a->tableLast_.y,LV_ANIM_OFF);
        a->tableLast_=point;
        lv_obj_remove_state(static_cast<lv_obj_t *>(lv_event_get_current_target(e)),LV_STATE_PRESSED);
    }
    // Keep the drag marker through CLICKED, which LVGL emits after RELEASED.
    if(code==LV_EVENT_RELEASED)a->tablePressed_=false;
}
void ScienceApp::category(int index){
    category_=index;lv_obj_clean(list_);int y=0;
    for(int i=0;i<8;++i){auto *b=lv_obj_get_child(tabs_,i);bool selected=i==index+1;lv_obj_set_style_bg_color(b,lv_color_hex(selected?Blue:0xe3edf5),0);lv_obj_set_style_text_color(lv_obj_get_child(b,0),lv_color_hex(selected?0xffffff:Ink),0);}
    for(int i=0;i<science::formulaCount();++i){auto &f=science::formulas[i];
        if(index>=0&&std::string(f.category)!=cats[index])continue;
        auto *b=button(list_,f.title,0,y,440,104,1,i);
        auto *t=lv_obj_get_child(b,0);lv_obj_align(t,LV_ALIGN_TOP_LEFT,16,10);lv_obj_set_style_text_align(t,LV_TEXT_ALIGN_LEFT,0);
        auto *eq=text(b,f.formula,16,52,402,&font_,Blue);lv_obj_set_height(eq,38);lv_label_set_long_mode(eq,LV_LABEL_LONG_DOT);y+=116;
    }
    lv_obj_scroll_to_y(list_,0,LV_ANIM_OFF);
}
void ScienceApp::card(const char *heading,const std::string &body){
    auto *c=box(detail_,0,0,432,LV_SIZE_CONTENT,0xffffff);lv_obj_set_style_pad_all(c,16,0);lv_obj_set_flex_flow(c,LV_FLEX_FLOW_COLUMN);lv_obj_set_style_pad_row(c,12,0);
    text(c,heading,0,0,400,&font_,kind_==Physics?Blue:Teal);text(c,body,0,0,400,&font_);
}
int ScienceApp::sectionPages(int section) const{
    const size_t perPage=section==0?4:3;
    return static_cast<int>(std::max(size_t(1),(sectionItems_[section].size()+perPage-1)/perPage));
}
void ScienceApp::clearSections(){
    for(int section=0;section<2;++section){
        std::vector<std::string>().swap(sectionItems_[section]);sectionPage_[section]=0;
        sectionCard_[section]=sectionBody_[section]=sectionCounter_[section]=sectionPrev_[section]=sectionNext_[section]=nullptr;
    }
}
void ScienceApp::pagedCard(const char *heading,const std::string &record,int section){
    auto *c=box(detail_,0,0,432,LV_SIZE_CONTENT,0xffffff);lv_obj_set_style_pad_all(c,16,0);
    lv_obj_set_flex_flow(c,LV_FLEX_FLOW_COLUMN);lv_obj_set_style_pad_row(c,12,0);sectionCard_[section]=c;
    text(c,heading,0,0,400,&font_,Teal);
    const auto first=record.find('\x1e');
    if(first==std::string::npos)sectionItems_[section].push_back(record);
    else{
        text(c,record.substr(0,first),0,0,400,&font_,Muted);
        size_t pos=first+1;
        while(pos<record.size()){
            const auto end=record.find('\x1e',pos);
            sectionItems_[section].push_back(record.substr(pos,end==std::string::npos?end:end-pos));
            if(end==std::string::npos)break;
            pos=end+1;
        }
    }
    sectionBody_[section]=text(c,"",0,0,400,&font_);
    auto *nav=box(c,0,0,400,48,0xffffff);
    sectionPrev_[section]=button(nav,"上一页",0,0,130,48,6,section,0xe3edf5);
    sectionCounter_[section]=text(nav,"",136,10,124,&lv_font_montserrat_20,Muted);
    lv_obj_set_style_text_align(sectionCounter_[section],LV_TEXT_ALIGN_CENTER,0);
    sectionNext_[section]=button(nav,"下一页",270,0,130,48,7,section,0xe3edf5);
    lv_obj_set_style_opa(sectionPrev_[section],LV_OPA_40,LV_STATE_DISABLED);
    lv_obj_set_style_opa(sectionNext_[section],LV_OPA_40,LV_STATE_DISABLED);
    if(sectionPages(section)==1)lv_obj_add_flag(nav,LV_OBJ_FLAG_HIDDEN);
    updateSection(section,false);
}
void ScienceApp::updateSection(int section,bool scroll){
    const size_t perPage=section==0?4:3;
    std::string body;
    const size_t start=sectionPage_[section]*perPage;
    for(size_t i=start;i<sectionItems_[section].size()&&i<start+perPage;++i){
        if(!body.empty())body+="\n\n";
        body+=sectionItems_[section][i];
    }
    lv_label_set_text(sectionBody_[section],body.c_str());
    lv_label_set_text_fmt(sectionCounter_[section],"%d / %d",sectionPage_[section]+1,sectionPages(section));
    auto state=[](lv_obj_t *obj,bool disabled){if(disabled)lv_obj_add_state(obj,LV_STATE_DISABLED);else lv_obj_remove_state(obj,LV_STATE_DISABLED);};
    state(sectionPrev_[section],sectionPage_[section]==0);
    state(sectionNext_[section],sectionPage_[section]+1==sectionPages(section));
    if(scroll){lv_obj_update_layout(detail_);lv_obj_scroll_to_y(detail_,lv_obj_get_y(sectionCard_[section]),LV_ANIM_OFF);}
}
void ScienceApp::open(int id){
    if(id<0||id>=(kind_==Physics?science::formulaCount():118))return;
    std::vector<std::string> fields;
    bool ok=store_.read(kind_==Physics?id:science::formulaCount()+id,fields);
    if(detail_)lv_obj_delete(detail_);
    clearSections();
    releaseCloud();
    lv_obj_add_flag(static_cast<lv_obj_t*>(lv_obj_get_user_data(root_)),LV_OBJ_FLAG_HIDDEN);
    selected_=id;lv_obj_add_flag(list_,LV_OBJ_FLAG_HIDDEN);if(tabs_)lv_obj_add_flag(tabs_,LV_OBJ_FLAG_HIDDEN);if(footer_)lv_obj_add_flag(footer_,LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(title_,kind_==Physics?science::formulas[id].title:(std::string(science::elements[id].name)+"  "+science::elements[id].symbol).c_str());
    detail_=box(root_,16,64,448,400,Bg);lv_obj_add_flag(detail_,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_scroll_dir(detail_,LV_DIR_VER);
    lv_obj_set_flex_flow(detail_,LV_FLEX_FLOW_COLUMN);lv_obj_set_style_pad_row(detail_,12,0);lv_obj_set_style_pad_bottom(detail_,12,0);
    if(!ok){card("未能读取资料","内置资料暂不可用");return;}
    if(kind_==Physics){card("公式",science::formulas[id].formula);int count=0;
    for(auto &r:study::rules)if(r.id==id){
        std::string name="代入计算  ";name+=r.names[0];name+=" / ";name+=r.names[1];
        button(detail_,name,0,0,430,64,9,int(&r-study::rules),0xc1f1df);++count;
    }
    (void)count;card("符号与单位",fields[0]);card("适用条件",fields[1]);card("例题",fields[2]);card("说明","数值与近似约定以题目给定为准。公式与中文解释为本资料库编写。");}
    else{card("原子信息",fields[0]);card("相对原子质量",fields[1]);card("电子排布",fields[2]);cloudCard(science::elements[id].orbitals);pagedCard("代表化合物与水中性质",fields[3],0);pagedCard("中学常见反应",fields[4],1);card("资料来源","基础数据：PubChem。\n标准原子量：CIAAW 2024。\n化合物：PubChem、ICSC与物质安全资料。\n中学反应：RSC、OpenStax等教学资料，中文说明由本库整理。逐项来源见项目 chemistry-sources.md。");}
    lv_obj_update_layout(detail_);lv_obj_scroll_to_y(detail_,0,LV_ANIM_OFF);
}
void ScienceApp::cloudCard(int mask){
    auto *c=box(detail_,0,0,432,LV_SIZE_CONTENT,0xffffff);lv_obj_set_style_pad_all(c,16,0);lv_obj_set_flex_flow(c,LV_FLEX_FLOW_COLUMN);lv_obj_set_style_pad_row(c,12,0);
    text(c,"电子云：轨道形状示意",0,0,400,&font_,Teal);
    auto *buttons=box(c,0,0,400,48,0xffffff);
    orbital_=0;for(int i=0;i<4;++i){const char *names[]={"s","p","d","f"};auto *b=button(buttons,names[i],i*100,0,90,48,5,i,0xe3edf5);cloudButtons_[i]=b;if(!(mask&(1<<i))){lv_obj_add_state(b,LV_STATE_DISABLED);lv_obj_set_style_opa(b,80,0);}else orbital_=i;}
    lv_obj_set_style_bg_color(cloudButtons_[orbital_],lv_color_hex(Teal),0);lv_obj_set_style_text_color(lv_obj_get_child(cloudButtons_[orbital_],0),lv_color_hex(0xffffff),0);
    auto *picture=box(c,0,0,400,220,0xf1f7fb);
    cloud_=lv_image_create(picture);updateCloud();lv_obj_center(cloud_);
    if(!cloudPixels_){text(picture,"图像暂不可用",20,80,360,&font_,Muted);for(auto *b:cloudButtons_)lv_obj_add_state(b,LV_STATE_DISABLED);}
    const char *labels[]={"s：球形","p：哑铃形","d：四叶分布示例","f：多瓣分布示例"};cloudCaption_=text(c,labels[orbital_],0,0,400,&font_,Teal);
    text(c,"颜色越深、点越密，表示出现概率越高。\n这不是电子运行轨迹。这里只示意单个轨道的角分布，不代表该元素全部电子的精确电子云；图中不表现径向节点。只开放该原子已占据的亚层。",0,0,400,&font_,Muted);
}
void ScienceApp::updateCloud(){
    if(!cloudPixels_){
#ifdef SCIENCE_DESKTOP_PREVIEW
        cloudPixels_=static_cast<uint16_t *>(std::malloc(science::cloudPixels*2));
#else
        cloudPixels_=static_cast<uint16_t *>(heap_caps_malloc(science::cloudPixels*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
#endif
    }
    if(!cloudPixels_){lv_obj_add_flag(cloud_,LV_OBJ_FLAG_HIDDEN);return;}
    lv_image_cache_drop(&cloudImage_);
    science::renderCloudBitmap(orbital_,cloudPixels_,science::cloudPixels);++cloudBuilds_;
    cloudImage_.header.magic=LV_IMAGE_HEADER_MAGIC;cloudImage_.header.cf=LV_COLOR_FORMAT_RGB565;
    cloudImage_.header.w=science::cloudWidth;cloudImage_.header.h=science::cloudHeight;cloudImage_.header.stride=science::cloudWidth*2;
    cloudImage_.data_size=science::cloudPixels*2;cloudImage_.data=reinterpret_cast<const uint8_t *>(cloudPixels_);
    lv_image_set_src(cloud_,&cloudImage_);lv_obj_remove_flag(cloud_,LV_OBJ_FLAG_HIDDEN);lv_obj_invalidate(cloud_);
}
void ScienceApp::releaseCloud(){
    if(cloudPixels_){lv_image_cache_drop(&cloudImage_);lv_image_header_cache_drop(&cloudImage_);std::free(cloudPixels_);cloudPixels_=nullptr;}
    cloudImage_={};cloud_=nullptr;
}
void ScienceApp::event(lv_event_t *e){
    auto b=*static_cast<Binding *>(lv_event_get_user_data(e));auto *a=b.app;
    if(a->kind_==Chemistry&&a->tableDragged_&&lv_obj_get_parent(static_cast<lv_obj_t *>(lv_event_get_current_target(e)))==a->list_){
        a->tableDragged_=false;return;
    }
    if(b.action==8){
        if(a->kind_==Physics)study::physicsPanel.start(a->root_,3);
        else {study::chemPanel.jump=[a](int id){a->open(id);lv_obj_add_flag(study::chemPanel.root,LV_OBJ_FLAG_HIDDEN);};study::chemPanel.start(a->root_,1);}
        return;
    }
    if(b.action==9){study::physicsPanel.calc(a->root_,b.id);return;}
    if(b.action==0){a->back();return;}if(b.action==1){a->open(b.id);return;}if(b.action==2){a->category(b.id);return;}
    if(b.action==3){lv_obj_scroll_to_x(a->list_,b.id?18*84-448:0,LV_ANIM_OFF);return;}
    if(b.action==4){lv_obj_scroll_to(a->list_,168,8*106,LV_ANIM_OFF);return;}
    if(b.action==6||b.action==7){
        const int section=b.id,next=a->sectionPage_[section]+(b.action==6?-1:1);
        if(next>=0&&next<a->sectionPages(section)){a->sectionPage_[section]=next;a->updateSection(section,true);}return;
    }
    if(b.action==5){if(b.id==a->orbital_)return;a->orbital_=b.id;const char *labels[]={"s：球形","p：哑铃形","d：四叶分布示例","f：多瓣分布示例"};lv_label_set_text(a->cloudCaption_,labels[b.id]);a->updateCloud();
        for(int i=0;i<4;++i){auto *button=a->cloudButtons_[i];lv_obj_set_style_bg_color(button,lv_color_hex(i==b.id?Teal:0xe3edf5),0);lv_obj_set_style_text_color(lv_obj_get_child(button,0),lv_color_hex(i==b.id?0xffffff:Ink),0);}}
}
bool ScienceApp::back(){
    auto &panel=kind_==Physics?study::physicsPanel:study::chemPanel;
    if(panel.root&&!lv_obj_has_flag(panel.root,LV_OBJ_FLAG_HIDDEN))return panel.back();
    if(detail_){if(panel.root)lv_obj_remove_flag(panel.root,LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(static_cast<lv_obj_t*>(lv_obj_get_user_data(root_)),LV_OBJ_FLAG_HIDDEN);lv_obj_delete(detail_);clearSections();releaseCloud();detail_=cloud_=cloudCaption_=nullptr;selected_=-1;lv_obj_remove_flag(list_,LV_OBJ_FLAG_HIDDEN);if(tabs_)lv_obj_remove_flag(tabs_,LV_OBJ_FLAG_HIDDEN);if(footer_)lv_obj_remove_flag(footer_,LV_OBJ_FLAG_HIDDEN);lv_label_set_text(title_,kind_==Physics?"物理公式":"元素周期表");return true;}
    return notifyCoreClosed();
}
bool ScienceApp::close(){(kind_==Physics?study::physicsPanel:study::chemPanel).close();if(root_)lv_obj_delete(root_);clearSections();releaseCloud();root_=list_=detail_=title_=tabs_=footer_=cloud_=cloudCaption_=nullptr;selected_=-1;return true;}
#ifndef SCIENCE_DESKTOP_PREVIEW
class PhysicsApp final:public ScienceApp {public:PhysicsApp():ScienceApp(Physics,"Physics"){};};
class ChemistryApp final:public ScienceApp {public:ChemistryApp():ScienceApp(Chemistry,"Chemistry"){};};
ESP_UTILS_REGISTER_PLUGIN_WITH_CONSTRUCTOR(systems::base::App,PhysicsApp,"Physics",[](){static PhysicsApp a;return std::shared_ptr<PhysicsApp>(&a,[](PhysicsApp *){});})
ESP_UTILS_REGISTER_PLUGIN_WITH_CONSTRUCTOR(systems::base::App,ChemistryApp,"Chemistry",[](){static ChemistryApp a;return std::shared_ptr<ChemistryApp>(&a,[](ChemistryApp *){});})
#endif
}
