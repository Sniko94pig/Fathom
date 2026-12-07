#include "ingame/cheats.h"

namespace schedule1 {

namespace {

bool Resolve(std::string& err) {
    err = "not ready";
    return false;
}

}

const Group& VehicleGroup() {
    static Group g{"Vehicle", &Resolve, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    return g;
}

}

namespace schedule1 {

bool Teleport(un::Vec3, bool, std::string& where) {
    where.clear();
    return false;
}

}
