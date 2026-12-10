#pragma once
#include "ingame/cheats.h"
#include <string>
#include <vector>

namespace schedule1::kit {

struct Part {
    std::string id, name, group;
    int fx = 1, fy = 1;
    bool hang = false;
    bool combo = false;
    bool locked = false;
};

struct Spot {
    std::string id;
    int grid = 0, x = 0, y = 0, rot = 0;
    int on = -1;
};

struct Hire {
    int type = 0;
    int home = -1;
    int supplies = -1;
    std::vector<int> jobs;
};

struct Route {
    int worker = -1, from = -1, to = -1;
    int mode = -1;
    std::vector<std::string> items;
};

struct Setting {
    int item = -1;
    std::string seed;
    std::vector<std::string> adds;
    int dest = -1;
    int mode = -1;
    std::string recipe;
};

struct Layout {
    std::string name, code, where, made;
    std::vector<Spot> items;
    std::vector<Hire> workers;
    std::vector<Route> routes;
    std::vector<Setting> settings;
};

struct Box {
    un::Vec3 c[4];
    float h = 1.0f;
};

bool Ready();
std::vector<Part> Parts();
std::string Begin(const Ctx& c, std::string& code, std::string& where);
void End();
bool Hover(un::Vec3 from, un::Vec3 dir, const Part& part, int rot, const std::vector<Spot>& plans, std::vector<Spot>& at, Box& box,
           bool& fits);
bool BoxOf(const std::vector<Spot>& plans, size_t i, Box& box);
int PlanAt(un::Vec3 from, un::Vec3 dir, const std::vector<Spot>& plans);
bool Busy();
std::string Build(const Layout& l, const Ctx& c);
std::string Capture(const Ctx& c, un::Vec3 center, float range, Layout& out);
void Count(const Ctx& c, un::Vec3 center, float range, int& items, int& workers, int& routes);

}
