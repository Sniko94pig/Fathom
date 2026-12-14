#include "ui/ui.h"
#include "ui/icons.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace ui {

namespace {

constexpr float kPi = 3.14159265f;
using L = std::initializer_list<double>;

struct Pen {
    ImDrawList* dl;
    ImVec2 c;
    float k = 1, w = 1, cs = 1, sn = 0;
    ImU32 ln = 0, fl = 0;

    ImVec2 P(double x, double y) const {
        float dx = (float)x - 12.0f, dy = (float)y - 12.0f;
        return ImVec2(c.x + (dx * cs - dy * sn) * k, c.y + (dx * sn + dy * cs) * k);
    }
    void Turn(float deg) {
        cs = std::cos(deg * kPi / 180.0f);
        sn = std::sin(deg * kPi / 180.0f);
    }
    void Clear() { dl->PathClear(); }
    void Add(L v) {
        for (auto it = v.begin(); it != v.end() && it + 1 != v.end(); it += 2) dl->PathLineTo(P(it[0], it[1]));
    }
    void Arc(double x, double y, double r, double a0, double a1) {
        int n = std::clamp((int)(std::fabs(a1 - a0) / 10.0) + 2, 3, 48);
        for (int i = 0; i <= n; ++i) {
            double a = (a0 + (a1 - a0) * i / n) * kPi / 180.0;
            dl->PathLineTo(P(x + std::cos(a) * r, y + std::sin(a) * r));
        }
    }
    void Wind() {
        ImVector<ImVec2>& p = dl->_Path;
        float area = 0;
        for (int i = 0; i < p.Size; ++i) {
            const ImVec2& a = p[i];
            const ImVec2& b = p[(i + 1) % p.Size];
            area += a.x * b.y - b.x * a.y;
        }
        if (area < 0)
            for (int i = 0, j = p.Size - 1; i < j; ++i, --j) std::swap(p[i], p[j]);
    }
    void Fill(ImU32 col) {
        if (dl->_Path.Size < 3) return;
        Wind();
        dl->AddConcavePolyFilled(dl->_Path.Data, dl->_Path.Size, col);
    }
    void Close() {
        Fill(fl);
        dl->PathStroke(ln, w, ImDrawFlags_Closed);
    }
    void Open() { dl->PathStroke(ln, w, 0); }
    void Outline() { dl->PathStroke(ln, w, ImDrawFlags_Closed); }
    void Solid() {
        Fill(ln);
        dl->PathClear();
    }
    void Shape(L v) {
        Clear();
        Add(v);
        Close();
    }
    void Line(L v) {
        Clear();
        Add(v);
        Open();
    }
    void Loop(L v) {
        Clear();
        Add(v);
        Outline();
    }
    void Solid(L v) {
        Clear();
        Add(v);
        Solid();
    }
    void Box(double x0, double y0, double x1, double y1) { Shape({x0, y0, x1, y0, x1, y1, x0, y1}); }
    void Block(double x0, double y0, double x1, double y1) { Solid({x0, y0, x1, y0, x1, y1, x0, y1}); }
    void Round(double x, double y, double r) {
        Clear();
        Arc(x, y, r, 0, 360);
        dl->_Path.pop_back();
    }
    void Disc(double x, double y, double r) {
        Round(x, y, r);
        Close();
    }
    void Ring(double x, double y, double r) {
        Round(x, y, r);
        Outline();
    }
    void Dot(double x, double y, double r) {
        Round(x, y, r);
        Solid();
    }
    void Bow(double x, double y, double r, double a0, double a1) {
        Clear();
        Arc(x, y, r, a0, a1);
        Open();
    }
    void Star(double x, double y, double r, double in, int n) {
        Clear();
        for (int i = 0; i < n * 2; ++i) {
            double a = (-90.0 + i * 180.0 / n) * kPi / 180.0, rr = i % 2 ? in : r;
            dl->PathLineTo(P(x + std::cos(a) * rr, y + std::sin(a) * rr));
        }
        Solid();
    }
};

void Cave(Pen& p) {
    p.Clear();
    p.Add({1.8, 20, 2.8, 15.6, 4.8, 12.6, 6, 9.4, 8.8, 7.4, 10.8, 5, 14, 5.6, 16.4, 7, 18.8, 8.8, 20.4, 12.6, 21.2, 15.8, 22.2, 20, 16.4, 20});
    p.Arc(12, 16.2, 4.4, 0, -180);
    p.Add({7.6, 20});
    p.Close();
}

void Draw(Pen& p, char code) {
    switch (code) {
    case 'A':
        Cave(p);
        p.Line({4.2, 17.6, 5.4, 15.4});
        p.Line({18.4, 13.6, 19.4, 16});
        break;
    case 'B':
        Cave(p);
        p.Solid({6, 9.4, 8.8, 7.4, 10.8, 5, 14, 5.6, 16.4, 7, 18.8, 8.8, 19.6, 10.7, 17.4, 11.6, 15.4, 9.6, 13.2, 11.4, 11, 9.8, 8.6, 11.6, 5.4, 10.8});
        break;
    case 'C':
        p.Line({1.4, 20.6, 22.6, 20.6});
        p.Box(2.4, 6.8, 21.6, 9.4);
        p.Box(4, 9.4, 20, 20.6);
        p.Ring(12, 15.2, 3.6);
        p.Line({12, 11.6, 12, 18.8});
        p.Line({8.4, 15.2, 15.6, 15.2});
        break;
    case 'D':
        p.Shape({1.8, 20.5, 1.8, 14.2, 5.6, 10.4, 9.4, 14.2, 9.4, 20.5});
        p.Shape({10.6, 20.5, 10.6, 12.2, 16.2, 6.6, 21.8, 12.2, 21.8, 20.5});
        p.Line({4.4, 20.5, 4.4, 16.6, 6.8, 16.6, 6.8, 20.5});
        p.Line({14.4, 20.5, 14.4, 15.2, 18, 15.2, 18, 20.5});
        p.Line({0.8, 20.5, 23.2, 20.5});
        break;
    case 'E':
        p.Line({12, 12.6, 12, 22});
        p.Line({4.8, 15.4, 19.2, 15.4});
        p.Line({6.2, 15.4, 6.2, 19});
        p.Line({17.8, 15.4, 17.8, 19});
        p.Clear();
        p.Arc(12, 7.4, 4.6, 145, 395);
        p.Add({14.6, 10.8, 14.6, 12.6, 9.4, 12.6, 9.4, 10.8});
        p.Close();
        p.Dot(10.2, 7.8, 1.3);
        p.Dot(13.8, 7.8, 1.3);
        break;
    case 'F':
        p.Clear();
        p.Arc(12, 8.4, 5.6, 180, 360);
        p.Add({17.6, 15.6, 16, 18.4, 8, 18.4, 6.4, 15.6});
        p.Close();
        p.Box(4.2, 12.6, 19.8, 15.6);
        p.Ring(12, 8.6, 2.2);
        p.Line({10.4, 2.4, 13.6, 2.4});
        p.Line({1.2, 21.8, 3.6, 20.4, 6, 21.8, 8.4, 20.4, 10.8, 21.8, 13.2, 20.4, 15.6, 21.8, 18, 20.4, 20.4, 21.8, 22.8, 20.4});
        break;
    case 'G':
        p.Line({1, 21.4, 23, 21.4});
        p.Shape({1.8, 12.8, 10.8, 12.8, 9.6, 14.8, 11.2, 16.4, 9.8, 19.6, 5, 19.6});
        p.Shape({13.2, 13.8, 22, 10.2, 20.6, 16, 16.6, 19.4, 12.6, 17.4, 14.2, 15.8});
        p.Line({5.4, 12.8, 7.6, 5.6, 10.6, 7.6, 7, 8.6});
        break;
    case 'H':
        p.Line({1.6, 20, 22.4, 20});
        p.Line({4.6, 12.6, 3.6, 20});
        p.Line({13.4, 12.6, 14.4, 20});
        p.Line({19.4, 13.4, 19.4, 20});
        p.Clear();
        p.Arc(9, 12.6, 6.2, 180, 360);
        p.Close();
        p.Line({4.6, 8.6, 13.4, 8.6});
        p.Box(15.2, 9.4, 21.8, 13.4);
        break;
    case 'I':
        p.Shape({12, 2.8, 21.6, 20.6, 2.4, 20.6});
        p.Shape({12, 9.6, 15, 14.4, 12, 19.2, 9, 14.4});
        p.Dot(12, 14.4, 1.3);
        break;
    case 'J':
        p.Clear();
        p.Arc(12, 11, 8.4, 180, 360);
        p.Add({20.4, 21.2, 16.4, 21.2});
        p.Arc(12, 11.6, 4.4, 360, 180);
        p.Add({7.6, 21.2, 3.6, 21.2});
        p.Close();
        p.Dot(12, 16.2, 2.4);
        p.Line({12, 10.4, 12, 11.6});
        break;
    case 'K':
        p.Line({5.6, 21.6, 5.6, 2.6});
        p.Shape({5.6, 3.4, 19.6, 3.4, 16.2, 7.8, 19.6, 12.2, 5.6, 12.2});
        p.Line({2.4, 21.6, 8.8, 21.6});
        break;
    case 'L':
        p.Line({12, 10.6, 7.8, 21.6});
        p.Line({12, 10.6, 16.2, 21.6});
        p.Line({9.4, 17.4, 14.6, 17.4});
        p.Dot(12, 8.6, 2);
        p.Bow(12, 8.6, 4.8, 140, 220);
        p.Bow(12, 8.6, 4.8, -40, 40);
        p.Bow(12, 8.6, 8.6, 148, 212);
        p.Bow(12, 8.6, 8.6, -32, 32);
        break;
    case 'M':
        p.Line({8.8, 8.2, 8.8, 4.6, 15.2, 4.6, 15.2, 8.2});
        p.Box(3.4, 8.2, 20.6, 20.4);
        p.Line({3.4, 11.4, 20.6, 11.4});
        p.Ring(12, 15.8, 2.6);
        p.Dot(12, 15.8, 0.9);
        break;
    case 'N':
        p.Box(2.8, 4.6, 21.2, 19.6);
        p.Line({2.8, 8.2, 21.2, 8.2});
        p.Line({2.8, 16, 21.2, 16});
        p.Line({3.6, 15.4, 20.4, 8.8});
        break;
    case 'O':
        p.Box(5.8, 2.4, 18.2, 21.6);
        p.Line({8.8, 5.6, 15.2, 5.6});
        p.Line({8.8, 7.9, 15.2, 7.9});
        p.Line({8.8, 10.2, 15.2, 10.2});
        p.Line({15.2, 13.2, 15.2, 16.6});
        break;
    case 'P':
        p.Shape({8.8, 20.4, 4.4, 20.4, 3, 14.6, 5, 10.4, 8.8, 12.6});
        p.Shape({15.2, 20.4, 19.6, 20.4, 21, 15.2, 19.4, 11, 15.2, 13});
        p.Shape({12, 2.2, 15.2, 6.8, 15.2, 17.8, 12, 20.6, 8.8, 17.8, 8.8, 6.8});
        p.Line({12, 6.6, 12, 17.4});
        break;
    case 'Q':
        p.Box(2.6, 3.6, 21.4, 16.2);
        p.Line({6.4, 7.4, 9.2, 9.9, 6.4, 12.4});
        p.Line({10.8, 12.4, 15.4, 12.4});
        p.Line({12, 16.2, 12, 19.8});
        p.Line({7.4, 20.2, 16.6, 20.2});
        break;
    case 'R':
        p.Shape({8, 10.2, 8.8, 6.6, 13.4, 6.6, 14.2, 10.2});
        p.Line({11.2, 6.6, 11.2, 3.4, 13.8, 3.4});
        p.Clear();
        p.Arc(7.2, 14.2, 4, 90, 270);
        p.Arc(16, 14.2, 4, -90, 90);
        p.Close();
        p.Line({20, 14.2, 22.2, 14.2});
        p.Line({22.2, 11.6, 22.2, 16.8});
        p.Dot(7.8, 14.2, 1.1);
        p.Dot(11.6, 14.2, 1.1);
        p.Dot(15.4, 14.2, 1.1);
        break;
    case 'S':
        p.Shape({7.8, 20.6, 9.2, 11.2, 14.8, 11.2, 16.2, 20.6});
        p.Line({8.6, 15.8, 15.4, 15.8});
        p.Dot(12, 8.2, 2.5);
        p.Line({12, 1.6, 12, 3.4});
        p.Line({6, 4.2, 7.4, 5.4});
        p.Line({18, 4.2, 16.6, 5.4});
        p.Line({4.2, 8.6, 6.2, 8.6});
        p.Line({19.8, 8.6, 17.8, 8.6});
        break;
    case 'T':
        p.Box(3.6, 9.6, 20.4, 20.4);
        p.Box(2.6, 5.6, 21.4, 9.6);
        p.Line({8, 13.4, 16, 13.4});
        p.Line({8, 16.6, 13.2, 16.6});
        break;
    case 'U':
        p.Line({11, 2.2, 11, 5});
        p.Line({11, 10.2, 11, 12});
        p.Line({11, 17.2, 11, 21.6});
        p.Line({7.8, 21.6, 14.2, 21.6});
        p.Shape({4.4, 5, 17.6, 5, 20.4, 7.6, 17.6, 10.2, 4.4, 10.2});
        p.Shape({19.6, 12, 6.4, 12, 3.6, 14.6, 6.4, 17.2, 19.6, 17.2});
        break;
    case 'V':
        p.Shape({6.92, 7.44, 4.2, 6.1, 2.4, 2, 1.8, 6.6, 3.8, 8.9, 6.01, 9.4});
        p.Shape({17.08, 7.44, 19.8, 6.1, 21.6, 2, 22.2, 6.6, 20.2, 8.9, 17.99, 9.4});
        p.Clear();
        p.Arc(12, 11, 6.2, 150, 390);
        p.Add({16.4, 17.6, 14.8, 20.4, 9.2, 20.4, 7.6, 17.6});
        p.Close();
        p.Solid({8.4, 10.8, 11.2, 12.4, 10.6, 14.6, 8.2, 13.6});
        p.Solid({15.6, 10.8, 12.8, 12.4, 13.4, 14.6, 15.8, 13.6});
        p.Solid({12, 15.2, 13, 17.2, 11, 17.2});
        p.Line({10.6, 18.4, 10.6, 20.4});
        p.Line({13.4, 18.4, 13.4, 20.4});
        break;
    case 'W':
        p.Disc(12, 7.6, 4.2);
        p.Clear();
        p.Arc(12, 21.6, 8.2, 180, 360);
        p.Close();
        break;
    case 'X':
        p.Shape({3, 11, 3, 8.4, 4.4, 5.2, 19.6, 5.2, 21, 8.4, 21, 11});
        p.Box(3, 11, 21, 20.4);
        p.Line({7.2, 5.2, 7.2, 20.4});
        p.Line({16.8, 5.2, 16.8, 20.4});
        p.Box(10.2, 9.2, 13.8, 13.8);
        break;
    case 'Y':
        p.Shape({7, 3.8, 17, 3.8, 21.6, 9.2, 12, 21.2, 2.4, 9.2});
        p.Line({2.4, 9.2, 21.6, 9.2});
        p.Line({7, 3.8, 9.6, 9.2, 12, 3.8, 14.4, 9.2, 17, 3.8});
        p.Line({9.6, 9.2, 12, 21.2, 14.4, 9.2});
        break;
    case 'Z':
        p.Shape({5, 10.6, 12, 4.4, 19, 10.6, 19, 20.6, 5, 20.6});
        p.Line({16.2, 7.45, 16.2, 4.2, 18.4, 4.2, 18.4, 9.46});
        p.Line({2.2, 12.6, 12, 3.6, 21.8, 12.6});
        p.Line({10, 20.6, 10, 15, 14, 15, 14, 20.6});
        break;
    case 'a':
        p.Shape({4.4, 10.8, 10.6, 10.8, 9.2, 15.4, 8.6, 20.8, 3.2, 20.8, 4.4, 15.2});
        p.Box(3.2, 6.2, 21, 10.8);
        p.Line({9.6, 14.4, 13.6, 14.4, 14.4, 10.8});
        p.Line({11.8, 10.8, 11.4, 12.8});
        p.Line({18.6, 6.2, 18.6, 4.6});
        break;
    case 'b':
        p.Shape({2.4, 21, 2.4, 9.6, 12, 3.4, 21.6, 9.6, 21.6, 21});
        p.Line({6.4, 21, 6.4, 12.6, 17.6, 12.6, 17.6, 21});
        p.Line({6.4, 15.4, 17.6, 15.4});
        p.Line({6.4, 18.2, 17.6, 18.2});
        break;
    case 'c':
        p.Shape({8.2, 3.4, 2.2, 6.6, 4.2, 11.6, 6.6, 10.6, 6.6, 20.8, 17.4, 20.8, 17.4, 10.6, 19.8, 11.6, 21.8, 6.6, 15.8, 3.4, 14.4, 5.2,
                 12, 5.9, 9.6, 5.2});
        break;
    case 'd':
        p.Shape({12, 2.2, 20.2, 5.4, 20.2, 11, 19.2, 15.2, 16.4, 18.8, 12, 21.8, 7.6, 18.8, 4.8, 15.2, 3.8, 11, 3.8, 5.4});
        p.Solid({10.6, 7.4, 13.4, 7.4, 13.4, 10.4, 16.4, 10.4, 16.4, 13.2, 13.4, 13.2, 13.4, 16.2, 10.6, 16.2, 10.6, 13.2, 7.6, 13.2, 7.6,
                 10.4, 10.6, 10.4});
        break;
    case 'e':
        p.Box(3, 3, 21, 21);
        p.Solid({10.2, 6, 13.8, 6, 13.8, 10.2, 18, 10.2, 18, 13.8, 13.8, 13.8, 13.8, 18, 10.2, 18, 10.2, 13.8, 6, 13.8, 6, 10.2, 10.2, 10.2});
        break;
    case 'f':
        p.Shape({12, 2, 14.6, 4.2, 19.6, 3.8, 20.4, 8.8, 18.8, 14.2, 12, 22, 5.2, 14.2, 3.6, 8.8, 4.4, 3.8, 9.4, 4.2});
        p.Star(12, 11.4, 4.8, 2, 5);
        break;
    case 'g':
        p.Turn(45);
        p.Shape({12, 1.6, 13.3, 3.2, 13.5, 9, 21.8, 13.6, 21.8, 15.6, 13.5, 13.2, 13.3, 18.2, 16.2, 20.2, 16.2, 21.8, 12, 20.8, 7.8, 21.8, 7.8,
                 20.2, 10.7, 18.2, 10.5, 13.2, 2.2, 15.6, 2.2, 13.6, 10.5, 9, 10.7, 3.2});
        p.Turn(0);
        break;
    case 'h':
        p.Ring(12, 4.8, 2.2);
        p.Line({12, 7, 12, 21.2});
        p.Line({7.8, 10.2, 16.2, 10.2});
        p.Bow(12, 12.2, 8.6, 30, 150);
        p.Line({2.4, 15.2, 4.55, 16.5, 5.8, 14.4});
        p.Line({21.6, 15.2, 19.45, 16.5, 18.2, 14.4});
        break;
    case 'i':
        p.Shape({9.8, 17, 10.6, 6.2, 12, 2.8, 13.4, 6.2, 14.2, 17});
        p.Box(7.2, 17, 16.8, 20.8);
        p.Line({3.6, 20.8, 20.4, 20.8});
        break;
    case 'j':
        p.Shape({1.6, 20.6, 8.8, 7.6, 12.6, 14, 15.4, 10, 22.4, 20.6});
        p.Solid({8.8, 7.6, 10.58, 10.6, 9.7, 10, 8.8, 11.1, 8, 10.1, 7.17, 10.6});
        p.Ring(18.6, 4.8, 2.2);
        break;
    case 'k':
        p.Box(3.8, 2.8, 20.2, 21.2);
        p.Line({8, 2.8, 8, 21.2});
        p.Line({12, 2.8, 12, 21.2});
        p.Line({16, 2.8, 16, 21.2});
        p.Line({3.8, 8.6, 20.2, 8.6});
        break;
    case 'l':
        p.Ring(12, 12, 9.6);
        p.Star(12, 12.8, 6.8, 2.7, 5);
        break;
    case 'm':
        p.Line({17.2, 6.2, 17.2, 3.2});
        p.Box(4, 10.6, 8.4, 14.6);
        p.Box(8.4, 10.6, 12.8, 14.6);
        p.Box(6.2, 6.6, 10.6, 10.6);
        p.Box(15, 6.2, 19.4, 14.6);
        p.Line({15, 8.8, 19.4, 8.8});
        p.Shape({1.6, 14.6, 22.4, 14.6, 19.4, 20.6, 4.6, 20.6});
        break;
    case 'n':
        p.Line({6, 21, 6, 6.2});
        p.Line({10.4, 21, 10.4, 6.2});
        p.Line({6, 13.6, 10.4, 13.6});
        p.Line({2.2, 6.2, 21.8, 6.2});
        p.Box(6, 3, 10.4, 6.2);
        p.Line({17.4, 6.2, 17.4, 11});
        p.Box(14.2, 11, 20.6, 15.2);
        p.Line({3.4, 21, 13, 21});
        break;
    case 'o':
        p.Box(2.4, 11.4, 8.6, 21);
        p.Box(8.6, 5, 15.4, 21);
        p.Box(15.4, 13, 21.6, 21);
        p.Block(4.7, 14, 6.3, 15.6);
        p.Block(4.7, 17.2, 6.3, 18.8);
        p.Block(11.2, 8, 12.8, 9.6);
        p.Block(11.2, 11.4, 12.8, 13);
        p.Block(11.2, 14.8, 12.8, 16.4);
        p.Block(17.7, 15.8, 19.3, 17.4);
        break;
    case 'p':
        p.Line({12, 4.6, 10, 2});
        p.Line({12, 4.6, 14, 2});
        p.Shape({12, 4.6, 21.8, 20.4, 2.2, 20.4});
        p.Line({12, 10.4, 9.2, 20.4});
        p.Line({12, 10.4, 14.8, 20.4});
        p.Line({0.8, 20.4, 23.2, 20.4});
        break;
    case 'q':
        p.Shape({3, 3, 12.6, 3, 21.2, 11.6, 11.6, 21.2, 3, 12.6});
        p.Ring(7.8, 7.8, 1.8);
        p.Line({10.8, 13.4, 13.4, 10.8});
        p.Line({12.6, 15.2, 15.2, 12.6});
        break;
    case 'r':
        p.Box(3.4, 9.2, 20.6, 21);
        p.Box(2, 4.8, 22, 9.2);
        p.Line({6, 4.8, 6, 9.2});
        p.Line({10, 4.8, 10, 9.2});
        p.Line({14, 4.8, 14, 9.2});
        p.Line({18, 4.8, 18, 9.2});
        p.Line({13.6, 21, 13.6, 13.2, 18, 13.2, 18, 21});
        p.Loop({6, 13.2, 10.8, 13.2, 10.8, 17.4, 6, 17.4});
        break;
    case 's':
        p.Shape({12, 2.2, 20.4, 7.1, 20.4, 16.9, 12, 21.8, 3.6, 16.9, 3.6, 7.1});
        p.Shape({12, 7.2, 16.8, 12, 12, 16.8, 7.2, 12});
        p.Dot(12, 12, 1.5);
        break;
    case 't':
        p.Shape({7.2, 3, 9.8, 4.6, 11, 6.6, 13, 6.6, 14.2, 4.6, 16.8, 3, 21.2, 6.2, 19.2, 11.2, 18.6, 19.6, 12, 21.8, 5.4, 19.6, 4.8, 11.2, 2.8,
                 6.2});
        p.Line({12, 6.6, 12, 21.8});
        p.Line({6.6, 13.4, 17.4, 13.4});
        break;
    case 'u':
        p.Line({15, 8.4, 15, 3.6});
        p.Bow(15, 4.6, 3, -70, 15);
        p.Bow(15, 4.6, 5.6, -55, 12);
        p.Box(6.4, 8.4, 17.6, 21.6);
        p.Loop({8.8, 10.8, 15.2, 10.8, 15.2, 15.6, 8.8, 15.6});
        p.Dot(10, 18.6, 1);
        p.Dot(14, 18.6, 1);
        break;
    case 'v':
        p.Box(2.4, 5.8, 21.6, 18.2);
        p.Loop({5.6, 9.2, 10.2, 9.2, 10.2, 13.2, 5.6, 13.2});
        p.Line({12.8, 9.8, 18.6, 9.8});
        p.Line({12.8, 12.8, 16.8, 12.8});
        p.Line({5.6, 15.4, 18.6, 15.4});
        break;
    case 'w':
        p.Line({8.6, 9.4, 8.6, 5.2, 15.4, 5.2, 15.4, 9.4});
        p.Box(2.6, 9.4, 21.4, 20.6);
        p.Line({2.6, 13.2, 21.4, 13.2});
        p.Box(10.2, 11.6, 13.8, 14.8);
        break;
    case 'x':
        p.Shape({12, 1.6, 22.4, 12, 12, 22.4, 1.6, 12});
        p.Line({6.8, 12, 14.8, 12});
        p.Solid({13, 8, 17.4, 12, 13, 16});
        break;
    case 'y':
        p.Box(6, 6, 18, 18);
        p.Loop({9.4, 9.4, 14.6, 9.4, 14.6, 14.6, 9.4, 14.6});
        for (double v : {9.0, 12.0, 15.0}) {
            p.Line({v, 2.4, v, 6});
            p.Line({v, 18, v, 21.6});
            p.Line({2.4, v, 6, v});
            p.Line({18, v, 21.6, v});
        }
        break;
    case 'z':
        p.Box(5.2, 2.2, 18.8, 21.8);
        for (double y : {5.4, 9.0, 12.6}) {
            p.Block(7.8, y, 10, y + 2);
            p.Block(14, y, 16.2, y + 2);
        }
        p.Line({10.2, 21.8, 10.2, 16.8, 13.8, 16.8, 13.8, 21.8});
        break;
    case '0':
        p.Box(3.4, 2.8, 20.6, 21.2);
        p.Line({3.4, 7, 20.6, 7});
        p.Solid({10.4, 7, 13.6, 7, 12, 9.8});
        p.Box(8.2, 13.6, 15.8, 17.8);
        p.Line({5.6, 17.8, 18.4, 17.8});
        break;
    case '1':
        p.Clear();
        p.Arc(12, 9.4, 6.8, 150, 390);
        p.Add({12, 22});
        p.Close();
        p.Ring(12, 9.4, 2.5);
        break;
    case '2':
        p.Shape({12, 1.6, 22.4, 12, 12, 22.4, 1.6, 12});
        p.Line({12, 6.6, 12, 13.4});
        p.Dot(12, 16.8, 1.4);
        break;
    case '3':
        p.Shape({21.6, 2.4, 12.2, 16.6, 7.4, 11.8});
        p.Line({5.6, 12.8, 11.2, 18.4});
        p.Shape({7.4, 14.4, 9.6, 16.6, 4.4, 21.8, 2.2, 19.6});
        break;
    case '4':
        p.Line({11.6, 2.6, 15, 4.8, 17, 8.4, 17.6, 12, 17, 15.6, 15, 19.2, 11.6, 21.4});
        p.Line({11.6, 2.6, 6, 12, 11.6, 21.4});
        p.Line({6, 12, 19.8, 12});
        p.Solid({22.4, 12, 18.8, 9.6, 18.8, 14.4});
        p.Line({8.4, 12, 6.4, 9.8});
        p.Line({8.4, 12, 6.4, 14.2});
        break;
    case '5':
        p.Clear();
        p.Add({1.6, 16.6, 2, 12.8, 6, 11.6, 8.6, 7.4, 15.4, 7.4, 18.4, 11.6, 21.8, 12.6, 22.4, 16.6, 20.2, 16.6});
        p.Arc(17, 16.6, 3.2, 0, -180);
        p.Add({10.2, 16.6});
        p.Arc(7, 16.6, 3.2, 0, -180);
        p.Close();
        p.Loop({9.3, 8.8, 14.7, 8.8, 16.9, 11.6, 7.4, 11.6});
        p.Line({12, 8.8, 12, 11.6});
        p.Disc(7, 16.8, 2.1);
        p.Disc(17, 16.8, 2.1);
        break;
    default:
        p.Ring(12, 12, 8);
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

ImU32 Alpha(ImU32 col, float a) {
    int al = (int)(((col >> IM_COL32_A_SHIFT) & 0xFF) * a + 0.5f);
    return (col & ~IM_COL32_A_MASK) | ((ImU32)std::clamp(al, 0, 255) << IM_COL32_A_SHIFT);
}

ImU32 Col(const ImVec4& c, float a) {
    return ImGui::GetColorU32(ImVec4(c.x, c.y, c.z, c.w * a));
}

}

bool IsPicto(const char* icon) {
    return icon && icon[0] == '\x01' && icon[1];
}

void Picto(ImDrawList* dl, ImVec2 center, float size, ImU32 col, const char* icon) {
    if (!IsPicto(icon) || !dl || size <= 0) return;
    Pen p;
    p.dl = dl;
    p.c = center;
    p.k = size / 24.0f;
    p.w = std::max(1.0f, p.k * (size > 44.0f ? 1.7f : 2.0f));
    p.ln = col;
    p.fl = Alpha(col, 0.3f);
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
    ImVec4 t = tint;
    if (found > 0) {
        float g = (t.x + t.y + t.z) / 3.0f * 0.7f;
        t = ImVec4(t.x + (g - t.x) * found, t.y + (g - t.y) * found, t.z + (g - t.z) * found, t.w);
    }
    dl->AddCircleFilled(ImVec2(c.x, c.y + S(1.5f)), r + S(1.5f), Black(0.55f), 20);
    dl->AddCircleFilled(c, r, Col(t, 1.0f), 20);
    dl->AddCircle(c, r, Black(0.5f), 20, S(1.2f));
    dl->AddCircleFilled(ImVec2(c.x - r * 0.28f, c.y - r * 0.3f), r * 0.32f, White(0.35f), 12);
}

void MapBadge(ImDrawList* dl, ImVec2 c, float r, const ImVec4& tint, const char* icon, float found) {
    ImVec4 t = tint;
    if (found > 0) {
        float g = (t.x + t.y + t.z) / 3.0f * 0.75f;
        t = ImVec4(t.x + (g - t.x) * found, t.y + (g - t.y) * found, t.z + (g - t.z) * found, t.w);
    }
    ImVec4 base(0.055f, 0.06f, 0.072f, 1.0f);
    ImVec4 disc(base.x + (t.x - base.x) * 0.16f, base.y + (t.y - base.y) * 0.16f, base.z + (t.z - base.z) * 0.16f, 1.0f);
    dl->AddCircleFilled(ImVec2(c.x, c.y + S(2)), r + S(1.5f), Black(0.5f), 32);
    dl->AddCircleFilled(c, r, Col(disc, 0.96f), 32);
    float th = std::max(1.0f, std::floor(r * 0.16f + 0.5f));
    dl->AddCircle(c, r - th * 0.5f, Col(t, 1.0f - found * 0.3f), 32, th);
    if (icon) Icon(dl, c, r * 1.3f, Col(t, 1.0f - found * 0.25f), icon);
    if (found > 0) {
        ImVec2 g(c.x + r * 0.74f, c.y - r * 0.74f);
        float gr = std::max(S(5), r * 0.42f);
        dl->AddCircleFilled(g, gr + S(1), Col(base, 1.0f), 16);
        dl->AddCircleFilled(g, gr, Good(), 16);
        Icon(dl, g, gr * 1.5f, Black(0.85f), ICON_CHECK);
    }
}

}
