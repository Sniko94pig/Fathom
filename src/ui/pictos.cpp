#include "ui/ui.h"
#include "ui/icons.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace ui {

namespace {

constexpr float kPi = 3.14159265f;
using L = std::initializer_list<double>;

void Wind(ImVector<ImVec2>& p) {
    float area = 0;
    for (int i = 0; i < p.Size; ++i) {
        const ImVec2& a = p[i];
        const ImVec2& b = p[(i + 1) % p.Size];
        area += a.x * b.y - b.x * a.y;
    }
    if (area < 0)
        for (int i = 0, j = p.Size - 1; i < j; ++i, --j) std::swap(p[i], p[j]);
}

struct Pen {
    ImDrawList* dl;
    ImVec2 c;
    float k = 1, cs = 1, sn = 0;
    ImU32 col = 0, cut = 0, ink = 0;

    ImVec2 P(double x, double y) const {
        float dx = (float)x - 12.0f, dy = (float)y - 12.0f;
        return ImVec2(c.x + (dx * cs - dy * sn) * k, c.y + (dx * sn + dy * cs) * k);
    }
    void Turn(float deg) {
        cs = std::cos(deg * kPi / 180.0f);
        sn = std::sin(deg * kPi / 180.0f);
    }
    void Knock() { ink = cut; }
    void Paint() { ink = col; }
    void Clear() { dl->PathClear(); }
    void Add(L v) {
        for (auto it = v.begin(); it != v.end() && it + 1 != v.end(); it += 2) dl->PathLineTo(P(it[0], it[1]));
    }
    void Arc(double x, double y, double r, double a0, double a1) {
        int n = std::clamp((int)(std::fabs(a1 - a0) / 9.0) + 2, 3, 48);
        for (int i = 0; i <= n; ++i) {
            double a = (a0 + (a1 - a0) * i / n) * kPi / 180.0;
            dl->PathLineTo(P(x + std::cos(a) * r, y + std::sin(a) * r));
        }
    }
    void Fill() {
        ImVector<ImVec2>& q = dl->_Path;
        int n = 0;
        for (int i = 0; i < q.Size; ++i) {
            if (n > 0 && std::fabs(q[i].x - q[n - 1].x) < 0.01f && std::fabs(q[i].y - q[n - 1].y) < 0.01f) continue;
            q[n++] = q[i];
        }
        if (n > 1 && std::fabs(q[0].x - q[n - 1].x) < 0.01f && std::fabs(q[0].y - q[n - 1].y) < 0.01f) --n;
        q.resize(n);
        if (dl->_Path.Size >= 3 && (ink & IM_COL32_A_MASK)) {
            Wind(dl->_Path);
            dl->AddConcavePolyFilled(dl->_Path.Data, dl->_Path.Size, ink);
        }
        dl->PathClear();
    }
    void Stroke(double wd, bool closed) {
        if (!(ink & IM_COL32_A_MASK)) {
            dl->PathClear();
            return;
        }
        dl->PathStroke(ink, std::max(1.0f, (float)wd * k), closed ? ImDrawFlags_Closed : 0);
    }
    void F(L v) {
        Clear();
        Add(v);
        Fill();
    }
    void R(double x0, double y0, double x1, double y1) { F({x0, y0, x1, y0, x1, y1, x0, y1}); }
    void Rr(double x0, double y0, double x1, double y1, double r, ImDrawFlags fl = 0) {
        if (ink & IM_COL32_A_MASK) dl->AddRectFilled(P(x0, y0), P(x1, y1), ink, (float)r * k, fl);
    }
    void D(double x, double y, double r) {
        if (ink & IM_COL32_A_MASK) dl->AddCircleFilled(P(x, y), (float)r * k, ink, 0);
    }
    void O(double x, double y, double r, double wd) {
        if (ink & IM_COL32_A_MASK) dl->AddCircle(P(x, y), (float)r * k, ink, 0, std::max(1.0f, (float)wd * k));
    }
    void Ln(L v, double wd = 2.2) {
        Clear();
        Add(v);
        Stroke(wd, false);
    }
    void Lp(L v, double wd = 2.2) {
        Clear();
        Add(v);
        Stroke(wd, true);
    }
    void Ar(double x, double y, double r, double a0, double a1, double wd = 2.2) {
        Clear();
        Arc(x, y, r, a0, a1);
        Stroke(wd, false);
    }
    void Star(double x, double y, double r, double in, int n) {
        Clear();
        for (int i = 0; i < n * 2; ++i) {
            double a = (-90.0 + i * 180.0 / n) * kPi / 180.0, rr = i % 2 ? in : r;
            dl->PathLineTo(P(x + std::cos(a) * rr, y + std::sin(a) * rr));
        }
        Fill();
    }
};

void Mound(Pen& p) {
    p.Add({2, 20.5, 4.5, 12.5, 9, 6.5, 12, 4.6, 15, 6.5, 19.5, 12.5, 22, 20.5, 16.4, 20.5});
}

void Draw(Pen& p, char code) {
    switch (code) {
    case 'A':
        p.Clear();
        Mound(p);
        p.Arc(12, 20.5, 4.4, 0, -180);
        p.Add({7.6, 20.5});
        p.Fill();
        break;
    case 'B':
        p.Clear();
        p.Add({2, 20.5, 4.5, 12.5, 5.93, 10.6, 8, 12.2, 10, 10.6, 12, 12.2, 14, 10.6, 16, 12.2, 18.08, 10.6, 19.5, 12.5, 22, 20.5, 16.4, 20.5});
        p.Arc(12, 20.5, 4.4, 0, -180);
        p.Add({7.6, 20.5});
        p.Fill();
        p.F({7.13, 9, 9, 6.5, 12, 4.6, 15, 6.5, 16.88, 9, 16, 10.6, 14, 9, 12, 10.6, 10, 9, 8, 10.6});
        break;
    case 'C':
        p.F({2.4, 20.6, 4.8, 9.4, 19.2, 9.4, 21.6, 20.6, 14, 20.6, 14, 16.2, 10, 16.2, 10, 20.6});
        p.R(1.4, 6, 22.6, 8);
        p.Knock();
        p.R(8, 11.8, 16, 13.2);
        p.Paint();
        break;
    case 'D':
        p.F({1.5, 20.5, 1.5, 14.2, 5.5, 10.2, 9.5, 14.2, 9.5, 20.5, 6.8, 20.5, 6.8, 16.8, 4.2, 16.8, 4.2, 20.5});
        p.F({11, 20.5, 11, 12.2, 16.5, 6.7, 22, 12.2, 22, 20.5, 18.3, 20.5, 18.3, 15.2, 14.7, 15.2, 14.7, 20.5});
        break;
    case 'E':
        p.Clear();
        p.Arc(12, 8.6, 6, 180, 360);
        p.Add({18, 11.2, 16, 13.2, 16, 15.4, 8, 15.4, 8, 13.2, 6, 11.2});
        p.Fill();
        p.R(10.9, 16.8, 13.1, 22.2);
        p.Knock();
        p.D(9.6, 10.2, 1.7);
        p.D(14.4, 10.2, 1.7);
        p.Ln({10.7, 13.6, 10.7, 15.4}, 1);
        p.Ln({13.3, 13.6, 13.3, 15.4}, 1);
        p.Paint();
        break;
    case 'F':
        p.Clear();
        p.Arc(12, 10, 6.2, 180, 360);
        p.Fill();
        p.R(10.8, 2.2, 13.2, 4.6);
        p.F({5.4, 11.6, 18.6, 11.6, 17, 16.6, 7, 16.6});
        p.Knock();
        p.D(12, 7.6, 1.9);
        p.Paint();
        p.Ln({2, 20.4, 4.4, 18.8, 6.8, 20.4, 9.2, 18.8, 11.6, 20.4, 14, 18.8, 16.4, 20.4, 18.8, 18.8, 21.2, 20.4, 22.4, 19.6}, 1.8);
        break;
    case 'G':
        p.Turn(-16);
        p.F({2.4, 10.2, 10.4, 10.2, 12, 13, 13.6, 10.2, 21.6, 10.2, 18.4, 16.4, 5.6, 16.4});
        p.Ln({7.6, 10.2, 7.6, 2.6}, 2);
        p.F({7.6, 2.8, 13, 4.6, 7.6, 7.2});
        p.Turn(0);
        p.Ln({1.6, 21.2, 4, 19.8, 6.4, 21.2, 8.8, 19.8, 11.2, 21.2, 13.6, 19.8, 16, 21.2, 18.4, 19.8, 20.8, 21.2, 22.4, 20.3}, 1.8);
        break;
    case 'H':
        p.Clear();
        p.Arc(9.4, 18.4, 7.6, 180, 360);
        p.Fill();
        p.R(16.4, 14.6, 18.4, 16.4);
        p.Clear();
        p.Arc(19.8, 18.4, 2.8, 180, 360);
        p.Fill();
        p.R(1.4, 19.8, 22.6, 21.6);
        p.Knock();
        p.D(5.8, 15.6, 1.3);
        p.D(9.4, 14, 1.3);
        p.D(13, 15.6, 1.3);
        p.Paint();
        break;
    case 'I':
        p.Lp({12, 3, 21.4, 20.4, 2.6, 20.4}, 2.4);
        p.F({12, 9, 14.6, 13.4, 12, 17.8, 9.4, 13.4});
        break;
    case 'J':
        p.Clear();
        p.Add({4.6, 21.4});
        p.Arc(12, 12, 7.4, 180, 360);
        p.Add({19.4, 21.4});
        p.Stroke(3, false);
        p.D(12, 15.4, 2.6);
        break;
    case 'K':
        p.Ln({5.6, 2.4, 5.6, 21.8}, 2.4);
        p.F({6.6, 3.4, 20.2, 3.4, 16.6, 7.9, 20.2, 12.4, 6.6, 12.4});
        break;
    case 'L':
        p.Ln({12, 10.4, 7.6, 21.6});
        p.Ln({12, 10.4, 16.4, 21.6});
        p.Ln({9.2, 17.6, 14.8, 17.6});
        p.D(12, 8.2, 2.4);
        p.Ar(12, 8.2, 5.4, -45, 45, 2);
        p.Ar(12, 8.2, 5.4, 135, 225, 2);
        p.Ar(12, 8.2, 9, -35, 35, 2);
        p.Ar(12, 8.2, 9, 145, 215, 2);
        break;
    case 'M':
        p.Ln({8.4, 9, 8.4, 5, 15.6, 5, 15.6, 9});
        p.Rr(3, 9.2, 21, 20.8, 2);
        p.Knock();
        p.D(12, 15, 3.2);
        p.Paint();
        p.D(12, 15, 1.4);
        break;
    case 'N':
        p.Rr(3, 3, 21, 21, 1.2);
        p.Knock();
        p.Lp({6, 6, 18, 6, 18, 18, 6, 18}, 1.5);
        p.Ln({6, 18, 18, 6}, 1.5);
        p.Paint();
        break;
    case 'O':
        p.Rr(6, 2.4, 18, 21.6, 1.4);
        p.Knock();
        p.R(8.6, 5, 15.4, 6.4);
        p.R(8.6, 7.8, 15.4, 9.2);
        p.R(8.6, 10.6, 15.4, 12);
        p.R(13.8, 14.6, 15.6, 18);
        p.Paint();
        break;
    case 'P':
        p.F({12, 2, 15.2, 6.4, 15.2, 17.8, 12, 21.6, 8.8, 17.8, 8.8, 6.4});
        p.F({7.2, 20.6, 4, 20.6, 2.6, 15, 4.4, 10.6, 7.2, 12.4});
        p.F({16.8, 20.6, 20, 20.6, 21.4, 15, 19.6, 10.6, 16.8, 12.4});
        break;
    case 'Q':
        p.Rr(2.4, 3.4, 21.6, 16.4, 1.6);
        p.R(10.6, 16, 13.4, 19.6);
        p.Rr(7, 19.2, 17, 21, 0.9);
        p.Knock();
        p.Ln({6.2, 7.2, 9.2, 9.9, 6.2, 12.6}, 1.6);
        p.R(10.8, 11.8, 15.6, 13.2);
        p.Paint();
        break;
    case 'R':
        p.Rr(2.4, 10.2, 19.6, 18.2, 4);
        p.F({7.8, 10.6, 8.8, 6, 13.8, 6, 14.8, 10.6});
        p.Ln({11.4, 6, 11.4, 2.8, 14.4, 2.8}, 1.8);
        p.F({19, 14.2, 22.4, 10.6, 22.4, 17.8});
        p.Knock();
        p.D(7, 14.2, 1.3);
        p.D(11, 14.2, 1.3);
        p.D(15, 14.2, 1.3);
        p.Paint();
        break;
    case 'S':
        p.F({8.4, 21.4, 9.8, 11.8, 14.2, 11.8, 15.6, 21.4});
        p.D(12, 8.2, 2.9);
        p.Ln({3.2, 8.2, 6.2, 8.2}, 2);
        p.Ln({17.8, 8.2, 20.8, 8.2}, 2);
        p.Ln({5, 2.6, 7.2, 4.6}, 2);
        p.Ln({19, 2.6, 16.8, 4.6}, 2);
        p.Knock();
        p.R(8.8, 15.4, 15.2, 16.8);
        p.Paint();
        break;
    case 'T':
        p.Rr(2.4, 4.8, 21.6, 9.2, 1);
        p.Rr(3.8, 10.8, 20.2, 21, 1);
        p.Knock();
        p.R(9, 13.4, 15, 15.2);
        p.Paint();
        break;
    case 'U':
        p.R(10.8, 2, 13.2, 21.8);
        p.R(8.4, 20.4, 15.6, 22);
        p.F({3.6, 4.4, 17.4, 4.4, 20.6, 7.6, 17.4, 10.8, 3.6, 10.8});
        p.F({20.4, 12.6, 6.6, 12.6, 3.4, 15.8, 6.6, 19, 20.4, 19});
        break;
    case 'V':
        p.F({6.9, 7.6, 4.2, 6.2, 2.4, 2, 1.8, 6.8, 3.8, 9.2, 6.2, 9.8});
        p.F({17.1, 7.6, 19.8, 6.2, 21.6, 2, 22.2, 6.8, 20.2, 9.2, 17.8, 9.8});
        p.Clear();
        p.Arc(12, 11.2, 6.4, 180, 360);
        p.Add({18.4, 13.6, 16.4, 16.6, 16, 20.6, 8, 20.6, 7.6, 16.6, 5.6, 13.6});
        p.Fill();
        p.Knock();
        p.F({8.4, 11.2, 11.2, 12.6, 10.6, 14.6, 8.2, 13.8});
        p.F({15.6, 11.2, 12.8, 12.6, 13.4, 14.6, 15.8, 13.8});
        p.F({12, 15.4, 13, 17.2, 11, 17.2});
        p.Ln({10.6, 18.6, 10.6, 20.6}, 1);
        p.Ln({13.4, 18.6, 13.4, 20.6}, 1);
        p.Paint();
        break;
    case 'W':
        p.D(12, 7.2, 4.4);
        p.Clear();
        p.Arc(12, 21.6, 8.2, 180, 360);
        p.Fill();
        break;
    case 'X':
        p.Rr(3, 4.6, 21, 10.6, 4, ImDrawFlags_RoundCornersTop);
        p.Rr(3, 12, 21, 20.6, 1);
        p.Rr(10.2, 8.8, 13.8, 14.6, 0.8);
        p.Knock();
        p.D(12, 11.2, 0.9);
        p.Paint();
        break;
    case 'Y':
        p.F({7, 4, 17, 4, 21.6, 8.8, 2.4, 8.8});
        p.F({2.4, 10.4, 21.6, 10.4, 12, 21.4});
        break;
    case 'Z':
        p.F({2.4, 12, 12, 3.4, 21.6, 12, 19, 12, 19, 21, 14, 21, 14, 15.4, 10, 15.4, 10, 21, 5, 21, 5, 12});
        p.R(15.6, 4.6, 18, 9);
        break;
    case 'a':
        p.Rr(3, 6, 21, 10.6, 0.8);
        p.F({4.6, 10.6, 10.6, 10.6, 9.4, 15.4, 8.8, 20.8, 3.4, 20.8, 4.6, 15.2});
        p.Ln({9.9, 10.6, 9.9, 14.4, 13.8, 14.4, 14.6, 10.6}, 1.8);
        p.R(18, 4.4, 19.6, 6.2);
        break;
    case 'b':
        p.F({2.4, 21, 2.4, 9.6, 12, 3.4, 21.6, 9.6, 21.6, 21});
        p.Knock();
        p.R(6.2, 12.4, 17.8, 21.2);
        p.Paint();
        p.R(7.6, 13.8, 16.4, 15.2);
        p.R(7.6, 16.4, 16.4, 17.8);
        p.R(7.6, 19, 16.4, 20.4);
        break;
    case 'c':
        p.F({8.2, 3.4, 2.2, 6.6, 4.2, 11.6, 6.6, 10.6, 6.6, 20.8, 17.4, 20.8, 17.4, 10.6, 19.8, 11.6, 21.8, 6.6, 15.8, 3.4, 14.4, 5.2, 12, 5.9, 9.6,
             5.2});
        break;
    case 'd':
        p.F({12, 2, 20.4, 5.2, 20.4, 11, 19.4, 15.2, 16.6, 18.8, 12, 21.8, 7.4, 18.8, 4.6, 15.2, 3.6, 11, 3.6, 5.2});
        p.Knock();
        p.F({10.6, 7.2, 13.4, 7.2, 13.4, 10.2, 16.4, 10.2, 16.4, 13, 13.4, 13, 13.4, 16, 10.6, 16, 10.6, 13, 7.6, 13, 7.6, 10.2, 10.6, 10.2});
        p.Paint();
        break;
    case 'e':
        p.Rr(3, 3, 21, 21, 3);
        p.Knock();
        p.F({10.2, 6.2, 13.8, 6.2, 13.8, 10.2, 17.8, 10.2, 17.8, 13.8, 13.8, 13.8, 13.8, 17.8, 10.2, 17.8, 10.2, 13.8, 6.2, 13.8, 6.2, 10.2, 10.2,
             10.2});
        p.Paint();
        break;
    case 'f':
        p.F({12, 2, 14.6, 4.2, 19.6, 3.8, 20.4, 8.8, 18.8, 14.2, 12, 22, 5.2, 14.2, 3.6, 8.8, 4.4, 3.8, 9.4, 4.2});
        p.Knock();
        p.Star(12, 11.4, 5, 2.1, 5);
        p.Paint();
        break;
    case 'g':
        p.Turn(45);
        p.F({12, 1.6, 13.3, 3.2, 13.5, 9, 21.8, 13.6, 21.8, 15.6, 13.5, 13.2, 13.3, 18.2, 16.2, 20.2, 16.2, 21.8, 12, 20.8, 7.8, 21.8, 7.8, 20.2,
             10.7, 18.2, 10.5, 13.2, 2.2, 15.6, 2.2, 13.6, 10.5, 9, 10.7, 3.2});
        p.Turn(0);
        break;
    case 'h':
        p.O(12, 4.8, 2.2, 2);
        p.Ln({12, 7, 12, 20.8}, 2.4);
        p.Ln({7.6, 10.2, 16.4, 10.2}, 2.4);
        p.Ar(12, 12.6, 8, 25, 155, 2.4);
        p.F({21.8, 13.2, 17.6, 15.6, 21.2, 18.2});
        p.F({2.2, 13.2, 6.4, 15.6, 2.8, 18.2});
        break;
    case 'i':
        p.F({9.8, 17, 10.6, 6.2, 12, 2.6, 13.4, 6.2, 14.2, 17});
        p.Rr(6.8, 18.4, 17.2, 21.6, 0.6);
        break;
    case 'j':
        p.F({1.6, 20.6, 8.8, 7.4, 12.6, 13.8, 15.4, 9.8, 22.4, 20.6});
        p.D(18.6, 4.6, 2.4);
        break;
    case 'k':
        p.Lp({3.8, 3, 20.2, 3, 20.2, 21, 3.8, 21}, 2.2);
        p.Ln({8, 3, 8, 21}, 2.2);
        p.Ln({12, 3, 12, 21}, 2.2);
        p.Ln({16, 3, 16, 21}, 2.2);
        break;
    case 'l':
        p.O(12, 12, 9.4, 2.2);
        p.Star(12, 12.8, 6.6, 2.7, 5);
        break;
    case 'm':
        p.F({1.6, 14.4, 22.4, 14.4, 19.4, 20.6, 4.6, 20.6});
        p.R(3.6, 10.4, 8, 13.2);
        p.R(9, 10.4, 13.4, 13.2);
        p.R(6.3, 6.4, 10.7, 9.4);
        p.R(15.2, 5.6, 19.6, 13.2);
        p.Knock();
        p.R(16.2, 7, 18.6, 8.4);
        p.Paint();
        break;
    case 'n':
        p.Ln({6, 21, 6, 6.2});
        p.Ln({10.4, 21, 10.4, 6.2});
        p.Ln({6, 13.6, 10.4, 13.6}, 1.8);
        p.Ln({2.2, 6.2, 21.8, 6.2}, 2.4);
        p.R(5.4, 2.8, 11, 6.2);
        p.Ln({17.4, 6.2, 17.4, 10.8}, 1.4);
        p.R(14, 10.8, 20.8, 15.4);
        p.Ln({3.4, 21, 13, 21});
        break;
    case 'o':
        p.R(2.4, 11.4, 7.8, 21);
        p.R(9.2, 4.8, 14.8, 21);
        p.R(16.2, 12.8, 21.6, 21);
        p.Knock();
        p.R(4.3, 13.8, 5.9, 15.4);
        p.R(4.3, 17, 5.9, 18.6);
        p.R(11.2, 7.6, 12.8, 9.2);
        p.R(11.2, 11, 12.8, 12.6);
        p.R(11.2, 14.4, 12.8, 16);
        p.R(18.1, 15.4, 19.7, 17);
        p.Paint();
        break;
    case 'p':
        p.Ln({12, 5, 9.8, 2}, 1.6);
        p.Ln({12, 5, 14.2, 2}, 1.6);
        p.F({12, 4, 22, 20.6, 14.8, 20.6, 12, 13, 9.2, 20.6, 2, 20.6});
        break;
    case 'q':
        p.F({3, 3, 12.6, 3, 21.2, 11.6, 11.6, 21.2, 3, 12.6});
        p.Knock();
        p.D(7.8, 7.8, 2);
        p.Paint();
        break;
    case 'r':
        p.Clear();
        p.Add({2, 4.4, 22, 4.4, 22, 8.6});
        p.Arc(19.5, 8.6, 2.5, 0, 180);
        p.Arc(14.5, 8.6, 2.5, 0, 180);
        p.Arc(9.5, 8.6, 2.5, 0, 180);
        p.Arc(4.5, 8.6, 2.5, 0, 180);
        p.Fill();
        p.R(3.4, 12.6, 20.6, 21);
        p.Knock();
        p.R(13.6, 15, 17.8, 21.2);
        p.R(6, 15, 10.8, 18.6);
        p.Paint();
        break;
    case 's':
        p.F({12, 2.2, 20.4, 7.1, 20.4, 16.9, 12, 21.8, 3.6, 16.9, 3.6, 7.1});
        p.Knock();
        p.F({12, 7, 17, 12, 12, 17, 7, 12});
        p.Paint();
        p.D(12, 12, 2.2);
        break;
    case 't':
        p.F({7.2, 3, 9.8, 4.6, 11, 6.6, 13, 6.6, 14.2, 4.6, 16.8, 3, 21.2, 6.2, 19.2, 11.2, 18.6, 19.6, 12, 21.8, 5.4, 19.6, 4.8, 11.2, 2.8, 6.2});
        p.Knock();
        p.Ln({12, 7.6, 12, 21}, 1.3);
        p.Ln({6.4, 13.4, 17.6, 13.4}, 1.3);
        p.Paint();
        break;
    case 'u':
        p.Rr(6.4, 8.6, 17.6, 21.6, 1.6);
        p.Ln({15, 8.6, 15, 3.8}, 2);
        p.Ar(15, 3.8, 3.2, -80, 10, 1.6);
        p.Ar(15, 3.8, 6, -70, 5, 1.6);
        p.Knock();
        p.Rr(8.6, 10.8, 15.4, 15.6, 0.6);
        p.D(10, 18.6, 1);
        p.D(14, 18.6, 1);
        p.Paint();
        break;
    case 'v':
        p.Rr(2.4, 5.6, 21.6, 18.4, 1.8);
        p.Knock();
        p.R(5.4, 8.8, 10.2, 13.4);
        p.R(12.6, 9.2, 18.6, 10.6);
        p.R(12.6, 12, 16.8, 13.4);
        p.R(5.4, 15, 18.6, 16.2);
        p.Paint();
        break;
    case 'w':
        p.Ln({8.8, 9.8, 8.8, 5.6, 15.2, 5.6, 15.2, 9.8});
        p.Rr(2.6, 9.8, 21.4, 20.8, 1.2);
        p.Knock();
        p.R(2.6, 13.2, 21.4, 14.4);
        p.Paint();
        p.R(10.2, 11.8, 13.8, 15.8);
        break;
    case 'x':
        p.F({12, 1.6, 22.4, 12, 12, 22.4, 1.6, 12});
        p.Knock();
        p.Ln({6.6, 12, 14, 12}, 2.2);
        p.F({12.6, 7.8, 17.4, 12, 12.6, 16.2});
        p.Paint();
        break;
    case 'y':
        p.Rr(6, 6, 18, 18, 1.6);
        for (double v : {9.0, 12.0, 15.0}) {
            p.Ln({v, 2.4, v, 6}, 1.6);
            p.Ln({v, 18, v, 21.6}, 1.6);
            p.Ln({2.4, v, 6, v}, 1.6);
            p.Ln({18, v, 21.6, v}, 1.6);
        }
        p.Knock();
        p.R(9.4, 9.4, 14.6, 14.6);
        p.Paint();
        p.R(10.9, 10.9, 13.1, 13.1);
        break;
    case 'z':
        p.R(5, 2.2, 19, 21.8);
        p.Knock();
        for (double y : {5.0, 8.8, 12.6}) {
            p.R(7.6, y, 10.2, y + 2.2);
            p.R(13.8, y, 16.4, y + 2.2);
        }
        p.R(10.4, 17, 13.6, 22);
        p.Paint();
        break;
    case '0':
        p.R(3.4, 2.8, 20.6, 6.2);
        p.R(3.4, 6.2, 5.8, 21.2);
        p.R(18.2, 6.2, 20.6, 21.2);
        p.R(3.4, 19, 20.6, 21.2);
        p.F({10.2, 7.4, 13.8, 7.4, 12, 10.4});
        p.Rr(8.2, 12.8, 15.8, 17.6, 0.8);
        break;
    case '1':
        p.Clear();
        p.Arc(12, 9.4, 7, 150, 390);
        p.Add({12, 22.2});
        p.Fill();
        p.Knock();
        p.D(12, 9.4, 2.6);
        p.Paint();
        break;
    case '2':
        p.F({12, 1.6, 22.4, 12, 12, 22.4, 1.6, 12});
        p.Knock();
        p.R(10.9, 6.4, 13.1, 13.6);
        p.D(12, 16.8, 1.4);
        p.Paint();
        break;
    case '3':
        p.Turn(45);
        p.F({12, 1.4, 14, 4.2, 14, 14.6, 10, 14.6, 10, 4.2});
        p.F({6.4, 15.6, 17.6, 15.6, 17.6, 17.6, 6.4, 17.6});
        p.F({11, 17.6, 13, 17.6, 13, 21, 11, 21});
        p.D(12, 22, 1.5);
        p.Turn(0);
        break;
    case '4':
        p.Ar(4.6, 12, 10.4, -58, 58, 2.6);
        p.Ln({10.11, 3.18, 6.4, 12, 10.11, 20.82}, 1.2);
        p.Ln({5, 12, 19, 12}, 1.6);
        p.F({22.6, 12, 18.4, 9.4, 18.4, 14.6});
        p.Ln({5, 12, 3, 9.8}, 1.4);
        p.Ln({5, 12, 3, 14.2}, 1.4);
        break;
    case '5':
        p.Clear();
        p.Add({1.6, 16.6, 2, 12.8, 6, 11.6, 8.6, 7.4, 15.4, 7.4, 18.4, 11.6, 21.8, 12.6, 22.4, 16.6, 20.3, 16.6});
        p.Arc(17, 16.6, 3.3, 0, -180);
        p.Add({10.3, 16.6});
        p.Arc(7, 16.6, 3.3, 0, -180);
        p.Fill();
        p.D(7, 16.8, 2.3);
        p.D(17, 16.8, 2.3);
        p.Knock();
        p.F({9.3, 8.8, 11.6, 8.8, 11.6, 11.4, 7.4, 11.4});
        p.F({12.6, 8.8, 14.7, 8.8, 16.9, 11.4, 12.6, 11.4});
        p.Paint();
        break;
    default:
        p.D(12, 12, 6);
        break;
    }
}

struct TintRow {
    char code;
    unsigned char r, g, b;
};

const TintRow kTints[] = {
    {'A', 222, 180, 120}, {'B', 190, 226, 255}, {'C', 90, 196, 255},  {'D', 236, 222, 140}, {'E', 255, 100, 100}, {'F', 255, 152, 64},
    {'G', 232, 196, 120}, {'H', 120, 220, 140}, {'I', 80, 226, 206},  {'J', 176, 142, 255}, {'K', 255, 104, 124}, {'L', 255, 104, 124},
    {'M', 236, 236, 240}, {'N', 242, 200, 90},  {'O', 90, 196, 255},  {'P', 190, 140, 255}, {'Q', 120, 226, 150}, {'R', 255, 200, 90},
    {'S', 255, 152, 64},  {'T', 242, 200, 90},  {'U', 255, 104, 124}, {'V', 255, 152, 64},  {'W', 120, 220, 140}, {'X', 242, 200, 90},
    {'Y', 190, 140, 255}, {'Z', 120, 220, 140}, {'a', 255, 104, 124}, {'b', 242, 200, 90},  {'c', 190, 140, 255}, {'d', 90, 196, 255},
    {'e', 255, 120, 130}, {'f', 100, 160, 255}, {'g', 236, 236, 240}, {'h', 90, 196, 255},  {'i', 255, 152, 64},  {'j', 140, 210, 110},
    {'k', 200, 200, 212}, {'l', 160, 196, 110}, {'m', 232, 196, 120}, {'n', 242, 200, 90},  {'o', 200, 212, 232}, {'p', 236, 222, 140},
    {'q', 242, 200, 90},  {'r', 90, 196, 255},  {'s', 242, 200, 90},  {'t', 242, 200, 90},  {'u', 120, 226, 150}, {'v', 90, 196, 255},
    {'w', 232, 196, 120}, {'x', 80, 226, 206},  {'y', 120, 226, 150}, {'z', 120, 220, 140}, {'0', 190, 190, 204}, {'1', 255, 104, 124},
    {'2', 242, 200, 90},  {'3', 220, 222, 232}, {'4', 222, 180, 120}, {'5', 236, 236, 240},
};

ImU32 Col(const ImVec4& c, float a) {
    return ImGui::GetColorU32(ImVec4(c.x, c.y, c.z, c.w * a));
}

ImVec4 Gray(const ImVec4& t, float found) {
    if (found <= 0) return t;
    ImVec4 g(0.42f, 0.44f, 0.48f, t.w);
    return ImVec4(t.x + (g.x - t.x) * found, t.y + (g.y - t.y) * found, t.z + (g.z - t.z) * found, t.w);
}

ImVec4 Deep(const ImVec4& t) {
    return ImVec4(t.x * 0.84f, t.y * 0.84f, t.z * 0.84f, t.w);
}

void Mark(ImDrawList* dl, ImVec2 c, float r, const char* icon, const ImVec4& fill, float a) {
    if (!icon) return;
    ImU32 ink = ImGui::GetColorU32(ImVec4(0.99f, 0.98f, 0.96f, a));
    if (IsPicto(icon)) Picto(dl, c, r * 1.55f, ink, icon, Col(fill, a));
    else Icon(dl, c, r * 1.15f, ink, icon);
}

void Tick(ImDrawList* dl, ImVec2 c, float r) {
    dl->AddCircleFilled(c, r + std::max(1.0f, S(1.5f)), Bg(1.0f), 16);
    dl->AddCircleFilled(c, r, Good(), 16);
    Icon(dl, c, r * 1.5f, Black(0.85f), ICON_CHECK);
}

}

