#include "ingame/groups.h"

namespace tficons {

bool Resolve() { return true; }

bool Supported(const std::string&) { return false; }

bool HostOnly(const std::string&) { return false; }

bool SoloOnly(const std::string&) { return false; }

bool GameFlag(const std::string&) { return false; }

void Tick(const tf::Ctx& c) { (void)c; }

void Release(const tf::Ctx& c) { (void)c; }

void Action(const std::string& id, const tf::Ctx& c) {
    (void)id;
    (void)c;
}

}
