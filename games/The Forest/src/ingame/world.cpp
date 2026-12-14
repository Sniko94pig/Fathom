#include "ingame/groups.h"

namespace tfworld {

bool Resolve() { return true; }

bool Supported(const std::string& id) {
    (void)id;
    return false;
}

bool HostOnly(const std::string&) { return false; }

bool GameFlag(const std::string&) { return false; }

void Tick(const tf::Ctx& c) { (void)c; }

void Release(const tf::Ctx& c) { (void)c; }

void Action(const std::string& id, const tf::Ctx& c) {
    (void)id;
    (void)c;
}

void Wire(core::Model& m, std::mutex& lock) {
    (void)m;
    (void)lock;
}

void Publish(core::Model& m, const tf::World& w) {
    (void)m;
    (void)w;
}

}