bool IsPicto(const char* icon) {
    return icon && icon[0] == '\x01' && icon[1];
}

void Picto(ImDrawList* dl, ImVec2 center, float size, ImU32 col, const char* icon, ImU32 cut) {
    if (!IsPicto(icon) || !dl || size <= 0) return;
    Pen p;
    p.dl = dl;
    p.c = center;
    p.k = size / 24.0f;
    p.col = col;
    p.cut = cut ? cut : Bg(1.0f);
    p.ink = col;
    Draw(p, icon[1]);
    dl->PathClear();
}

bool PictoTint(const char* icon, ImVec4& out) {
    if (!IsPicto(icon)) return false;
    for (const TintRow& t : kTints)
        if (t.code == icon[1]) {
            out = ImVec4(t.r / 255.0f, t.g / 255.0f, t.b / 255.0f, 1.0f);
            return true;
        }
    return false;
}

void MapPip(ImDrawList* dl, ImVec2 c, float r, const ImVec4& tint, float found) {
    ImVec4 t = Deep(Gray(tint, found));
    float a = tint.w * (1.0f - found * 0.3f);
    dl->AddCircleFilled(c, r + std::max(1.0f, S(1.2f)), Black(0.6f * a), 20);
    dl->AddCircleFilled(c, r, Col(t, a), 20);
}

