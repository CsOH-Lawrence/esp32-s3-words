#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <ctime>
#ifndef SCIENCE_DESKTOP_PREVIEW
#include "vocab_store.hpp"
#endif
namespace study {
using std::string;
struct Quiz {
    string ask, opt[4], why;
    int element = 0;
}; // correct answer stored first
struct Entry {
    Quiz q;
    int due, level;
};
inline int today() {
#ifdef SCIENCE_DESKTOP_PREVIEW
    return 100;
#else
    auto t = std::time(nullptr);
    return t > 1700000000 ? int((t + 28800) / 86400) : vocab::Store::get().today();
#endif
}
struct Notebook {
    std::vector<Entry> items;
    bool loaded = false, saved = true;
#ifdef SCIENCE_DESKTOP_PREVIEW
    const char *path = "review-test.tmp";
#else
    const char *path = "/sdcard/STUDY/V1/REVIEW.TSV";
#endif
    void merge(Entry e) {
        for (auto &i : items)
            if (i.q.ask == e.q.ask && i.q.opt[0] == e.q.opt[0]) {
                i = std::move(e);
                return;
            }
        items.push_back(std::move(e));
    }
    void load() {
        if (loaded)
            return;
        loaded = true;
        auto f = fopen(path, "rb");
        if (!f)
            return;
        std::vector<char> buf(4096);
        while (fgets(buf.data(), buf.size(), f)) {
            string line(buf.data());
            if (line.empty() || line.back() != '\n')
                continue;
            line.pop_back();
            size_t pos = 0;
            string fields[9];
            int n = 0;
            while (n < 9) {
                auto end = line.find('\t', pos);
                fields[n++] = line.substr(pos, end - pos);
                if (end == string::npos)
                    break;
                pos = end + 1;
            }
            if (n != 9 || fields[8].empty() || fields[3].empty())
                continue;
            int z = atoi(fields[2].c_str()), level = atoi(fields[1].c_str());
            if (z < 0 || z > 118 || level < 0 || level > 5)
                continue;
            merge({{fields[3], {fields[4], fields[5], fields[6], fields[7]}, fields[8], z},
                   atoi(fields[0].c_str()),
                   level});
        }
        fclose(f);
    }
    void record(Quiz q, bool correct) {
        load();
        auto clean = [](string &s) {
            for (char &c : s)
                if (c == '\t' || c == '\r' || c == '\n')
                    c = ' ';
        };
        clean(q.ask);
        clean(q.why);
        for (auto &s : q.opt)
            clean(s);
        int level = 0;
        if (correct) {
            for (auto &i : items)
                if (i.q.ask == q.ask && i.q.opt[0] == q.opt[0])
                    level = std::min(5, i.level + 1);
            if (!level)
                return;
        }
        const int days[] = {0, 1, 3, 7, 15, 30};
        Entry e{q, today() + days[level], level};
        merge(e);
        auto f = fopen(path, "ab");
        saved = false;
        if (f) {
            int n = fprintf(f, "%d\t%d\t%d\t%s\t%s\t%s\t%s\t%s\t%s\n", e.due, level, q.element, q.ask.c_str(),
                            q.opt[0].c_str(), q.opt[1].c_str(), q.opt[2].c_str(), q.opt[3].c_str(),
                            q.why.c_str());
            saved = fclose(f) == 0 && n > 0 && n < 4096;
        }
    }
};
inline Notebook book;
struct Clock {
    unsigned elapsed = 0, last = 0, limit = 1500000;
    bool running = false, alarm = false;
    void tick(unsigned now) {
        if (running) {
            elapsed += now - last;
            if (limit && elapsed >= limit) {
                elapsed = limit;
                running = false;
                alarm = true;
            }
        }
        last = now;
    }
    void reset(unsigned ms) {
        limit = ms;
        elapsed = 0;
        running = alarm = false;
    }
};
inline Clock clock;
struct Rule {
    int id;
    const char *names[4];
    double scale = 1;
    int power[4] = {1, -1, -1, -1};
    bool sum = false;
};
inline const Rule rules[] = {{0, {"s m", "v m/s", "t s"}},
                             {1, {"v km/h", "v m/s"}, 3.6},
                             {2, {"m kg", "rho kg/m^3", "V m^3"}},
                             {3, {"rho kg/m^3", "rho g/cm^3"}, 1000},
                             {4, {"G N", "m kg", "g m/s^2"}},
                             {5, {"F1 N", "F2 N"}},
                             {6, {"F N", "p Pa", "S m^2"}},
                             {7, {"p Pa", "rho kg/m^3", "g m/s^2", "h m"}},
                             {9, {"F浮 N", "rho kg/m^3", "g m/s^2", "V排 m^3"}},
                             {10, {"G N", "F浮 N", "F示 N"}, 1, {}, true},
                             {11, {"F浮 N", "G N"}},
                             {12, {"F1 N", "L1 m", "F2 N", "L2 m"}, 1, {1, 1, -1, -1}},
                             {13, {"G N", "F N", "n 段"}},
                             {13, {"s m", "n 段", "h m"}},
                             {14, {"W J", "F N", "s m"}},
                             {15, {"W J", "P W", "t s"}},
                             {16, {"P W", "F N", "v m/s"}},
                             {17, {"W有用 J", "效率 %", "W总 J"}, 0.01},
                             {18, {"Q J", "c J/(kg K)", "m kg", "温差 K"}},
                             {19, {"Q放 J", "m kg", "q J/kg"}},
                             {20, {"Q吸 J", "效率 %", "Q放 J"}, 0.01},
                             {21, {"Q C", "I A", "t s"}},
                             {22, {"U V", "I A", "R ohm"}},
                             {23, {"U V", "U1 V", "U2 V"}, 1, {}, true},
                             {23, {"R ohm", "R1 ohm", "R2 ohm"}, 1, {}, true},
                             {24, {"I A", "I1 A", "I2 A"}, 1, {}, true},
                             {24, {"R ohm", "R1 ohm", "R2 ohm"}, 1, {-1, 1, 1, 0}, true},
                             {25, {"W J", "U V", "I A", "t s"}},
                             {26, {"P W", "U V", "I A"}},
                             {27, {"P W", "I A", "R ohm"}, 1, {1, -2, -1, 0}},
                             {27, {"U V", "P W", "R ohm"}, 1, {2, -1, -1, 0}},
                             {28, {"Q热 J", "I A", "R ohm", "t s"}, 1, {1, -2, -1, -1}},
                             {29, {"W J", "W kWh"}, 3600000},
                             {30, {"N 转", "K 转/kWh", "W kWh"}},
                             {32, {"s m", "v m/s", "t s"}, 0.5},
                             {33, {"反射角 度", "入射角 度"}},
                             {34, {"像距 m", "物距 m"}}};
inline string number(double v) {
    char b[32];
    snprintf(b, sizeof b, "%.8g", v);
    return b;
}
inline string solve(const Rule &r, string *values) {
    int missing = -1;
    double x[4] = {};
    string left, right;
    bool inv = r.sum && r.power[0] == -1;
    for (int i = 0; i < 4 && r.names[i]; i++) {
        if (values[i].empty()) {
            if (missing >= 0)
                return "请只留一个空格";
            missing = i;
            continue;
        }
        char *end = nullptr;
        x[i] = strtod(values[i].c_str(), &end);
        if (*end || !std::isfinite(x[i]) || x[i] < 0)
            return "请检查数值";
    }
    if (missing < 0)
        return "点要计算的量并清空";
    double a = 1, b = r.scale;
    if (r.sum)
        a = b = 0;
    if (!r.sum && b != 1)
        right = number(b);
    for (int i = 0; i < 4 && r.names[i]; i++) {
        auto &side = (r.sum ? i == 0 : r.power[i] > 0) ? left : right;
        if (!side.empty())
            side += r.sum ? " + " : " * ";
        if (inv)
            side += "1/";
        side += i == missing ? "?" : number(x[i]);
        int p = std::abs(r.power[i]);
        if (!r.sum && p == 2)
            side += "^2";
        if (i == missing)
            continue;
        if (r.sum) {
            if (inv && x[i] == 0)
                return "电阻须大于零";
            (i == 0 ? a : b) += inv ? 1 / x[i] : x[i];
        } else
            (r.power[i] > 0 ? a : b) *= p == 2 ? x[i] * x[i] : x[i];
    }
    double result;
    if (r.sum) {
        result = missing == 0 ? b : a - b;
        if (inv)
            result = 1 / result;
    } else {
        result = r.power[missing] > 0 ? b / a : a / b;
        if (abs(r.power[missing]) == 2)
            result = sqrt(result);
    }
    x[missing] = result;
    if (!std::isfinite(result) || result < 0 || ((r.id == 17 || r.id == 20) && (x[1] > 100 || x[2] == 0)) ||
        (r.id == 33 && result > 90))
        return "数值超出范围或无唯一解";
    for (int i = 0; i < 4 && r.names[i]; i++) {
        string n = r.names[i];
        if ((n == "t s" || n == "V m^3" || n == "S m^2" || n == "K 转/kWh" || n == "R ohm" || inv) &&
            x[i] == 0)
            return "分母须大于零";
        if (n == "n 段" && (x[i] < 1 || floor(x[i]) != x[i]))
            return "段数须为正整数";
    }
    return left + " = " + right + "\n" + r.names[missing] + " = " + number(result);
}
} // namespace study
