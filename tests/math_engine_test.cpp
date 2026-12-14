// SPDX-License-Identifier: MIT
#include "math_engine.hpp"
#include <cassert>
#include <cstdio>
#include <string>
using namespace pocket_math;
static void value(const char *s,double expected,double x=0) {
    Expression e;double v=0;assert(e.compile(s));assert(e.evaluate(x,v));
    assert(std::abs(v-expected)<1e-10*std::max(1.0,std::abs(expected)));
}
static void residual(double a,double b,double c,double d,int count) {
    auto r=solve(a,b,c,d);assert(r.status==Roots::Solved&&r.count==count);
    for(int i=0;i<r.count;++i) {
        auto x=r.values[i];const auto v=((a*x+b)*x+c)*x+d;
        double scale=std::abs(a*x*x*x)+std::abs(b*x*x)+std::abs(c*x)+std::abs(d)+1;
        assert(std::abs(v)/scale<1e-8);
    }
}
int main() {
    value("2+3*4",14);value("(2+3)*4",20);value("2^3^2",512);value("-2^2",-4);
    value("2^-3",.125);value("200*15%",30);value("sqrt(81)+abs(-3)",12);
    value("sin(pi/2)+cos(0)",2);value("ln(e)+log(100)",3);value("asin(1)",Pi/2);
    value("acos(0)+atan(1)",Pi*.75);value("exp(0)",1);value("x^3-2*x",21,3);
    value("1e-3+2E2",200.001);value(" 4 / 2 ",2);
    value("x^2+3x-7",3,2);value("x^2+3x-7",-9.25,-1.5);
    value("2(x+1)",8,3);value("(x+1)(x-1)",8,3);
    value("2sin(x)",2,Pi/2);value("2pi",2*Pi);value("xsin(x)",Pi/2,Pi/2);
    value("x(x-1)",6,3);value("-3x^2",-12,2);value("6/2(1+2)",9);
    Expression e;double v=0;
    for(const char *s:{"1/0","sqrt(-1)","ln(0)","acos(2)","exp(9999)","tan(pi/2)"}) {
        assert(e.compile(s));assert(!e.evaluate(0,v));
    }
    for(const char *s:{"","1+","2**3","sin 2","unknown(1)","(1+2","1..2","1 2","sinx","xfoo"})assert(!e.compile(s));
    std::string deep(60,'(');deep+='1';deep+=std::string(60,')');assert(!e.compile(deep.c_str()));
    assert(!e.compile(std::string(161,'1').c_str()));
    assert(!e.compile("1e-999"));assert(!e.compile("1e999"));
    residual(0,0,2,-4,1);residual(0,1,-3,2,2);residual(0,1,0,1,2);
    residual(0,1,1e8,1,2);residual(0,1,0,0,2);residual(1,-6,11,-6,3);
    residual(1,0,0,-1,3);residual(1,0,0,0,3);residual(1,-3,3,-1,3);
    residual(1,0,-3,2,3);residual(1e50,-6e50,11e50,-6e50,3);
    assert(solve(0,0,0,0).status==Roots::Infinite);assert(solve(0,0,0,1).status==Roots::None);
    assert(solve(1e-300,1e300,0,0).status==Roots::NumericRange);
    for(int i=0;i<100;++i) {
        double x=i*.13-6,y=i*.07+1,z=-i*.11-2;
        residual(1,-(x+y+z),x*y+x*z+y*z,-x*y*z,3);
    }
    Window w;assert(valid(w));assert(!valid({1,1,-5,5}));assert(!valid({-1e10,1,-5,5}));
    double y0,y1;assert(e.compile("1/x"));assert(!segment(e,w,-.01,.01,y0,y1));
    assert(e.compile("sqrt(x)"));assert(!segment(e,w,-1,0,y0,y1));
    assert(e.compile("sin(x)"));assert(segment(e,w,0,.01,y0,y1));
    assert(e.compile("x^2+3x-7"));assert(fitY(e,w));
    assert(w.xmin==-10&&w.xmax==10&&w.ymin < -9.25&&w.ymax > 123);
    for(int i=0;i<=2000;++i){double x=-10+i*.01;assert(e.evaluate(x,v));assert(v>w.ymin&&v<w.ymax);}
    w={-3,0,-5,5};assert(fitY(e,w));assert(w.ymin < -9.25&&w.ymax > -7);
    assert(e.compile("500"));assert(fitY(e,w));assert(w.ymin<500&&w.ymax>500);
    assert(e.compile("sin(x)"));w={};assert(fitY(e,w));assert(w.ymin < -1&&w.ymax > 1);
    assert(e.compile("1/x"));w={};assert(fitY(e,w));assert(valid(w));
    assert(e.compile("sqrt(-1)"));auto before=w;assert(!fitY(e,w));assert(w.ymin==before.ymin&&w.ymax==before.ymax);
    assert(e.compile("1e9"));assert(!fitY(e,w));
    std::puts("PASS: expression precedence/domains/limits, real+complex roots, 100 cubic residual checks, plot poles and ranges");
}