void MapBadge(ImDrawList* dl, ImVec2 c, float r, const ImVec4& tint, const char* icon, float found) {
    ImVec4 t = Deep(Gray(tint, found));
    float a = tint.w * (1.0f - found * 0.3f);
    dl->AddCircleFilled(c, r, Col(t, a), 32);
    Mark(dl, c, r, icon, ImVec4(t.x, t.y, t.z, 1.0f), a);
    if (found > 0) Tick(dl, ImVec2(c.x + r * 0.78f, c.y - r * 0.78f), std::max(S(5), r * 0.42f));
}

ImVec2 MapPinHead(ImVec2 tip, float r) {
    return ImVec2(tip.x, tip.y - r * 1.75f);
}

void MapPin(ImDrawList* dl, ImVec2 tip, float r, const ImVec4& tint, const char* icon, float found) {
    ImVec4 t = Deep(Gray(tint, found));
    float a = tint.w * (1.0f - found * 0.35f);
    ImVec2 hc = MapPinHead(tip, r);
    float h = tip.y - hc.y;
    float beta = std::acos(std::clamp(r / h, 0.0f, 1.0f)) * 180.0f / kPi;
    dl->AddEllipseFilled(ImVec2(tip.x, tip.y), ImVec2(r * 0.55f, r * 0.2f), Black(0.4f * a));
    ImVector<ImVec2> pts;
    double a0 = 90.0 - beta, a1 = -270.0 + beta;
    int n = 40;
    for (int i = 0; i <= n; ++i) {
        double ang = (a0 + (a1 - a0) * i / n) * kPi / 180.0;
        pts.push_back(ImVec2(hc.x + (float)std::cos(ang) * r, hc.y + (float)std::sin(ang) * r));
    }
    pts.push_back(tip);
    Wind(pts);
    dl->AddConcavePolyFilled(pts.Data, pts.Size, Col(t, a));
    dl->AddPolyline(pts.Data, pts.Size, Col(ImVec4(t.x * 0.55f, t.y * 0.55f, t.z * 0.55f, 1.0f), 0.9f * a), std::max(1.0f, S(1)), ImDrawFlags_Closed);
    Mark(dl, hc, r, icon, ImVec4(t.x, t.y, t.z, 1.0f), a);
    if (found > 0) Tick(dl, ImVec2(hc.x + r * 0.8f, hc.y - r * 0.8f), std::max(S(5), r * 0.42f));
}

}
