// SPDX-License-Identifier: MIT
#pragma once
#include "lvgl.h"
#include "math_engine.hpp"
#include <string>
#ifdef MATH_DESKTOP_PREVIEW
namespace esp_brookesia::systems::phone {
class App {
public:
    App(const char *,const lv_image_dsc_t *,bool,bool,bool) {}
    virtual ~App() = default;
    virtual bool init() { return true; }
    virtual bool run() { return true; }
    virtual bool back() { return true; }
    virtual bool pause() { return true; }
    virtual bool resume() { return true; }
    virtual bool close() { return true; }
    bool notifyCoreClosed() { return true; }
};
}
#else
#include "systems/phone/esp_brookesia_phone_app.hpp"
#endif

namespace esp_brookesia::apps {
class MathApp : public systems::phone::App {
public:
    enum Kind { Calculator, Equations, Graph };
    MathApp(Kind kind, const char *name);
    bool init() override { return true; }
    bool run() override;
    bool back() override;
    bool pause() override { return true; }
    bool resume() override { return true; }
    bool close() override;
#ifdef MATH_DESKTOP_PREVIEW
    void previewExpression(const char *s);
    void previewDegree(int degree) { setDegree(degree); solve(); }
    void previewEditor(int which) { edit(which); }
    pocket_math::Window previewWindow() const { return state_->window; }
#endif
private:
    enum Action { Key=1, Evaluate, Home, Degree1, Degree2, Degree3, Coef0, Coef1, Coef2, Coef3,
        Solve, EditFunction, PanLeft, PanRight, ZoomIn, ZoomOut, Range, Reset,
        Range0, Range1, Range2, Range3, Cancel, Accept, Functions, Fit };
    struct Binding { MathApp *app; int action; const char *token; };
    struct State { pocket_math::Expression expression; pocket_math::Window window;
        double coefficient[4]{0,1,-3,2}; double answer = 0; bool result = false; int degree = 2;
        bool plotted = false; bool autoFit = true; };
    Kind kind_;
    State *state_ = nullptr;
    lv_obj_t *screen_ = nullptr, *input_ = nullptr, *result_ = nullptr, *plot_ = nullptr, *range_ = nullptr;
    lv_obj_t *coefficient_[4]{}, *degree_[3]{};
    lv_obj_t *overlay_ = nullptr, *editInput_ = nullptr, *editTitle_ = nullptr;
    lv_obj_t *functionKeys_[5]{};
    int editing_ = -1;
    bool alternateFunctions_ = false;
    bool replaceNumber_ = false;
    lv_obj_t *box(lv_obj_t *,int,int,int,int,uint32_t);
    lv_obj_t *label(lv_obj_t *,const char *,int,int,int,const lv_font_t *,uint32_t);
    lv_obj_t *button(lv_obj_t *,const char *,int,int,int,int,int,const char * = nullptr,uint32_t = 0xffffff);
    lv_obj_t *entry(lv_obj_t *,int,int,int,int);
    void action(int,const char *);
    void input(const char *);
    void evaluate();
    void setDegree(int);
    void solve();
    void graph();
    void fit();
    void edit(int);
    void accept();
    void ranges();
    void dismiss();
    static void event(lv_event_t *);
    static void drawGraph(lv_event_t *);
};
}
