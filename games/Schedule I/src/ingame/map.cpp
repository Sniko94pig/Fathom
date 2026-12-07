#include "ingame/cheats.h"

namespace schedule1 {

namespace {

bool Resolve(std::string& err) {
    err = "not ready";
    return false;
}

}

const Group& MapGroup() {
    static Group g{"Map", &Resolve, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    return g;
}

}
