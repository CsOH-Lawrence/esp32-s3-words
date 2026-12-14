// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cerrno>
#include <complex>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace pocket_math {
constexpr double Pi = 3.14159265358979323846;
enum class Error { None, Syntax, Domain, Range, TooLong };

// Bounded expression tree: no scripts, allocation, or external evaluation.
class Expression {
public:
    bool compile(const char *text) {
        error_ = Error::None; count_ = 0; depth_ = 0; p_ = text;
        if (!text || std::strlen(text) > 160) { error_ = Error::TooLong; return false; }
        root_ = sum(); spaces();
        if (*p_ || root_ < 0) error_ = Error::Syntax;
        return error_ == Error::None;
    }
    bool evaluate(double x, double &value) const {
        if (error_ != Error::None || root_ < 0) return false;
        value = eval(root_, x);
        return std::isfinite(value);
    }
    Error error() const { return error_; }
private:
    enum Op { Number, X, Add, Sub, Mul, Div, Pow, Neg, Percent, Sin, Cos, Tan, Sqrt, Abs, Ln, Log, Exp, Asin, Acos, Atan };
    struct Node { Op op = Number; int a = -1, b = -1; double value = 0; };
    std::array<Node, 96> nodes_{};
    const char *p_ = nullptr;
    int root_ = -1, count_ = 0, depth_ = 0;
    Error error_ = Error::Syntax;
    void spaces() { while (*p_ == ' ' || *p_ == '\t') ++p_; }
    bool take(char c) { spaces(); if (*p_ != c) return false; ++p_; return true; }
    int node(Op op, int a = -1, int b = -1, double v = 0) {
        if (count_ == static_cast<int>(nodes_.size())) { error_ = Error::TooLong; return -1; }
        nodes_[count_] = {op, a, b, v}; return count_++;
    }
    int sum() {
        int a = product();
        for (;;) { if (take('+')) a = node(Add, a, product()); else if (take('-')) a = node(Sub, a, product()); else return a; }
    }
    int product() {
        int a = unary();
        while (error_ == Error::None && a >= 0) {
            if (take('*')) a = node(Mul, a, unary());
            else if (take('/')) a = node(Div, a, unary());
            // Adjacent symbols/functions/brackets imply multiplication, e.g.
            // 3x, 2pi, 2sin(x), x(x+1), (x+1)(x-1). Numeric typos stay errors.
            else if (*p_ == '(' || (*p_ >= 'a' && *p_ <= 'z')) a = node(Mul, a, unary());
            else break;
        }
        return a;
    }
    int unary() {
        if (++depth_ > 24) { error_ = Error::TooLong; --depth_; return -1; }
        int a;
        if (take('+')) a = unary();
        else if (take('-')) a = node(Neg, unary());
        else a = power();
        --depth_; return a;
    }
    int power() {
        int a = atom();
        while (take('%')) a = node(Percent, a);
        if (take('^')) a = node(Pow, a, unary()); // right associative; -2^2 = -4
        return a;
    }
    int atom() {
        spaces();
        if (take('(')) { int a = sum(); if (!take(')')) error_ = Error::Syntax; return a; }
        if ((*p_ >= '0' && *p_ <= '9') || *p_ == '.') {
            char *end = nullptr; errno = 0; const double value = std::strtod(p_, &end);
            if (end == p_ || !std::isfinite(value) || errno == ERANGE) { error_ = Error::Range; return -1; }
            p_ = end; return node(Number, -1, -1, value);
        }
        const char *names[] = {"sin", "cos", "tan", "sqrt", "abs", "ln", "log", "exp", "asin", "acos", "atan"};
        for (int i = 0; i < 11; ++i) if (!std::strncmp(p_, names[i], std::strlen(names[i]))) {
            p_ += std::strlen(names[i]);
            if (!take('(')) { error_ = Error::Syntax; return -1; }
            const int a = sum(); if (!take(')')) error_ = Error::Syntax;
            return node(static_cast<Op>(Sin + i), a);
        }
        if (*p_ == 'x') { ++p_; return node(X); }
        if (!std::strncmp(p_, "pi", 2)) { p_ += 2; return node(Number, -1, -1, Pi); }
        if (*p_ == 'e') { ++p_; return node(Number, -1, -1, std::exp(1.0)); }
        error_ = Error::Syntax; return -1;
    }
    double eval(int id, double x) const {
        if (id < 0 || id >= count_) return NAN;
        const auto &n = nodes_[id];
        if (n.op == Number) return n.value;
        if (n.op == X) return x;
        const double a = eval(n.a, x);
        if (!std::isfinite(a)) return NAN;
        switch (n.op) {
        case Neg: return -a; case Percent: return a / 100;
        case Sin: return std::sin(a); case Cos: return std::cos(a);
        case Tan: return std::abs(std::cos(a)) < 1e-14 ? NAN : std::tan(a);
        case Sqrt: return a < 0 ? NAN : std::sqrt(a); case Abs: return std::abs(a);
        case Ln: return a <= 0 ? NAN : std::log(a); case Log: return a <= 0 ? NAN : std::log10(a);
        case Exp: return std::exp(a); case Asin: return std::asin(a); case Acos: return std::acos(a); case Atan: return std::atan(a);
        default: break;
        }
        const double b = eval(n.b, x);
        if (!std::isfinite(b)) return NAN;
        switch (n.op) {
        case Add: return a + b; case Sub: return a - b; case Mul: return a * b;
        case Div: return b == 0 ? NAN : a / b;
        case Pow: return std::pow(a, b);
        default: return NAN;
        }
    }
};

