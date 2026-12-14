// SPDX-License-Identifier: MIT
#include "math_app.hpp"
#include <cstdio>
#include <memory>
#include <new>
#ifndef MATH_DESKTOP_PREVIEW
#include "esp_brookesia.hpp"
#include "esp_heap_caps.h"
#endif

extern "C" {
LV_FONT_DECLARE(font_cn_28);
LV_FONT_DECLARE(font_cn_24);
}
namespace {
constexpr uint32_t Bg=0xf2f4f8, Ink=0x111827, Muted=0x475569, Blue=0x2563eb, Chip=0xe8eefc;
void *external(size_t size) {
#ifdef MATH_DESKTOP_PREVIEW
    return std::malloc(size);
#else
    return heap_caps_malloc(size,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#endif
}
const lv_image_dsc_t *icon(int kind) {
    static lv_image_dsc_t images[3]{};
    if (images[kind].data) return &images[kind];
    auto *pixels=static_cast<uint16_t *>(external(112*112*2));
    if (!pixels) return nullptr;
    const uint32_t colors[]={0x2563eb,0x7c3aed,0x08916d};
    for (int y=0;y<112;++y) for(int x=0;x<112;++x) {
        bool white=false;
        if(kind==0) white=(x>22&&x<90&&y>20&&y<38)||
            (x>22&&x<90&&y>49&&y<94&&((x-22)%24<16)&&((y-49)%24<16));
        if(kind==1) white=(x>24&&x<65&&y>28&&y<78&&(std::abs((x-24)-(y-28))<5||std::abs((x-24)+(y-28)-42)<5))||
            (x>73&&x<94&&((y>34&&y<40)||(y>53&&y<59)));
        if(kind==2) white=(x==25&&y>17&&y<94)||(y==83&&x>17&&x<96)||
            (x>22&&x<95&&std::abs(y-(65-30*std::sin((x-25)/17.0)))<3);
        const uint32_t c=white?0xffffff:colors[kind];
        pixels[y*112+x]=static_cast<uint16_t>(((c>>19)<<11)|(((c>>10)&63)<<5)|((c>>3)&31));
    }
    auto &im=images[kind]; im.header.magic=LV_IMAGE_HEADER_MAGIC;im.header.cf=LV_COLOR_FORMAT_RGB565;
    im.header.w=112;im.header.h=112;im.header.stride=224;im.data_size=112*112*2;
    im.data=reinterpret_cast<uint8_t *>(pixels);return &im;
}
std::string number(double v) { char s[48];std::snprintf(s,sizeof(s),"%.10g",v==0?0:v);return s; }
std::string editableNumber(double v) { char s[48];std::snprintf(s,sizeof(s),"%.17g",v==0?0:v);return s; }
}
namespace esp_brookesia::apps {
MathApp::MathApp(Kind kind,const char *name):App(name,icon(kind),true,false,false),kind_(kind) {}
lv_obj_t *MathApp::box(lv_obj_t *p,int x,int y,int w,int h,uint32_t color) {
    auto *o=lv_obj_create(p);lv_obj_remove_style_all(o);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);
    lv_obj_set_style_bg_color(o,lv_color_hex(color),0);lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
    lv_obj_set_style_radius(o,14,0);lv_obj_remove_flag(o,LV_OBJ_FLAG_SCROLLABLE);return o;
}
lv_obj_t *MathApp::label(lv_obj_t *p,const char *s,int x,int y,int w,const lv_font_t *f,uint32_t c) {
    auto *o=lv_label_create(p);lv_label_set_text(o,s);lv_obj_set_pos(o,x,y);lv_obj_set_width(o,w);
    lv_label_set_long_mode(o,LV_LABEL_LONG_WRAP);lv_obj_set_style_text_font(o,f,0);
    lv_obj_set_style_text_color(o,lv_color_hex(c),0);lv_obj_set_style_text_line_space(o,4,0);return o;
}
lv_obj_t *MathApp::button(lv_obj_t *p,const char *s,int x,int y,int w,int h,int a,const char *token,uint32_t bg) {
    auto *o=lv_button_create(p);lv_obj_remove_style_all(o);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);
    lv_obj_set_style_bg_color(o,lv_color_hex(bg),0);lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
    lv_obj_set_style_bg_color(o,lv_color_hex(0xcbd5e1),LV_STATE_PRESSED);lv_obj_set_style_radius(o,12,0);
    auto *t=label(o,s,0,0,w-8,&font_cn_28,bg==Blue?0xffffff:Ink);
    lv_obj_set_style_text_align(t,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(t);
    auto *b=new Binding{this,a,token};
    lv_obj_set_user_data(o,b);
    lv_obj_add_event_cb(o,event,LV_EVENT_CLICKED,b);
    lv_obj_add_event_cb(o,[](lv_event_t *e){delete static_cast<Binding *>(lv_event_get_user_data(e));},LV_EVENT_DELETE,b);
    return o;
}
lv_obj_t *MathApp::entry(lv_obj_t *p,int x,int y,int w,int h) {
    auto *o=lv_textarea_create(p);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);
    lv_textarea_set_one_line(o,true);lv_textarea_set_max_length(o,160);lv_textarea_set_text(o,"");
    lv_obj_set_style_text_font(o,&font_cn_28,0);lv_obj_set_style_pad_all(o,10,0);
    lv_obj_set_style_border_color(o,lv_color_hex(Blue),0);lv_obj_set_style_border_width(o,2,0);
    return o;
}
void MathApp::event(lv_event_t *e) { auto *b=static_cast<Binding *>(lv_event_get_user_data(e)); b->app->action(b->action,b->token); }
bool MathApp::run() {
    void *memory=external(sizeof(State));if(!memory)return false;state_=new(memory) State;
    screen_=lv_screen_active();lv_obj_remove_flag(screen_,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen_,lv_color_hex(Bg),0);lv_obj_set_style_bg_opa(screen_,LV_OPA_COVER,0);
    lv_obj_set_style_pad_all(screen_,0,0);
    const char *titles[]={"计算器","方程求解","函数绘图"};
    label(screen_,titles[kind_],20,16,310,&font_cn_28,Ink);
    button(screen_,"返回",364,8,100,44,Home,nullptr,Chip);
    if(kind_==Calculator) {
        input_=entry(screen_,16,64,448,58);
        auto *panel=box(screen_,16,132,448,56,0xffffff);
        result_=label(panel,"0",12,10,424,&lv_font_montserrat_30,Ink);
        lv_obj_set_style_text_align(result_,LV_TEXT_ALIGN_RIGHT,0);
        const char *keys[]={"AC","(",")","DEL","/","7","8","9","sqrt(","*","4","5","6","^","-","1","2","3","%","+","+/-","0",".","Ans","="};
        for(int i=0;i<25;++i) {
            auto *b=button(screen_,keys[i],16+(i%5)*91,200+(i/5)*56,84,48,
                          i==24?Evaluate:Key,keys[i],i==24?Blue:(i%5==4?Chip:0xffffff));
            if(std::strlen(keys[i])>3)lv_obj_set_style_text_font(lv_obj_get_child(b,0),&lv_font_montserrat_20,0);
        }
    } else if(kind_==Equations) {
        for(int i=0;i<3;++i)degree_[i]=button(screen_,i==0?"一次":i==1?"二次":"三次",16+i*154,64,140,44,Degree1+i);
        label(screen_,"a*x^3 + b*x^2 + c*x + d = 0",20,120,440,&lv_font_montserrat_22,Muted);
        const char *names[]={"a","b","c","d"};
        for(int i=0;i<4;++i) {
            label(screen_,names[i],22+i*114,154,100,&lv_font_montserrat_24,Muted);
            coefficient_[i]=button(screen_,"0",16+i*114,184,106,52,Coef0+i);
            auto *caption=lv_obj_get_child(coefficient_[i],0);
            lv_obj_set_style_text_font(caption,&lv_font_montserrat_24,0);
            lv_obj_set_height(caption,30);lv_label_set_long_mode(caption,LV_LABEL_LONG_DOT);
        }
        auto *panel=box(screen_,16,248,448,152,0xffffff);
        lv_obj_add_flag(panel,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_scroll_dir(panel,LV_DIR_VER);
        lv_obj_set_style_bg_color(panel,lv_color_hex(0x94a3b8),LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_opa(panel,LV_OPA_COVER,LV_PART_SCROLLBAR);
        lv_obj_set_style_width(panel,3,LV_PART_SCROLLBAR);
        lv_obj_set_style_pad_all(panel,12,0);
        result_=label(panel,"输入系数后求解",0,0,424,&font_cn_28,Ink);
        button(screen_,"求解",16,414,448,54,Solve,nullptr,Blue);setDegree(2);
    } else {
        input_=button(screen_,"y = sin(x)",16,64,448,52,EditFunction);
        lv_obj_set_height(lv_obj_get_child(input_,0),34);
        lv_label_set_long_mode(lv_obj_get_child(input_,0),LV_LABEL_LONG_DOT);
        plot_=box(screen_,16,128,448,236,0xffffff);lv_obj_set_style_radius(plot_,0,0);
        lv_obj_add_event_cb(plot_,drawGraph,LV_EVENT_DRAW_MAIN,this);
        range_=label(screen_,"",16,372,448,&lv_font_montserrat_20,Muted);
        lv_obj_set_style_text_align(range_,LV_TEXT_ALIGN_CENTER,0);
        const char *keys[]={"<",">","+","-","范围","适配"};
        const int acts[]={PanLeft,PanRight,ZoomIn,ZoomOut,Range,Fit};
        for(int i=0;i<6;++i)button(screen_,keys[i],16+i*76,414,68,48,acts[i],nullptr,Chip);
        state_->expression.compile("sin(x)");fit();
    }
    return true;
}
bool MathApp::back() { if(overlay_){dismiss();return true;}return notifyCoreClosed(); }
bool MathApp::close() {
    if(state_){state_->~State();std::free(state_);state_=nullptr;}
    screen_=input_=result_=plot_=range_=overlay_=editInput_=editTitle_=nullptr;
    return true;
}
void MathApp::dismiss() { if(overlay_)lv_obj_delete(overlay_);overlay_=editInput_=editTitle_=nullptr; }
void MathApp::input(const char *token) {
    lv_obj_t *target=editInput_?editInput_:input_;
    if(!target)return;
    if(editInput_&&replaceNumber_) {
        if(std::strcmp(token,"DEL"))lv_textarea_set_text(target,"");
        replaceNumber_=false;
    }
    if(!editInput_&&state_->result) {
        if((std::strchr("+-*/^%",token[0])&&std::strlen(token)==1)||!std::strcmp(token,"+/-"))lv_textarea_set_text(target,number(state_->answer).c_str());
        else if(std::strcmp(token,"DEL"))lv_textarea_set_text(target,"");
        state_->result=false;
    }
    if(!std::strcmp(token,"AC")){lv_textarea_set_text(target,"");return;}
    if(!std::strcmp(token,"DEL")){lv_textarea_delete_char(target);return;}
    if(!std::strcmp(token,"+/-")) {
        const std::string s="-("+std::string(lv_textarea_get_text(target))+")";
        if(s.size()<=160)lv_textarea_set_text(target,s.c_str());
        return;
    }
    if(!std::strcmp(token,"Ans")){lv_textarea_add_text(target,number(state_->answer).c_str());return;}
    if(std::strlen(lv_textarea_get_text(target))+std::strlen(token)<=160)lv_textarea_add_text(target,token);
}
void MathApp::evaluate() {
    double value=0;
    const bool syntax=state_->expression.compile(lv_textarea_get_text(input_));
    const bool ok=syntax&&state_->expression.evaluate(0,value);
    lv_obj_set_style_text_font(result_,ok?&lv_font_montserrat_30:&font_cn_28,0);
    lv_label_set_text(result_,ok?number(value).c_str():(syntax?"数值超限或无定义":"请检查表达式"));
    if(ok){state_->answer=value;state_->result=true;}
}
void MathApp::setDegree(int degree) {
    state_->degree=degree;
    const double presets[3][4]={{0,0,2,-4},{0,1,-3,2},{1,-6,11,-6}};
    for(int i=0;i<4;++i) {
        state_->coefficient[i]=presets[degree-1][i];
        lv_label_set_text(lv_obj_get_child(coefficient_[i],0),number(state_->coefficient[i]).c_str());
        if(i<3-degree)lv_obj_add_state(coefficient_[i],LV_STATE_DISABLED);else lv_obj_remove_state(coefficient_[i],LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(coefficient_[i],lv_color_hex(i<3-degree?0xe5e7eb:0xffffff),0);
    }
    for(int i=0;i<3;++i)lv_obj_set_style_bg_color(degree_[i],lv_color_hex(i+1==degree?Chip:0xffffff),0);
    lv_label_set_text(result_,"点击系数修改，然后求解");
}
void MathApp::solve() {
    auto *c=state_->coefficient;auto r=pocket_math::solve(c[0],c[1],c[2],c[3]);
    if(r.status!=pocket_math::Roots::Solved) {
        lv_label_set_text(result_,r.status==pocket_math::Roots::None?"无解":r.status==pocket_math::Roots::Infinite?"无穷多解":"数值超限");return;
    }
    std::string out;
    for(int i=0;i<r.count;++i) {
        if(i)out+='\n';
        out+="x"+std::to_string(i+1)+" = "+number(r.values[i].real());
        if(r.values[i].imag()!=0)out+=(r.values[i].imag()<0?" - ":" + ")+number(std::abs(r.values[i].imag()))+"i";
    }
    lv_label_set_text(result_,out.c_str());lv_obj_scroll_to_y(lv_obj_get_parent(result_),0,LV_ANIM_OFF);
}
void MathApp::graph() {
    auto &w=state_->window;char s[128];
    std::snprintf(s,sizeof(s),"x: %.3g .. %.3g   y: %.3g .. %.3g",w.xmin,w.xmax,w.ymin,w.ymax);
    lv_obj_set_style_text_font(range_,&lv_font_montserrat_20,0);
    lv_label_set_text(range_,s);state_->plotted=true;lv_obj_invalidate(plot_);
}
void MathApp::fit() {
    state_->autoFit=true;
    const bool ok=pocket_math::fitY(state_->expression,state_->window);
    graph();
    if (!ok) {
        lv_obj_set_style_text_font(range_,&font_cn_28,0);
        lv_label_set_text(range_,"无有效数值，请调整范围");
    }
}
void MathApp::drawGraph(lv_event_t *event) {
    auto *self=static_cast<MathApp *>(lv_event_get_user_data(event));
    if(!self->state_||!self->state_->plotted)return;
    auto *layer=lv_event_get_layer(event);lv_area_t area;lv_obj_get_coords(self->plot_,&area);
    const int width=lv_area_get_width(&area)-1,height=lv_area_get_height(&area)-1;
    auto line=[&](int x0,int y0,int x1,int y1,uint32_t color,int thick) {
        lv_draw_line_dsc_t d;lv_draw_line_dsc_init(&d);d.color=lv_color_hex(color);d.width=thick;
        d.p1.x=area.x1+x0;d.p1.y=area.y1+y0;d.p2.x=area.x1+x1;d.p2.y=area.y1+y1;lv_draw_line(layer,&d);
    };
    auto &w=self->state_->window;
    for(int i=1;i<4;++i){line(width*i/4,0,width*i/4,height,0xe2e8f0,1);line(0,height*i/4,width,height*i/4,0xe2e8f0,1);}
    if(w.xmin<=0&&w.xmax>=0){int x=static_cast<int>(-w.xmin/(w.xmax-w.xmin)*width);line(x,0,x,height,0x94a3b8,1);}
    if(w.ymin<=0&&w.ymax>=0){int y=static_cast<int>(w.ymax/(w.ymax-w.ymin)*height);line(0,y,width,y,0x94a3b8,1);}
    for(int i=0;i<width;++i) {
        const double x0=w.xmin+(w.xmax-w.xmin)*i/width,x1=w.xmin+(w.xmax-w.xmin)*(i+1)/width;double y0,y1;
        if(pocket_math::segment(self->state_->expression,w,x0,x1,y0,y1))
            line(i,static_cast<int>((w.ymax-y0)/(w.ymax-w.ymin)*height),i+1,static_cast<int>((w.ymax-y1)/(w.ymax-w.ymin)*height),Blue,2);
    }
}
void MathApp::ranges() {
    dismiss();overlay_=box(screen_,0,0,480,480,Bg);label(overlay_,"绘图范围",20,20,420,&font_cn_28,Ink);
    const char *names[]={"x min: ","x max: ","y min: ","y max: "};
    auto w=state_->window;const double values[]={w.xmin,w.xmax,w.ymin,w.ymax};
    for(int i=0;i<4;++i)button(overlay_,(std::string(names[i])+number(values[i])).c_str(),16+(i%2)*228,88+(i/2)*94,220,80,Range0+i);
    button(overlay_,"复位",16,344,212,56,Reset,nullptr,Chip);
    button(overlay_,"完成",240,344,224,56,Cancel,nullptr,Blue);
}
void MathApp::edit(int which) {
    dismiss();editing_=which;alternateFunctions_=false;replaceNumber_=which>=0;
    overlay_=box(screen_,0,0,480,480,Bg);
    editTitle_=label(overlay_,which==-1?"输入函数（弧度）":"输入数值",20,14,310,&font_cn_28,Ink);
    button(overlay_,"取消",364,8,100,44,Cancel,nullptr,Chip);
    editInput_=entry(overlay_,16,64,448,58);
    if(which==-1) {
        const char *old=lv_label_get_text(lv_obj_get_child(input_,0));lv_textarea_set_text(editInput_,std::strlen(old)>4?old+4:"sin(x)");
        const char *keys[]={"sin(","cos(","tan(","sqrt(","abs(","更多",
            "7","8","9","(",")","DEL","4","5","6","x","^","/","1","2","3","pi","e","*","AC","0",".","-","+","OK"};
        for(int i=0;i<30;++i) {
            auto *b=button(overlay_,keys[i],16+(i%6)*76,144+(i/6)*64,68,56,
                i==29?Accept:i==5?Functions:Key,keys[i],i==29?Blue:0xffffff);
            if(i!=5&&std::strlen(keys[i])>2)lv_obj_set_style_text_font(lv_obj_get_child(b,0),&lv_font_montserrat_20,0);
            if(i<5)functionKeys_[i]=b;
        }
    } else {
        auto &w=state_->window;const double values[]={w.xmin,w.xmax,w.ymin,w.ymax};
        lv_textarea_set_text(editInput_,editableNumber(which<4?state_->coefficient[which]:values[which-4]).c_str());
        const char *keys[]={"7","8","9","DEL","4","5","6","-","1","2","3",".","AC","0","e","OK"};
        for(int i=0;i<16;++i)button(overlay_,keys[i],16+(i%4)*114,144+(i/4)*80,106,64,i==15?Accept:Key,keys[i],i==15?Blue:0xffffff);
    }
    lv_textarea_set_cursor_pos(editInput_,LV_TEXTAREA_CURSOR_LAST);
}
void MathApp::accept() {
    std::string text=lv_textarea_get_text(editInput_);
    if(editing_==-1) {
        pocket_math::Expression *candidate=static_cast<pocket_math::Expression *>(external(sizeof(pocket_math::Expression)));
        if(!candidate)return;
        new(candidate)pocket_math::Expression;
        const bool ok=candidate->compile(text.c_str());
        if(ok)state_->expression=*candidate;
        candidate->~Expression();std::free(candidate);
        if(!ok){lv_label_set_text(editTitle_,"请检查表达式");return;}
        lv_label_set_text(lv_obj_get_child(input_,0),("y = "+text).c_str());dismiss();fit();return;
    }
    char *end=nullptr;errno=0;const double v=std::strtod(text.c_str(),&end);
    if(end==text.c_str()||*end||!std::isfinite(v)||errno==ERANGE){lv_label_set_text(editTitle_,"请输入有效数值");return;}
    if(editing_<4) {
        state_->coefficient[editing_]=v;
        lv_label_set_text(lv_obj_get_child(coefficient_[editing_],0),number(v).c_str());dismiss();solve();
    } else {
        auto w=state_->window;
        if(editing_==4)w.xmin=v;else if(editing_==5)w.xmax=v;else if(editing_==6)w.ymin=v;else w.ymax=v;
        if(!pocket_math::valid(w)){lv_label_set_text(editTitle_,"范围无效或超限");return;}
        state_->window=w;
        if(editing_>=6)state_->autoFit=false;
        dismiss();
        if(state_->autoFit)fit();else graph();
        ranges();
    }
}
void MathApp::action(int a,const char *token) {
    if(!state_)return;
    if(a==Key){input(token);return;}
    if(a==Home){back();return;}if(a==Evaluate){evaluate();return;}
    if(a>=Degree1&&a<=Degree3){setDegree(a-Degree1+1);return;}
    if(a>=Coef0&&a<=Coef3){edit(a-Coef0);return;}
    if(a==Solve){solve();return;}if(a==EditFunction){edit(-1);return;}
    if(a==Cancel){dismiss();return;}if(a==Accept){accept();return;}
    if(a==Fit){fit();return;}
    if(a==Range){ranges();return;}if(a>=Range0&&a<=Range3){edit(a-Range0+4);return;}
    if(a==Functions) {
        alternateFunctions_=!alternateFunctions_;
        const char *first[]={"sin(","cos(","tan(","sqrt(","abs("};
        const char *second[]={"asin(","acos(","atan(","ln(","log("};
        for(int i=0;i<5;++i) {
            const char *s=alternateFunctions_?second[i]:first[i];lv_label_set_text(lv_obj_get_child(functionKeys_[i],0),s);
            static_cast<Binding *>(lv_obj_get_user_data(functionKeys_[i]))->token=s;
        }
        return;
    }
    auto w=state_->window;
    if(a==Reset){state_->window={};dismiss();fit();return;}
    if(a==PanLeft||a==PanRight){double d=(w.xmax-w.xmin)*(a==PanLeft?-0.25:0.25);w.xmin+=d;w.xmax+=d;}
    if(a==ZoomIn||a==ZoomOut){double f=a==ZoomIn?0.5:2,cx=(w.xmin+w.xmax)/2,cy=(w.ymin+w.ymax)/2;
        double dx=(w.xmax-w.xmin)*f/2,dy=(w.ymax-w.ymin)*f/2;
        w.xmin=cx-dx;w.xmax=cx+dx;
        if(!state_->autoFit){w.ymin=cy-dy;w.ymax=cy+dy;}}
    if(pocket_math::valid(w)){state_->window=w;if(state_->autoFit)fit();else graph();}
}
#ifdef MATH_DESKTOP_PREVIEW
void MathApp::previewExpression(const char *s) {
    if(kind_==Calculator){lv_textarea_set_text(input_,s);evaluate();}
    else if(kind_==Graph){state_->expression.compile(s);lv_label_set_text(lv_obj_get_child(input_,0),(std::string("y = ")+s).c_str());fit();}
}
#else
class CalculatorApp final:public MathApp {public:CalculatorApp():MathApp(Calculator,"Calculator"){};};
class EquationsApp final:public MathApp {public:EquationsApp():MathApp(Equations,"Equations"){};};
class GraphApp final:public MathApp {public:GraphApp():MathApp(Graph,"Graph"){};};
ESP_UTILS_REGISTER_PLUGIN_WITH_CONSTRUCTOR(systems::base::App,CalculatorApp,"Calculator",[](){static CalculatorApp a;return std::shared_ptr<CalculatorApp>(&a,[](CalculatorApp *){});})
ESP_UTILS_REGISTER_PLUGIN_WITH_CONSTRUCTOR(systems::base::App,EquationsApp,"Equations",[](){static EquationsApp a;return std::shared_ptr<EquationsApp>(&a,[](EquationsApp *){});})
ESP_UTILS_REGISTER_PLUGIN_WITH_CONSTRUCTOR(systems::base::App,GraphApp,"Graph",[](){static GraphApp a;return std::shared_ptr<GraphApp>(&a,[](GraphApp *){});})
#endif
}