struct Roots {
    enum Status { Solved, None, Infinite, NumericRange } status = Solved;
    int count = 0;
    std::array<std::complex<double>, 3> values{};
};
inline Roots solve(double a, double b, double c, double d) {
    Roots r;
    const double scale = std::max({std::abs(a), std::abs(b), std::abs(c), std::abs(d)});
    if (!std::isfinite(scale)) { r.status = Roots::NumericRange; return r; }
    if (scale == 0) { r.status = Roots::Infinite; return r; }
    const double original[] = {a,b,c,d};
    a /= scale; b /= scale; c /= scale; d /= scale;
    const double normalized[] = {a,b,c,d};
    for (int i=0;i<4;++i) if (original[i]!=0 && normalized[i]==0) { r.status=Roots::NumericRange; return r; }
    if (a == 0 && b == 0) {
        if (c == 0) r.status = Roots::None;
        else { r.count = 1; r.values[0] = -d / c; }
    } else if (a == 0) {
        r.count = 2;
        double disc = c * c - 4 * b * d;
        const double tol = 32 * std::numeric_limits<double>::epsilon() * (c * c + std::abs(4 * b * d));
        if (std::abs(disc) <= tol) disc = 0;
        if (disc < 0) {
            r.values[0] = {-c / (2 * b), std::sqrt(-disc) / (2 * std::abs(b))};
            r.values[1] = std::conj(r.values[0]);
        } else {
            const double q = -0.5 * (c + std::copysign(std::sqrt(disc), c));
            r.values[0] = q == 0 ? 0 : q / b;
            r.values[1] = q == 0 ? 0 : d / q;
        }
    } else {
        r.count = 3;
        const double A = b / a, B = c / a, C = d / a;
        const double p = B - A * A / 3, q = 2 * A * A * A / 27 - A * B / 3 + C;
        const double t = q * q / 4, u = p * p * p / 27;
        double delta = t + u;
        const double tol = 64 * std::numeric_limits<double>::epsilon() * (t + std::abs(u));
        if (!std::isfinite(delta) || !std::isfinite(p)) { r.status = Roots::NumericRange; return r; }
        if (std::abs(delta) <= tol) delta = 0;
        if (delta > 0) {
            const double U = std::cbrt(-q / 2 - std::copysign(std::sqrt(delta), q));
            const double V = U == 0 ? 0 : -p / (3 * U);
            r.values[0] = U + V - A / 3;
            r.values[1] = {-(U + V) / 2 - A / 3, std::sqrt(3.0) * std::abs(U - V) / 2};
            r.values[2] = std::conj(r.values[1]);
        } else if (delta == 0) {
            const double U = std::cbrt(-q / 2);
            r.values[0] = 2 * U - A / 3;
            r.values[1] = r.values[2] = -U - A / 3;
        } else {
            const double radius = 2 * std::sqrt(-p / 3);
            const double phi = std::acos(std::clamp(-q / (2 * std::sqrt(-u)), -1.0, 1.0));
            for (int i = 0; i < 3; ++i) r.values[i] = radius * std::cos((phi + 2 * Pi * i) / 3) - A / 3;
        }
    }
    for (int i = 0; i < r.count; ++i) {
        if (!std::isfinite(r.values[i].real()) || !std::isfinite(r.values[i].imag())) r.status = Roots::NumericRange;
    }
    for (int i = 1; i < r.count; ++i) for (int j = i; j > 0; --j) {
        const auto x = r.values[j], y = r.values[j-1];
        if (x.real() < y.real() || (x.real() == y.real() && x.imag() < y.imag()))
            std::swap(r.values[j], r.values[j-1]);
        else break;
    }
    return r;
}

struct Window { double xmin = -10, xmax = 10, ymin = -5, ymax = 5; };
inline bool valid(const Window &w) {
    return std::isfinite(w.xmin) && std::isfinite(w.xmax) && std::isfinite(w.ymin) && std::isfinite(w.ymax) &&
           std::max({std::abs(w.xmin),std::abs(w.xmax),std::abs(w.ymin),std::abs(w.ymax)}) <= 1e6 &&
           w.xmax - w.xmin >= 1e-8 && w.ymax - w.ymin >= 1e-8;
}
// Fit the finite curve over the current horizontal interval, with headroom
// around its sampled extrema. Undefined samples (e.g. poles) are ignored.
inline bool fitY(const Expression &e, Window &w) {
    if (!valid(w)) return false;
    double low = std::numeric_limits<double>::infinity(), high = -low;
    for (int i=0; i<=512; ++i) {
        const double x = w.xmin + (w.xmax-w.xmin)*i/512;
        double y;
        if (e.evaluate(x,y) && std::abs(y) <= 1e6) { low=std::min(low,y);high=std::max(high,y); }
    }
    if (!std::isfinite(low)) return false;
    const double span=high-low;
    const double padding=span>1e-10*std::max(1.0,std::abs(high)) ? span*.10 : std::max(1.0,std::abs(high)*.1);
    Window next=w;
    next.ymin=std::max(-1e6,low-padding);
    next.ymax=std::min(1e6,high+padding);
    if (!valid(next)) return false;
    w=next;
    return true;
}
// Discard discontinuities and off-screen segments, rather than drawing across poles.
inline bool segment(const Expression &e, const Window &w, double x0, double x1, double &y0, double &y1) {
    double mid;
    if (!e.evaluate(x0,y0) || !e.evaluate(x1,y1) || !e.evaluate((x0+x1)/2,mid)) return false;
    if (y0 < w.ymin || y0 > w.ymax || y1 < w.ymin || y1 > w.ymax || mid < w.ymin || mid > w.ymax) return false;
    return std::abs(mid-(y0+y1)/2) <= std::max((w.ymax-w.ymin)*0.03,std::abs(y1-y0)*0.25);
}
}
